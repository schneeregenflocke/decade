#include <gtest/gtest.h>

#include <QtCore/QByteArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <glm/vec4.hpp>
#include <string>
#include <string_view>
#include <vector>

#include "domain/band_part.hpp"
#include "domain/calendar_config.hpp"
#include "domain/calendar_sizing.hpp"
#include "domain/calendar_view.hpp"
#include "domain/date.hpp"
#include "domain/date_category.hpp"
#include "domain/date_entry.hpp"
#include "domain/date_period.hpp"
#include "domain/font_config.hpp"
#include "domain/locale_config.hpp"
#include "domain/page_setup_config.hpp"
#include "domain/png_export_config.hpp"
#include "domain/shape_configuration.hpp"
#include "domain/title_config.hpp"
#include "infrastructure/persistence/json_fields.hpp"
#include "infrastructure/persistence/value_serialization.hpp"

namespace {

using persistence::json_fields::FormatError;

QJsonObject Parse(std::string_view json) {
  return QJsonDocument::fromJson(
             QByteArray(json.data(), static_cast<qsizetype>(json.size())))
      .object();
}

template <typename Value>
Value Read(std::string_view json) {
  Value value;
  persistence::FromJson(Parse(json), value);
  return value;
}

// Through the text and not the object alone, so the number formatting counts.
template <typename Value>
Value RoundTrip(const Value& value) {
  return Read<Value>(
      QJsonDocument(persistence::ToJson(value)).toJson().toStdString());
}

}  // namespace

// Every round trip below moves each field off its default: a key that reads
// differently than it writes would otherwise pass as the default.
TEST(ValueSerializationTest, DateEntryRoundTrip) {
  DateEntry entry;
  entry.SetDateInterval(
      DatePeriod(Date::FromYmd(1998, 9, 23), Date::FromYmd(1998, 11, 25)));
  entry.SetCategory(2);

  const auto loaded = RoundTrip(entry);

  EXPECT_EQ(loaded.GetDateInterval(), entry.GetDateInterval());
  EXPECT_EQ(loaded.GetCategory(), 2);
}

TEST(ValueSerializationTest, DateCategoryRoundTrip) {
  DateCategory category("Gruppe äöü");
  category.SetNumber(3);

  const auto loaded = RoundTrip(category);

  EXPECT_EQ(loaded.GetName(), "Gruppe äöü");
  EXPECT_EQ(loaded.GetNumber(), 3);
}

TEST(ValueSerializationTest, PageSetupConfigRoundTrip) {
  PageSetupConfig config;
  config.SetSize({297.0F, 210.5F});
  config.SetMargins({1.1F, 2.2F, 3.3F, 4.4F});
  config.SetOrientation(1);

  const auto loaded = RoundTrip(config);

  EXPECT_EQ(loaded.Size(), config.Size());
  EXPECT_EQ(loaded.Margins(), config.Margins());
  EXPECT_EQ(loaded.Orientation(), 1);
}

TEST(ValueSerializationTest, FontConfigRoundTrip) {
  FontConfig config;
  config.SetFamily("Größe");
  config.SetStyleName("Condensed SemiBold Italic");
  config.SetWeight(600);
  config.SetSlant(FontSlant::kItalic);
  config.SetSizePoints(12.5F);

  const auto loaded = RoundTrip(config);

  EXPECT_EQ(loaded.Family(), "Größe");
  EXPECT_EQ(loaded.StyleName(), "Condensed SemiBold Italic");
  EXPECT_EQ(loaded.Weight(), 600);
  EXPECT_EQ(loaded.Slant(), FontSlant::kItalic);
  EXPECT_EQ(loaded.SizePoints(), 12.5F);
}

TEST(ValueSerializationTest, LocaleConfigRoundTrip) {
  LocaleConfig config;
  config.SetName("fr_CH");

  EXPECT_EQ(RoundTrip(config).Name(), "fr_CH");
  EXPECT_EQ(RoundTrip(LocaleConfig()).Name(), "");
}

TEST(ValueSerializationTest, TitleConfigRoundTrip) {
  TitleConfig config;
  config.SetAreaHeight(12.3F);
  config.SetFontSizePoints(17.5F);
  config.SetTitleText("Zeile \"eins\"\nZeile <zwei>");
  config.SetTextColor({0.1F, 0.2F, 0.3F, 0.4F});

  const auto loaded = RoundTrip(config);

  EXPECT_EQ(loaded.AreaHeight(), 12.3F);
  EXPECT_EQ(loaded.FontSizePoints(), 17.5F);
  EXPECT_EQ(loaded.TitleText(), config.TitleText());
  EXPECT_EQ(loaded.TextColor(), config.TextColor());
}

