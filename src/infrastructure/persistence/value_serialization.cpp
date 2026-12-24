#include "value_serialization.hpp"

#include <QtCore/qlatin1stringview.h>
#include <QtCore/qstringfwd.h>

#include <QtCore/QJsonObject>
#include <QtCore/QString>
#include <algorithm>
#include <array>
#include <cstddef>
#include <glm/ext/vector_float4.hpp>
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

std::array<float, 4> ColorToArray(const glm::vec4& color) {
  return {color[0], color[1], color[2], color[3]};
}

glm::vec4 ReadColor(const QJsonObject& object, QLatin1StringView key,
                    const glm::vec4& fallback) {
  const std::array<float, 4> color =
      ReadFloats(object, key, ColorToArray(fallback));
  return {color[0], color[1], color[2], color[3]};
}

// The entry list drops an entry without a valid interval, so a date nobody can
// read has to stop the load here, or the entry would vanish in silence.
Date RequireDate(const QJsonObject& object, QLatin1StringView key) {
  json_fields::RequireField(object, key);
  const Date date = DateFromIsoString(ReadString(object, key, {}));
  if (!date.IsValid()) {
    throw json_fields::FormatError('"' + QString(key).toStdString() +
                                   "\" is not a date");
  }
  return date;
}

FontSlant FontSlantFromNumber(int number) {
  for (const FontSlant slant :
       {FontSlant::kUpright, FontSlant::kItalic, FontSlant::kOblique}) {
    if (static_cast<int>(slant) == number) {
      return slant;
    }
  }
  throw json_fields::FormatError("\"slant\" is not 0, 1 or 2");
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
  config.SetSize(ReadFloats(object, "size"_L1, config.Size()));
  config.SetMargins(ReadFloats(object, "margins"_L1, config.Margins()));
  config.SetOrientation(
      ReadInt(object, "orientation"_L1, config.Orientation()));
}

QJsonObject ToJson(const PngExportConfig& config) {
  return {
      {"dpi"_L1, config.Dpi()},
      {"msaa_samples"_L1, config.MsaaSamples()},
      {"file_path"_L1, QString::fromStdString(config.FilePath())},
  };
}

void FromJson(const QJsonObject& object, PngExportConfig& config) {
  config.SetDpi(ReadInt(object, "dpi"_L1, config.Dpi()));
  config.SetMsaaSamples(
      ReadInt(object, "msaa_samples"_L1, config.MsaaSamples()));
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
  config.SetWeight(ReadInt(object, "weight"_L1, config.Weight()));
  config.SetSlant(FontSlantFromNumber(
      ReadInt(object, "slant"_L1, static_cast<int>(config.Slant()))));
  config.SetSizePoints(
      ReadFloat(object, "size_points"_L1, config.SizePoints()));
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
      ReadFloat(object, "area_height"_L1, config.AreaHeight()));
  config.SetFontSizePoints(
      ReadFloat(object, "font_size_points"_L1, config.FontSizePoints()));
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
      ReadFloat(object, "line_width"_L1, config.LineWidthDisabled()),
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
  const std::vector<QJsonObject> fixed =
      json_fields::ReadObjects(object, "fixed"_L1);
  for (std::size_t index = 0; index < fixed.size(); ++index) {
    json_fields::ReadAt(json_fields::ItemPlace("fixed"_L1, index), [&] {
      ShapeConfiguration config =
          set.GetShapeConfiguration(ReadString(fixed[index], "key"_L1, {}));
      FromJson(fixed[index], config);
      set.UpdateConfiguration(config);
    });
  }

  const std::vector<QJsonObject> categories =
      json_fields::ReadObjects(object, "categories"_L1);
  set.SyncToDateCategories(categories.size());
  for (std::size_t index = 0; index < categories.size(); ++index) {
    json_fields::ReadAt(json_fields::ItemPlace("categories"_L1, index), [&] {
      FromJson(categories[index], set.MutableCategoryConfigurations()[index]);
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
      .day = ReadFloat(object, "day_width"_L1, widths.day),
      .row_labels = ReadFloat(object, "row_labels_width"_L1, widths.row_labels),
      .legend_entry =
          ReadFloat(object, "legend_entry_width"_L1, widths.legend_entry),
  });
  sizing.SetFixesHeight(
      ReadBool(object, "fixes_height"_L1, sizing.FixesHeight()));
  sizing.SetFixedHeights({
      .parts = ReadFloats(object, "band_part_heights"_L1, heights.parts),
      .column_labels =
          ReadFloat(object, "column_labels_height"_L1, heights.column_labels),
      .legend = ReadFloat(object, "legend_height"_L1, heights.legend),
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
  config.SetYears({
      .first_year = ReadInt(object, "first_year"_L1, config.FirstYear()),
      .last_year = ReadInt(object, "last_year"_L1, config.LastYear()),
  });
  config.SetFitYearsToEntries(ReadBool(object, "fit_years_to_entries"_L1,
                                       config.IsFitYearsToEntries()));
  config.SetView(serialization_detail::CalendarViewFromNumber(
      ReadInt(object, "view"_L1, static_cast<int>(config.View()))));
  config.SetShowsAnnualCoverage(ReadBool(object, "shows_annual_coverage"_L1,
                                         config.ShowsAnnualCoverage()));
  config.SetBandProportions(
      ReadFloats(object, "band_proportions"_L1, config.GetBandProportions()));
  CalendarSizing sizing = config.Sizing();
  json_fields::ReadAt("sizing", [&] {
    FromJson(json_fields::ReadObject(object, "sizing"_L1), sizing);
  });
  config.SetSizing(sizing);
}

}  // namespace persistence
