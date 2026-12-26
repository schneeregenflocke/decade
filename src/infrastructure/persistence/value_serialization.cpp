#include "value_serialization.hpp"

#include <QtCore/qlatin1stringview.h>
#include <QtCore/qstringfwd.h>

#include <QtCore/QJsonObject>
#include <QtCore/QString>
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <glm/ext/vector_float4.hpp>
#include <set>
#include <string>
#include <vector>

#include "../../domain/calendar_config.hpp"
#include "../../domain/calendar_sizing.hpp"
#include "../../domain/calendar_view.hpp"
#include "../../domain/date.hpp"
#include "../../domain/date_category.hpp"
#include "../../domain/date_entry.hpp"
#include "../../domain/date_period.hpp"
#include "../../domain/font_config.hpp"
#include "../../domain/locale_config.hpp"
#include "../../domain/locale_format.hpp"
#include "../../domain/page_setup_config.hpp"
#include "../../domain/png_export_config.hpp"
#include "../../domain/shape_configuration.hpp"
#include "../../domain/title_config.hpp"
#include "iso_date.hpp"
#include "json_fields.hpp"

using Qt::StringLiterals::operator""_L1;

namespace persistence {

namespace serialization_detail {

CalendarView CalendarViewFromNumber(int number) {
  const auto* const known = std::ranges::find_if(
      kCalendarViews,
      [number](CalendarView view) { return static_cast<int>(view) == number; });
  return known == kCalendarViews.end() ? CalendarView::kYearPerRow : *known;
}

}  // namespace serialization_detail

namespace {

using json_fields::FloatsToJson;
using json_fields::FloatToJson;
using json_fields::ReadBool;
using json_fields::ReadFloat;
using json_fields::ReadFloats;
using json_fields::ReadInt;
using json_fields::ReadString;

struct IntRange {
  int min;
  int max;
};

std::array<float, 4> ColorToArray(const glm::vec4& color) {
  return {color[0], color[1], color[2], color[3]};
}

// A value beyond its bounds stops the load. Clamped or taken over, it would
// become permanent with the next save. The limits of the input fields lie
// within these bounds, so no project of Decade's own gets refused.
int ReadIntWithin(const QJsonObject& object, QLatin1StringView key,
                  int fallback, IntRange range) {
  const int number = ReadInt(object, key, fallback);
  json_fields::Require(
      number >= range.min && number <= range.max, key,
      "from " + std::to_string(range.min) + " to " + std::to_string(range.max));
  return number;
}

float ReadPositive(const QJsonObject& object, QLatin1StringView key,
                   float fallback) {
  const float number = ReadFloat(object, key, fallback);
  json_fields::Require(number > 0.0F, key, "above 0");
  return number;
}

float ReadNotNegative(const QJsonObject& object, QLatin1StringView key,
                      float fallback) {
  const float number = ReadFloat(object, key, fallback);
  json_fields::Require(number >= 0.0F, key, "0 or above");
  return number;
}

template <std::size_t kCount>
std::array<float, kCount> ReadNotNegatives(
    const QJsonObject& object, QLatin1StringView key,
    const std::array<float, kCount>& fallback) {
  const std::array<float, kCount> numbers = ReadFloats(object, key, fallback);
  json_fields::Require(std::ranges::min(numbers) >= 0.0F, key,
                       "a list of numbers from 0 up");
  return numbers;
}

glm::vec4 ReadColor(const QJsonObject& object, QLatin1StringView key,
                    const glm::vec4& fallback) {
  const std::array<float, 4> color =
      ReadFloats(object, key, ColorToArray(fallback));
  const auto [lowest, highest] = std::ranges::minmax(color);
  json_fields::Require(lowest >= 0.0F && highest <= 1.0F, key,
                       "a color with channels from 0 to 1");
  return {color[0], color[1], color[2], color[3]};
}

// The entry list drops an entry without a valid interval, so a date nobody can
// read has to stop the load here, or the entry would vanish in silence.
Date RequireDate(const QJsonObject& object, QLatin1StringView key) {
  json_fields::RequireField(object, key);
  const Date date = DateFromIsoString(ReadString(object, key, {}));
  json_fields::Require(date.IsValid(), key, "a date");
  return date;
}

FontSlant FontSlantFromNumber(int number) {
  for (const FontSlant slant :
       {FontSlant::kUpright, FontSlant::kItalic, FontSlant::kOblique}) {
    if (static_cast<int>(slant) == number) {
      return slant;
    }
  }
  throw json_fields::FormatError("\"slant\" is not from 0 to 2");
}

}  // namespace

QJsonObject ToJson(const DateCategory& category) {
  return {
      {"number"_L1, category.GetNumber()},
      {"name"_L1, QString::fromStdString(category.GetName())},
  };
}

void FromJson(const QJsonObject& object, DateCategory& category) {
  category.SetNumber(ReadInt(object, "number"_L1, category.GetNumber()));
  category.SetName(ReadString(object, "name"_L1, category.GetName()));
}

QJsonObject ToJson(const DateEntry& entry) {
  const DatePeriod& interval = entry.GetDateInterval();
  const std::string begin = DateToIsoString(interval.Begin());
  const std::string end = DateToIsoString(interval.End());
  return {
      {"interval_begin"_L1, QString::fromStdString(begin)},
      {"interval_end"_L1, QString::fromStdString(end)},
      {"category"_L1, entry.GetCategory()},
  };
}

void FromJson(const QJsonObject& object, DateEntry& entry) {
  const Date begin = RequireDate(object, "interval_begin"_L1);
  const Date end = RequireDate(object, "interval_end"_L1);
  const DatePeriod interval(begin, end);
  // The store would discard it, and the next save would lose it for good.
  if (interval.IsNull()) {
    throw json_fields::FormatError("an entry ends on " + DateToIsoString(end) +
                                   " and begins on " + DateToIsoString(begin));
  }
  entry.SetDateInterval(interval);
  entry.SetCategory(ReadInt(object, "category"_L1, entry.GetCategory()));
}

QJsonObject ToJson(const PageSetupConfig& config) {
  return {
      {"size"_L1, FloatsToJson(config.Size())},
      {"margins"_L1, FloatsToJson(config.Margins())},
      {"orientation"_L1, config.Orientation()},
  };
}

void FromJson(const QJsonObject& object, PageSetupConfig& config) {
  // A default PageSetupConfig measures zero: the page's real default lives in
  // the page panel.
  json_fields::RequireField(object, "size"_L1);
  const std::array<float, 2> size =
      ReadFloats(object, "size"_L1, config.Size());
  json_fields::Require(std::ranges::min(size) > 0.0F, "size"_L1,
                       "a list of numbers above 0");
  config.SetSize(size);
  config.SetMargins(ReadNotNegatives(object, "margins"_L1, config.Margins()));
  config.SetOrientation(ReadIntWithin(
      object, "orientation"_L1, config.Orientation(), {.min = 0, .max = 1}));
}

QJsonObject ToJson(const PngExportConfig& config) {
  return {
      {"dpi"_L1, config.Dpi()},
      {"msaa_samples"_L1, config.MsaaSamples()},
      {"file_path"_L1, QString::fromStdString(config.FilePath())},
  };
}

void FromJson(const QJsonObject& object, PngExportConfig& config) {
  config.SetDpi(ReadIntWithin(
      object, "dpi"_L1, config.Dpi(),
      {.min = PngExportConfig::kMinDpi, .max = PngExportConfig::kMaxDpi}));
  const int msaa_samples =
      ReadIntWithin(object, "msaa_samples"_L1, config.MsaaSamples(),
                    {.min = 1, .max = PngExportConfig::kMaxMsaaSamples});
  json_fields::Require(std::has_single_bit(static_cast<unsigned>(msaa_samples)),
                       "msaa_samples"_L1, "a power of two");
  config.SetMsaaSamples(msaa_samples);
  config.SetFilePath(ReadString(object, "file_path"_L1, config.FilePath()));
}

QJsonObject ToJson(const FontConfig& config) {
  return {
      {"family"_L1, QString::fromStdString(config.Family())},
      {"style_name"_L1, QString::fromStdString(config.StyleName())},
      {"weight"_L1, config.Weight()},
      {"slant"_L1, static_cast<int>(config.Slant())},
      {"size_points"_L1, FloatToJson(config.SizePoints())},
  };
}

void FromJson(const QJsonObject& object, FontConfig& config) {
  config.SetFamily(ReadString(object, "family"_L1, config.Family()));
  config.SetStyleName(ReadString(object, "style_name"_L1, config.StyleName()));
  config.SetWeight(ReadIntWithin(
      object, "weight"_L1, config.Weight(),
      {.min = FontConfig::kMinWeight, .max = FontConfig::kMaxWeight}));
  config.SetSlant(FontSlantFromNumber(
      ReadInt(object, "slant"_L1, static_cast<int>(config.Slant()))));
  config.SetSizePoints(
      ReadPositive(object, "size_points"_L1, config.SizePoints()));
}

QJsonObject ToJson(const LocaleConfig& config) {
  return {{"name"_L1, QString::fromStdString(config.Name())}};
}

void FromJson(const QJsonObject& object, LocaleConfig& config) {
  const std::string name = ReadString(object, "name"_L1, config.Name());
  json_fields::Require(name.empty() || IsAvailableLocale(name), "name"_L1,
                       "a locale name such as de_CH, or empty");
  config.SetName(name);
}

QJsonObject ToJson(const TitleConfig& config) {
  return {
      {"area_height"_L1, FloatToJson(config.AreaHeight())},
      {"font_size_points"_L1, FloatToJson(config.FontSizePoints())},
      {"text"_L1, QString::fromStdString(config.TitleText())},
      {"text_color"_L1, FloatsToJson(ColorToArray(config.TextColor()))},
  };
}

void FromJson(const QJsonObject& object, TitleConfig& config) {
  config.SetAreaHeight(
      ReadNotNegative(object, "area_height"_L1, config.AreaHeight()));
  config.SetFontSizePoints(
      ReadPositive(object, "font_size_points"_L1, config.FontSizePoints()));
  config.SetTitleText(ReadString(object, "text"_L1, config.TitleText()));
  config.SetTextColor(ReadColor(object, "text_color"_L1, config.TextColor()));
}

QJsonObject ToJson(const ShapeConfiguration& config) {
  const auto outline_color = ColorToArray(config.OutlineColorDisabled());
  const auto fill_color = ColorToArray(config.FillColorDisabled());
  return {
      {"key"_L1, QString::fromStdString(config.Key())},
      {"outline_visible"_L1, config.OutlineVisible()},
      {"fill_visible"_L1, config.FillVisible()},
      {"line_width"_L1, FloatToJson(config.LineWidthDisabled())},
      {"outline_color"_L1, FloatsToJson(outline_color)},
      {"fill_color"_L1, FloatsToJson(fill_color)},
  };
}

void FromJson(const QJsonObject& object, ShapeConfiguration& config) {
  const ShapeConfiguration::OutlineColorValue outline_color{
      ReadColor(object, "outline_color"_L1, config.OutlineColorDisabled()),
  };
  const ShapeConfiguration::FillColorValue fill_color{
      ReadColor(object, "fill_color"_L1, config.FillColorDisabled()),
  };
  config = ShapeConfiguration(
      ReadString(object, "key"_L1, config.Key()),
      ReadBool(object, "outline_visible"_L1, config.OutlineVisible()),
      ReadBool(object, "fill_visible"_L1, config.FillVisible()),
      ReadNotNegative(object, "line_width"_L1, config.LineWidthDisabled()),
      outline_color, fill_color);
}

QJsonObject ToJson(const ShapeConfigSet& set) {
  return {
      {"fixed"_L1, ToJson(set.FixedConfigurations())},
      {"categories"_L1, ToJson(set.CategoryConfigurations())},
  };
}

void FromJson(const QJsonObject& object, ShapeConfigSet& set) {
  // Matched by key instead of replaced as a list: a shape the file does not
  // know yet keeps its default, and one this version no longer knows drops out.
  std::set<std::string> keys;
  const std::vector<QJsonObject> fixed =
      json_fields::ReadObjects(object, "fixed"_L1);
  for (std::size_t index = 0; index < fixed.size(); ++index) {
    json_fields::ReadAt(json_fields::ItemPlace("fixed"_L1, index), [&] {
      json_fields::RequireField(fixed[index], "key"_L1);
      const std::string key = ReadString(fixed[index], "key"_L1, {});
      json_fields::Require(keys.insert(key).second, "key"_L1,
                           "a key of its own: " + key);
      ShapeConfiguration config = set.GetShapeConfiguration(key);
      FromJson(fixed[index], config);
      set.UpdateConfiguration(config);
    });
  }

  const std::vector<QJsonObject> categories =
      json_fields::ReadObjects(object, "categories"_L1);
  set.SyncToDateCategories(categories.size());
  for (std::size_t index = 0; index < categories.size(); ++index) {
    json_fields::ReadAt(json_fields::ItemPlace("categories"_L1, index), [&] {
      ShapeConfiguration& config = set.MutableCategoryConfigurations()[index];
      FromJson(categories[index], config);
      // The place decides; the key says the same for whoever reads the file.
      config.SetKey(ShapeConfigSet::DynamicConfigurationKey(index));
    });
  }
}

QJsonObject ToJson(const CalendarSizing& sizing) {
  const CalendarSizing::Widths& widths = sizing.FixedWidths();
  const CalendarSizing::Heights& heights = sizing.FixedHeights();
  return {
      {"fixes_width"_L1, sizing.FixesWidth()},
      {"day_width"_L1, FloatToJson(widths.day)},
      {"row_labels_width"_L1, FloatToJson(widths.row_labels)},
      {"legend_entry_width"_L1, FloatToJson(widths.legend_entry)},
      {"fixes_height"_L1, sizing.FixesHeight()},
      {"band_part_heights"_L1, FloatsToJson(heights.parts)},
      {"column_labels_height"_L1, FloatToJson(heights.column_labels)},
      {"legend_height"_L1, FloatToJson(heights.legend)},
  };
}

void FromJson(const QJsonObject& object, CalendarSizing& sizing) {
  const CalendarSizing::Widths& widths = sizing.FixedWidths();
  const CalendarSizing::Heights& heights = sizing.FixedHeights();
  sizing.SetFixesWidth(ReadBool(object, "fixes_width"_L1, sizing.FixesWidth()));
  sizing.SetFixedWidths({
      .day = ReadPositive(object, "day_width"_L1, widths.day),
      .row_labels =
          ReadNotNegative(object, "row_labels_width"_L1, widths.row_labels),
      .legend_entry =
          ReadNotNegative(object, "legend_entry_width"_L1, widths.legend_entry),
  });
  sizing.SetFixesHeight(
      ReadBool(object, "fixes_height"_L1, sizing.FixesHeight()));
  sizing.SetFixedHeights({
      .parts = ReadNotNegatives(object, "band_part_heights"_L1, heights.parts),
      .column_labels = ReadNotNegative(object, "column_labels_height"_L1,
                                       heights.column_labels),
      .legend = ReadNotNegative(object, "legend_height"_L1, heights.legend),
  });
}

QJsonObject ToJson(const CalendarConfig& config) {
  return {
      {"first_year"_L1, config.FirstYear()},
      {"last_year"_L1, config.LastYear()},
      {"fit_years_to_entries"_L1, config.IsFitYearsToEntries()},
      {"view"_L1, static_cast<int>(config.View())},
      {"shows_annual_coverage"_L1, config.ShowsAnnualCoverage()},
      {"band_proportions"_L1, FloatsToJson(config.GetBandProportions())},
      {"sizing"_L1, ToJson(config.Sizing())},
  };
}

void FromJson(const QJsonObject& object, CalendarConfig& config) {
  constexpr IntRange kYears{.min = Date::kMinYear, .max = Date::kMaxYear};
  const int first_year =
      ReadIntWithin(object, "first_year"_L1, config.FirstYear(), kYears);
  const int last_year =
      ReadIntWithin(object, "last_year"_L1, config.LastYear(), kYears);
  json_fields::Require(last_year >= first_year, "last_year"_L1,
                       "\"first_year\" or later");
  config.SetYears({.first_year = first_year, .last_year = last_year});
  config.SetFitYearsToEntries(ReadBool(object, "fit_years_to_entries"_L1,
                                       config.IsFitYearsToEntries()));
  config.SetView(serialization_detail::CalendarViewFromNumber(
      ReadInt(object, "view"_L1, static_cast<int>(config.View()))));
  config.SetShowsAnnualCoverage(ReadBool(object, "shows_annual_coverage"_L1,
                                         config.ShowsAnnualCoverage()));
  config.SetBandProportions(ReadNotNegatives(object, "band_proportions"_L1,
                                             config.GetBandProportions()));
  CalendarSizing sizing = config.Sizing();
  json_fields::ReadAt("sizing", [&] {
    FromJson(json_fields::ReadObject(object, "sizing"_L1), sizing);
  });
  config.SetSizing(sizing);
}

}  // namespace persistence