TEST(ValueSerializationTest, ShapeConfigSetRoundTrip) {
  const ShapeConfiguration fixed(
      std::string(ShapeConfigSet::kDayShapesKey), false, false, 0.7F,
      ShapeConfiguration::OutlineColorValue{{0.1F, 0.2F, 0.3F, 0.4F}},
      ShapeConfiguration::FillColorValue{{0.5F, 0.6F, 0.7F, 0.8F}});
  ShapeConfigSet set;
  ASSERT_TRUE(set.UpdateConfiguration(fixed));
  set.SyncToDateCategories(2);
  ASSERT_TRUE(set.SetCategoryColor(1, {0.9F, 0.8F, 0.7F}));

  const auto loaded = RoundTrip(set);

  const ShapeConfiguration day =
      loaded.GetShapeConfiguration(ShapeConfigSet::kDayShapesKey);
  EXPECT_FALSE(day.OutlineVisible());
  EXPECT_FALSE(day.FillVisible());
  EXPECT_EQ(day.LineWidthDisabled(), 0.7F);
  EXPECT_EQ(day.OutlineColorDisabled(), fixed.OutlineColorDisabled());
  EXPECT_EQ(day.FillColorDisabled(), fixed.FillColorDisabled());
  EXPECT_EQ(loaded.FixedConfigurations().size(),
            set.FixedConfigurations().size());
  ASSERT_EQ(loaded.CategoryConfigurations().size(), 2U);
  EXPECT_EQ(loaded.GetDynamicConfiguration(1).Key(),
            set.GetDynamicConfiguration(1).Key());
  EXPECT_EQ(loaded.GetDynamicConfiguration(1).FillColorDisabled(),
            set.GetDynamicConfiguration(1).FillColorDisabled());
}

TEST(ValueSerializationTest, CalendarConfigRoundTrip) {
  CalendarConfig config;
  config.SetYears({.first_year = 1998, .last_year = 2003});
  config.SetFitYearsToEntries(false);
  config.SetShowsAnnualCoverage(false);
  config.SetView(CalendarView::kAllYearsInOneRow);
  config.SetBandProportions({1.0F, 2.0F, 3.0F, 4.0F, 5.0F, 6.0F, 7.0F});
  CalendarSizing sizing;
  sizing.SetFixesWidth(true);
  sizing.SetFixedWidths(
      {.day = 0.5F, .row_labels = 12.0F, .legend_entry = 40.0F});
  sizing.SetFixesHeight(true);
  sizing.SetFixedHeights({.parts = {0.5F, 1.0F, 0.5F, 2.0F, 0.5F, 1.5F, 0.25F},
                          .column_labels = 5.0F,
                          .legend = 7.0F});
  config.SetSizing(sizing);

  const auto loaded = RoundTrip(config);

  EXPECT_EQ(loaded.FirstYear(), 1998);
  EXPECT_EQ(loaded.LastYear(), 2003);
  EXPECT_FALSE(loaded.IsFitYearsToEntries());
  EXPECT_FALSE(loaded.ShowsAnnualCoverage());
  EXPECT_EQ(loaded.View(), CalendarView::kAllYearsInOneRow);
  EXPECT_EQ(loaded.GetBandProportions(), config.GetBandProportions());
  EXPECT_TRUE(loaded.Sizing().FixesWidth());
  EXPECT_FLOAT_EQ(loaded.Sizing().FixedWidths().day, 0.5F);
  EXPECT_FLOAT_EQ(loaded.Sizing().FixedWidths().row_labels, 12.0F);
  EXPECT_FLOAT_EQ(loaded.Sizing().FixedWidths().legend_entry, 40.0F);
  EXPECT_TRUE(loaded.Sizing().FixesHeight());
  EXPECT_EQ(loaded.Sizing().FixedHeights().parts,
            (BandHeights{0.5F, 1.0F, 0.5F, 2.0F, 0.5F, 1.5F, 0.25F}));
  EXPECT_FLOAT_EQ(loaded.Sizing().FixedHeights().column_labels, 5.0F);
  EXPECT_FLOAT_EQ(loaded.Sizing().FixedHeights().legend, 7.0F);
}

TEST(ValueSerializationTest, EveryViewSurvivesTheRoundTrip) {
  for (const CalendarView view : kCalendarViews) {
    CalendarConfig config;
    config.SetView(view);
    EXPECT_EQ(RoundTrip(config).View(), view) << CalendarViewName(view);
  }
}

// Project files carry the numbers.
TEST(ValueSerializationTest, TheViewsKeepTheirNumbers) {
  using persistence::serialization_detail::CalendarViewFromNumber;
  EXPECT_EQ(CalendarViewFromNumber(0), CalendarView::kYearPerRow);
  EXPECT_EQ(CalendarViewFromNumber(1), CalendarView::kAllYearsInOneRow);
  EXPECT_EQ(CalendarViewFromNumber(2), CalendarView::kQuarterPerRow);
  EXPECT_EQ(CalendarViewFromNumber(3), CalendarView::kHalfYearPerRow);
  EXPECT_EQ(CalendarViewFromNumber(4), CalendarView::kTwoYearsPerRow);
}

TEST(ValueSerializationTest, UnknownViewNumberFallsBackToAYearPerRow) {
  EXPECT_EQ(persistence::serialization_detail::CalendarViewFromNumber(-1),
            CalendarView::kYearPerRow);
  EXPECT_EQ(persistence::serialization_detail::CalendarViewFromNumber(99),
            CalendarView::kYearPerRow);
}

TEST(ValueSerializationTest, PngExportConfigRoundTrip) {
  PngExportConfig config;
  config.SetDpi(450);
  config.SetMsaaSamples(4);
  config.SetFilePath("out/a.png");

  const auto loaded = RoundTrip(config);

  EXPECT_EQ(loaded.Dpi(), 450);
  EXPECT_EQ(loaded.MsaaSamples(), 4);
  EXPECT_EQ(loaded.FilePath(), "out/a.png");
}

TEST(ValueSerializationTest, FloatsReadAsPeopleWriteThem) {
  EXPECT_EQ(persistence::json_fields::FloatToJson(0.7F).toDouble(), 0.7);
}

TEST(ValueSerializationTest, MissingFieldsKeepTheDefaults) {
  const CalendarConfig defaults;

  const auto loaded =
      Read<CalendarConfig>(R"({"last_year": 2020, "sizing": {}})");

  EXPECT_EQ(loaded.LastYear(), 2020);
  EXPECT_EQ(loaded.FirstYear(), defaults.FirstYear());
  EXPECT_EQ(loaded.View(), defaults.View());
  EXPECT_EQ(loaded.GetBandProportions(), defaults.GetBandProportions());
  EXPECT_EQ(loaded.Sizing().FixedWidths().day,
            defaults.Sizing().FixedWidths().day);
}

TEST(ValueSerializationTest, UnknownFieldsGetIgnored) {
  const auto loaded = Read<PngExportConfig>(
      R"({"dpi": 450, "colour_profile": {"name": "sRGB"}})");

  EXPECT_EQ(loaded.Dpi(), 450);
}

// A shape a later version adds is absent from an older file, and one of its
// fields may be too: both keep what that very shape defaults to.
TEST(ValueSerializationTest, ShapesMissingInTheFileKeepTheirDefaults) {
  const ShapeConfigSet defaults;

  const auto loaded = Read<ShapeConfigSet>(R"({
    "fixed": [{"key": "sunday_shapes", "line_width": 3},
              {"key": "from_the_future", "line_width": 9}],
    "categories": [{"line_width": 2}]})");

  EXPECT_EQ(loaded.FixedConfigurations().size(),
            defaults.FixedConfigurations().size());
  const auto sunday =
      loaded.GetShapeConfiguration(ShapeConfigSet::kSundayShapesKey);
  EXPECT_EQ(sunday.LineWidthDisabled(), 3.0F);
  EXPECT_EQ(sunday.FillColorDisabled(),
            defaults.GetShapeConfiguration(ShapeConfigSet::kSundayShapesKey)
                .FillColorDisabled());
  ASSERT_EQ(loaded.CategoryConfigurations().size(), 1U);
  EXPECT_EQ(loaded.GetDynamicConfiguration(0).LineWidthDisabled(), 2.0F);
  EXPECT_EQ(loaded.GetDynamicConfiguration(0).Key(),
            ShapeConfigSet::DynamicConfigurationKey(0));
}

// Whoever deletes a category by hand leaves the keys of the later ones as they
// were.
TEST(ValueSerializationTest, ACategoryShapeTakesItsKeyFromItsPlace) {
  const auto loaded = Read<ShapeConfigSet>(
      R"({"categories": [{"key": "category_7", "line_width": 2}]})");

  EXPECT_EQ(loaded.GetDynamicConfiguration(0).Key(),
            ShapeConfigSet::DynamicConfigurationKey(0));
  EXPECT_EQ(loaded.GetDynamicConfiguration(0).LineWidthDisabled(), 2.0F);
}

TEST(ValueSerializationTest, FieldsOfTheWrongTypeThrow) {
  EXPECT_THROW(Read<PngExportConfig>(R"({"dpi": "450"})"), FormatError);
  EXPECT_THROW(Read<PngExportConfig>(R"({"dpi": 1.5})"), FormatError);
  EXPECT_THROW(Read<PngExportConfig>(R"({"dpi": 1e12})"), FormatError);
  EXPECT_THROW(Read<PngExportConfig>(R"({"file_path": null})"), FormatError);
  EXPECT_THROW(Read<TitleConfig>(R"({"area_height": 1e300})"), FormatError);
  EXPECT_THROW(Read<TitleConfig>(R"({"area_height": true})"), FormatError);
  EXPECT_THROW(Read<TitleConfig>(R"({"text_color": [0, 0, 0]})"), FormatError);
  EXPECT_THROW(Read<TitleConfig>(R"({"text_color": [0, 0, 0, "1"]})"),
               FormatError);
  EXPECT_THROW(Read<CalendarConfig>(R"({"fit_years_to_entries": 1})"),
               FormatError);
  EXPECT_THROW(Read<CalendarConfig>(R"({"sizing": []})"), FormatError);
  EXPECT_THROW(Read<ShapeConfigSet>(R"({"fixed": {}})"), FormatError);
  EXPECT_THROW(Read<ShapeConfigSet>(R"({"fixed": [1]})"), FormatError);
}

TEST(ValueSerializationTest, FieldsWithoutADefaultAreRequired) {
  EXPECT_THROW(Read<PageSetupConfig>(R"({"orientation": 1})"), FormatError);
  EXPECT_THROW(Read<DateEntry>(R"({"interval_begin": "2030-01-01"})"),
               FormatError);
  EXPECT_THROW(Read<DateEntry>(R"({"interval_begin": "2030-01-01",
                                   "interval_end": "2030-02-31"})"),
               FormatError);
}

// Regression: such an entry vanished on load, and the next save lost it.
TEST(ValueSerializationTest, AnEntryThatEndsBeforeItBeginsIsRefused) {
  for (const auto* end : {"2029-12-31", "2030-01-01"}) {
    EXPECT_THROW(Read<DateEntry>(
                     R"({"interval_begin": "2030-01-01", "interval_end": ")" +
                     std::string(end) + "\"}"),
                 FormatError)
        << end;
  }
}

TEST(ValueSerializationTest, ValuesThatCannotBeRightThrow) {
  EXPECT_THROW(Read<PageSetupConfig>(R"({"size": [0, 210]})"), FormatError);
  EXPECT_THROW(Read<PageSetupConfig>(R"({"size": [297, -1]})"), FormatError);
  EXPECT_THROW(Read<PageSetupConfig>(
                   R"({"size": [297, 210], "margins": [1, 1, 1, -1]})"),
               FormatError);
  EXPECT_THROW(
      Read<PageSetupConfig>(R"({"size": [297, 210], "orientation": 2})"),
      FormatError);
  EXPECT_THROW(Read<PngExportConfig>(R"({"dpi": 0})"), FormatError);
  EXPECT_THROW(Read<PngExportConfig>(R"({"dpi": 2401})"), FormatError);
  EXPECT_THROW(Read<PngExportConfig>(R"({"msaa_samples": 6})"), FormatError);
  EXPECT_THROW(Read<FontConfig>(R"({"weight": 0})"), FormatError);
  EXPECT_THROW(Read<FontConfig>(R"({"slant": 3})"), FormatError);
  EXPECT_THROW(Read<FontConfig>(R"({"size_points": 0})"), FormatError);
  EXPECT_THROW(Read<LocaleConfig>(R"({"name": "nowhere"})"), FormatError);
  EXPECT_THROW(Read<TitleConfig>(R"({"area_height": -1})"), FormatError);
  EXPECT_THROW(Read<TitleConfig>(R"({"font_size_points": 0})"), FormatError);
  EXPECT_THROW(Read<TitleConfig>(R"({"text_color": [255, 0, 0, 1]})"),
               FormatError);
  EXPECT_THROW(Read<ShapeConfigSet>(R"({"fixed": [{"line_width": 1}]})"),
               FormatError);
  EXPECT_THROW(Read<ShapeConfigSet>(R"({"fixed": [{"key": "day_shapes"},
                                                  {"key": "day_shapes"}]})"),
               FormatError);
  EXPECT_THROW(Read<ShapeConfigSet>(R"({"categories": [{"line_width": -1}]})"),
               FormatError);
  EXPECT_THROW(Read<CalendarConfig>(R"({"first_year": 1399})"), FormatError);
  EXPECT_THROW(Read<CalendarConfig>(R"({"last_year": 10000})"), FormatError);
  EXPECT_THROW(
      Read<CalendarConfig>(R"({"first_year": 2020, "last_year": 2019})"),
      FormatError);
  EXPECT_THROW(
      Read<CalendarConfig>(R"({"band_proportions": [1, 1, 1, -1, 1, 1, 1]})"),
      FormatError);
  EXPECT_THROW(Read<CalendarConfig>(R"({"sizing": {"day_width": 0}})"),
               FormatError);
  EXPECT_THROW(Read<CalendarConfig>(R"({"sizing": {"legend_height": -1}})"),
               FormatError);
}
