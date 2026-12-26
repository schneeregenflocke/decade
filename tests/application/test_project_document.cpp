#include <gtest/gtest.h>

#include <QtCore/QObject>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

#include "application/event_bus.hpp"
#include "application/project_document.hpp"
#include "domain/csv_import_options.hpp"
#include "domain/date.hpp"
#include "domain/date_entry.hpp"
#include "domain/date_entry_list.hpp"
#include "domain/date_period.hpp"
#include "domain/font_config.hpp"
#include "domain/locale_config.hpp"
#include "domain/locale_format.hpp"
#include "domain/page_setup_config.hpp"
#include "domain/random_date_entries.hpp"
#include "domain/title_config.hpp"

namespace {

// Collects what the document publishes about its file path.
struct PathRecorder {
  std::vector<std::string> published;

  explicit PathRecorder(EventBus& bus) {
    QObject::connect(
        &bus.project_file_path, &domain::FilePathTopic::Published,
        [this](const std::string& path) { published.push_back(path); });
  }
};

std::string TempFilePath(const std::string& name) {
  return testing::TempDir() + name;
}

// Records the burst bracket together with the store publishes it encloses, in
// the order they arrive. That order is the whole point: a consumer may only
// see the stores inside one open bracket.
struct BurstRecorder {
  std::vector<std::string> events;

  explicit BurstRecorder(EventBus& bus) {
    QObject::connect(
        &bus.state_burst, &domain::StateBurstTopic::Published,
        [this](bool open) { events.emplace_back(open ? "open" : "close"); });
    QObject::connect(&bus.date_categories,
                     &domain::DateCategoriesTopic::Published,
                     [this](const std::vector<DateCategory>&) {
                       events.emplace_back("store");
                     });
    QObject::connect(&bus.date_entries, &domain::DateEntriesTopic::Published,
                     [this](const std::vector<DateEntry>&) {
                       events.emplace_back("store");
                     });
    QObject::connect(
        &bus.page_setup, &domain::PageSetupTopic::Published,
        [this](const PageSetupConfig&) { events.emplace_back("store"); });
    QObject::connect(
        &bus.font_config, &domain::FontConfigTopic::Published,
        [this](const FontConfig&) { events.emplace_back("store"); });
    QObject::connect(
        &bus.locale_config, &domain::LocaleConfigTopic::Published,
        [this](const LocaleConfig&) { events.emplace_back("store"); });
    QObject::connect(
        &bus.title_config, &domain::TitleConfigTopic::Published,
        [this](const TitleConfig&) { events.emplace_back("store"); });
    QObject::connect(
        &bus.shape_config_set, &domain::ShapeConfigSetTopic::Published,
        [this](const ShapeConfigSet&) { events.emplace_back("store"); });
    QObject::connect(
        &bus.calendar_config, &domain::CalendarConfigTopic::Published,
        [this](const CalendarConfig&) { events.emplace_back("store"); });
    QObject::connect(
        &bus.png_export_config, &domain::PngExportConfigTopic::Published,
        [this](const PngExportConfig&) { events.emplace_back("store"); });
  }

  [[nodiscard]] bool EveryStoreInsideOneBracket() const {
    int depth = 0;
    int stores = 0;
    for (const std::string& event : events) {
      if (event == "open") {
        ++depth;
      } else if (event == "close") {
        --depth;
      } else if (depth != 1) {
        return false;
      } else {
        ++stores;
      }
      if (depth < 0) {
        return false;
      }
    }
    return depth == 0 && stores > 0;
  }
};

// A page without a size is the one default no project file may hold.
void SetPageSize(application::ProjectDocument& document) {
  PageSetupConfig page_setup;
  page_setup.SetSize({297.0F, 210.0F});
  document.PageSetup().ReceivePageSetup(page_setup);
}

}  // namespace

// The file path has no store: loading and saving alone set it, and the display
// learns it over the topic alone.
TEST(ProjectDocumentTest, SavePublishesFilePath) {
  EventBus bus;
  LocaleFormatter formatter("de_CH");
  application::ProjectDocument document(bus, formatter);
  const PathRecorder recorder(bus);

  const std::string path = TempFilePath("decade_document_save.json");
  ASSERT_FALSE(document.SaveProject(path).has_value());

  EXPECT_EQ(recorder.published, std::vector<std::string>{path});
  EXPECT_EQ(document.FilePath(), path);
}

TEST(ProjectDocumentTest, LoadPublishesFilePath) {
  EventBus bus;
  LocaleFormatter formatter("de_CH");
  application::ProjectDocument document(bus, formatter);
  SetPageSize(document);

  const std::string path = TempFilePath("decade_document_load.json");
  ASSERT_FALSE(document.SaveProject(path).has_value());

  const PathRecorder recorder(bus);
  ASSERT_FALSE(document.LoadProject(path).has_value());

  EXPECT_EQ(recorder.published, std::vector<std::string>{path});
}

// A failed load must misplace neither the path nor the display.
TEST(ProjectDocumentTest, FailedLoadKeepsFilePath) {
  EventBus bus;
  LocaleFormatter formatter("de_CH");
  application::ProjectDocument document(bus, formatter);

  const std::string path = TempFilePath("decade_document_kept.json");
  ASSERT_FALSE(document.SaveProject(path).has_value());

  const PathRecorder recorder(bus);
  ASSERT_TRUE(
      document.LoadProject(TempFilePath("decade_missing.json")).has_value());

  EXPECT_TRUE(recorder.published.empty());
  EXPECT_EQ(document.FilePath(), path);
}

// Otherwise the font of the project open before would stay.
TEST(ProjectDocumentTest, AProjectWithoutAFontTakesTheDefault) {
  EventBus bus;
  LocaleFormatter formatter("de_CH");
  FontConfig desktop_font;
  desktop_font.SetFamily("Lato");
  application::ProjectDocument document(bus, formatter, desktop_font);
  FontConfig chosen;
  chosen.SetFamily("Nimbus Roman");
  document.FontConfiguration().ReceiveFontConfig(chosen);
  const std::string path = TempFilePath("decade_document_no_font.json");
  std::ofstream(path) << R"({"format_version": 1,
                             "page_setup": {"size": [297, 210]}})";

  ASSERT_EQ(document.LoadProject(path), std::nullopt);

  EXPECT_EQ(document.FontConfiguration().Get(), desktop_font);
}

TEST(ProjectDocumentTest, TheProjectKeepsItsLocale) {
  EventBus bus;
  LocaleFormatter formatter("de_CH");
  application::ProjectDocument document(bus, formatter);
  SetPageSize(document);
  LocaleConfig french;
  french.SetName("fr_CH");
  document.LocaleConfiguration().ReceiveLocaleConfig(french);
  EXPECT_TRUE(document.HasUnsavedChanges());
  const std::string path = TempFilePath("decade_document_locale.json");
  ASSERT_FALSE(document.SaveProject(path).has_value());

  document.LocaleConfiguration().ReceiveLocaleConfig(LocaleConfig());
  ASSERT_EQ(formatter.LocaleName(), "de_CH");
  ASSERT_EQ(document.LoadProject(path), std::nullopt);

  EXPECT_EQ(document.LocaleConfiguration().Get(), french);
  EXPECT_EQ(formatter.LocaleName(), "fr_CH");
}

// Files from before the locale joined name none.
TEST(ProjectDocumentTest, AProjectWithoutALocaleFollowsTheDesktop) {
  EventBus bus;
  LocaleFormatter formatter("de_CH");
  application::ProjectDocument document(bus, formatter);
  LocaleConfig french;
  french.SetName("fr_CH");
  document.LocaleConfiguration().ReceiveLocaleConfig(french);
  const std::string path = TempFilePath("decade_document_no_locale.json");
  std::ofstream(path) << R"({"format_version": 1,
                             "page_setup": {"size": [297, 210]}})";

  ASSERT_EQ(document.LoadProject(path), std::nullopt);

  EXPECT_EQ(formatter.LocaleName(), "de_CH");
}

TEST(ProjectDocumentTest, FreshDocumentHasNoFilePath) {
  EventBus bus;
  LocaleFormatter formatter("de_CH");
  const application::ProjectDocument document(bus, formatter);

  EXPECT_FALSE(document.HasFilePath());
}

// Loading fills six stores one after another and every one of them publishes.
// Whoever rebuilds on that must be able to do it once, so the publishes have to
// arrive inside one bracket (#36).
TEST(ProjectDocumentTest, LoadBracketsEveryStorePublishInOneBurst) {
  EventBus bus;
  LocaleFormatter formatter("de_CH");
  application::ProjectDocument document(bus, formatter);
  SetPageSize(document);

  const std::string path = TempFilePath("decade_document_burst.json");
  ASSERT_FALSE(document.SaveProject(path).has_value());

  const BurstRecorder recorder(bus);
  ASSERT_FALSE(document.LoadProject(path).has_value());

  EXPECT_TRUE(recorder.EveryStoreInsideOneBracket()) << recorder.events.size();
}

// The same for the CSV import, which publishes the entries and the title. The
// file gets written here rather than taken from examples/, so the test does not
// hang on the working directory.
TEST(ProjectDocumentTest, CsvImportBracketsItsPublishes) {
  const std::string csv_path = TempFilePath("decade_document_burst.csv");
  {
    std::ofstream csv(csv_path);
    ASSERT_TRUE(csv.is_open());
    csv << "23.09.1998,24.11.1998\n23.12.1998,16.01.1999\n";
  }

  EventBus bus;
  LocaleFormatter formatter("de_CH");
  application::ProjectDocument document(bus, formatter);

  const BurstRecorder recorder(bus);
  ASSERT_TRUE(document.ImportCsv(csv_path).has_value());

  EXPECT_TRUE(recorder.EveryStoreInsideOneBracket()) << recorder.events.size();
}

// A failed load closes its bracket too — otherwise a consumer would hold its
// rebuild for the rest of the session.
TEST(ProjectDocumentTest, AFailedLoadStillClosesTheBurst) {
  EventBus bus;
  LocaleFormatter formatter("de_CH");
  application::ProjectDocument document(bus, formatter);

  std::vector<bool> brackets;
  QObject::connect(&bus.state_burst, &domain::StateBurstTopic::Published,
                   [&](bool open) { brackets.push_back(open); });
  ASSERT_TRUE(document.LoadProject(TempFilePath("decade_no_such_file.json"))
                  .has_value());

  EXPECT_EQ(brackets, (std::vector<bool>{true, false}));
}

namespace {

std::string WriteCsv(const std::string& name, const std::string& content) {
  const std::string csv_path = TempFilePath(name);
  std::ofstream csv(csv_path);
  csv << content;
  return csv_path;
}

std::string WriteOneEntryCsv(const std::string& name) {
  return WriteCsv(name, "23.09.1998,24.11.1998\n");
}

}  // namespace

// The file gets read in full before a store hears of it.
TEST(ProjectDocumentTest, AFailedLoadLeavesTheDocumentAlone) {
  EventBus bus;
  LocaleFormatter formatter("de_CH");
  application::ProjectDocument document(bus, formatter);
  ASSERT_TRUE(
      document.ImportCsv(WriteOneEntryCsv("decade_untouched.csv")).has_value());
  const std::string path = TempFilePath("decade_document_broken.json");
  std::ofstream(path) << R"({"format_version": 1, "page_setup":
                             {"size": [297, 210]}, "title": 7})";

  ASSERT_TRUE(document.LoadProject(path).has_value());

  EXPECT_EQ(document.DateEntries().Get().Items().size(), 1U);
  EXPECT_EQ(document.TitleConfiguration().Get().TitleText(),
            "decade_untouched");
}

TEST(ProjectDocumentTest, AProjectWithoutCategoriesLoadsWithTheDefaultOne) {
  EventBus bus;
  LocaleFormatter formatter("de_CH");
  application::ProjectDocument document(bus, formatter);
  const std::string path = TempFilePath("decade_document_sparse.json");
  std::ofstream(path) << R"({"format_version": 1, "page_setup":
                             {"size": [297, 210]}})";

  ASSERT_EQ(document.LoadProject(path), std::nullopt);

  ASSERT_EQ(document.DateCategories().Get().Items().size(), 1U);
  EXPECT_EQ(document.DateCategories().Get().Items()[0].GetName(), "Default");
}

TEST(ProjectDocumentTest, CsvImportTitlesTheCalendarAfterTheFile) {
  const std::string csv_path = WriteOneEntryCsv("decade_trips_2024.csv");
  EventBus bus;
  LocaleFormatter formatter("de_CH");
  application::ProjectDocument document(bus, formatter);

  ASSERT_TRUE(document.ImportCsv(csv_path).has_value());

  EXPECT_EQ(document.TitleConfiguration().Get().TitleText(),
            "decade_trips_2024");
}

TEST(ProjectDocumentTest, CsvImportKeepsTheTitleWhenTheOptionIsOff) {
  const std::string csv_path = WriteOneEntryCsv("decade_trips_2025.csv");
  EventBus bus;
  LocaleFormatter formatter("de_CH");
  application::ProjectDocument document(bus, formatter);
  const std::string title_before =
      document.TitleConfiguration().Get().TitleText();
  CsvImportOptions options;
  options.SetTitleFromFileName(false);
  document.ReceiveCsvImportOptions(options);

  ASSERT_TRUE(document.ImportCsv(csv_path).has_value());

  EXPECT_EQ(document.TitleConfiguration().Get().TitleText(), title_before);
}

// The import used to clear the entries for whatever it could not read, and to
// rename the calendar after it.
TEST(ProjectDocumentTest, FailedCsvImportLeavesTheDocumentAlone) {
  EventBus bus;
  LocaleFormatter formatter("de_CH");
  application::ProjectDocument document(bus, formatter);
  ASSERT_TRUE(
      document.ImportCsv(WriteOneEntryCsv("decade_kept.csv")).has_value());
  const BurstRecorder recorder(bus);

  for (const std::string& path :
       {TempFilePath("decade_no_such_file.csv"),
        WriteCsv("decade_nothing.csv", ""),
        WriteCsv("decade_no_dates.csv", "one,two\nthree,four\n")}) {
    EXPECT_FALSE(document.ImportCsv(path).has_value()) << path;
    EXPECT_EQ(document.DateEntries().Get().Items().size(), 1U) << path;
    EXPECT_EQ(document.TitleConfiguration().Get().TitleText(), "decade_kept")
        << path;
  }
  EXPECT_TRUE(recorder.events.empty());
}

TEST(ProjectDocumentTest, CsvImportNamesTheRowsItLeftOut) {
  EventBus bus;
  LocaleFormatter formatter("de_CH");
  application::ProjectDocument document(bus, formatter);

  const auto clean = document.ImportCsv(WriteOneEntryCsv("decade_clean.csv"));
  ASSERT_TRUE(clean.has_value());
  EXPECT_FALSE(clean->has_value());

  const auto partial = document.ImportCsv(
      WriteCsv("decade_partial.csv", "from,to\n23.09.1998,24.11.1998\nx\n"));
  ASSERT_TRUE(partial.has_value());
  EXPECT_EQ(*partial, "Rows without a valid period were left out: 1, 3");
  EXPECT_EQ(document.DateEntries().Get().Items().size(), 1U);

  std::string rows = "23.09.1998,24.11.1998\n";
  for (int row = 0; row < 12; ++row) {
    rows += "x\n";
  }
  const auto many = document.ImportCsv(WriteCsv("decade_many.csv", rows));
  ASSERT_TRUE(many.has_value());
  EXPECT_EQ(*many,
            "Rows without a valid period were left out: "
            "2, 3, 4, 5, 6, 7, 8, 9, 10, 11 and 2 more");
}

namespace {

class UnsavedChangesTest : public testing::Test {
 protected:
  UnsavedChangesTest() {
    SetPageSize(document_);
    document_.DateCategories().SendDefaultValues();
    document_.MarkAsSaved();
  }

  void SetTitle(const std::string& text) {
    TitleConfig title = document_.TitleConfiguration().Get();
    title.SetTitleText(text);
    document_.TitleConfiguration().ReceiveTitleConfig(title);
  }

  application::ProjectDocument& document() { return document_; }

  // Every state published from here on.
  std::vector<bool>& Published() {
    QObject::connect(&bus_.unsaved_changes,
                     &domain::UnsavedChangesTopic::Published, &recorder_,
                     [this](bool unsaved) { published_.push_back(unsaved); });
    return published_;
  }

 private:
  std::vector<bool> published_;
  QObject recorder_;
  EventBus bus_;
  LocaleFormatter formatter_{"de_CH"};
  application::ProjectDocument document_{bus_, formatter_};
};

}  // namespace

TEST(ProjectDocumentTest, AFreshDocumentHasNothingToLose) {
  EventBus bus;
  LocaleFormatter formatter("de_CH");
  const application::ProjectDocument document(bus, formatter);

  EXPECT_FALSE(document.HasUnsavedChanges());
}

TEST_F(UnsavedChangesTest, AnEditIsOneUntilItIsTakenBack) {
  SetTitle("One");
  document().MarkAsSaved();

  SetTitle("Two");
  EXPECT_TRUE(document().HasUnsavedChanges());

  SetTitle("One");
  EXPECT_FALSE(document().HasUnsavedChanges());
}

TEST_F(UnsavedChangesTest, AnotherFontIsOne) {
  FontConfig font = document().FontConfiguration().Get();
  font.SetSizePoints(font.SizePoints() + 1.0F);
  document().FontConfiguration().ReceiveFontConfig(font);

  EXPECT_TRUE(document().HasUnsavedChanges());
}

TEST_F(UnsavedChangesTest, SavingEndsThem) {
  SetTitle("Edited");

  ASSERT_EQ(document().SaveProject(TempFilePath("decade_unsaved.json")),
            std::nullopt);

  EXPECT_FALSE(document().HasUnsavedChanges());
}

TEST_F(UnsavedChangesTest, AFailedSaveKeepsThem) {
  SetTitle("Edited");

  ASSERT_TRUE(
      document().SaveProject("/nonexistent-dir/decade.json").has_value());

  EXPECT_TRUE(document().HasUnsavedChanges());
}

TEST_F(UnsavedChangesTest, LoadingEndsThem) {
  const std::string path = TempFilePath("decade_unsaved_load.json");
  ASSERT_TRUE(document()
                  .ImportCsv(WriteOneEntryCsv("decade_unsaved_load.csv"))
                  .has_value());
  ASSERT_EQ(document().SaveProject(path), std::nullopt);
  SetTitle("Edited");

  ASSERT_EQ(document().LoadProject(path), std::nullopt);

  EXPECT_FALSE(document().HasUnsavedChanges());
}

// The stores fill in what an older file does not know.
TEST_F(UnsavedChangesTest, ALoadedFileWithMissingFieldsHasNone) {
  const std::string path = TempFilePath("decade_unsaved_sparse.json");
  std::ofstream(path) << R"({"format_version": 1, "page_setup":
                             {"size": [297, 210]}, "date_entries":
                             [{"interval_begin": "2019-03-01",
                              "interval_end": "2021-04-01"}]})";

  ASSERT_EQ(document().LoadProject(path), std::nullopt);

  EXPECT_FALSE(document().HasUnsavedChanges());
}

TEST_F(UnsavedChangesTest, AFailedLoadKeepsThem) {
  SetTitle("Edited");

  ASSERT_TRUE(document()
                  .LoadProject(TempFilePath("decade_no_such_file.json"))
                  .has_value());

  EXPECT_TRUE(document().HasUnsavedChanges());
}

TEST_F(UnsavedChangesTest, AnImportedCsvFileIsOne) {
  ASSERT_TRUE(
      document().ImportCsv(WriteOneEntryCsv("decade_unsaved.csv")).has_value());

  EXPECT_TRUE(document().HasUnsavedChanges());
}

TEST_F(UnsavedChangesTest, TheTopicTellsOfEveryTurnOnce) {
  SetTitle("One");
  document().MarkAsSaved();
  const std::vector<bool>& published = Published();

  SetTitle("Two");
  SetTitle("Three");
  EXPECT_EQ(published, (std::vector<bool>{true}));

  SetTitle("One");
  EXPECT_EQ(published, (std::vector<bool>{true, false}));
}

// The stores change one after another, and none of the states between counts.
TEST_F(UnsavedChangesTest, LoadingTellsOfItsEndAlone) {
  const std::string path = TempFilePath("decade_unsaved_topic.json");
  ASSERT_EQ(document().SaveProject(path), std::nullopt);
  const std::vector<bool>& published = Published();
  ASSERT_EQ(document().LoadProject(path), std::nullopt);
  EXPECT_TRUE(published.empty());

  SetTitle("Edited");
  ASSERT_EQ(document().LoadProject(path), std::nullopt);

  EXPECT_EQ(published, (std::vector<bool>{true, false}));
}

TEST(ProjectDocumentTest, RandomEntriesJoinThePresentOnesOrReplaceThem) {
  EventBus bus;
  LocaleFormatter locale_formatter("de_CH");
  application::ProjectDocument document(bus, locale_formatter);
  DateEntry present;
  present.SetDateInterval(
      DatePeriod(Date::FromYmd(2001, 1, 1), Date::FromYmd(2001, 1, 5)));
  document.DateEntries().ReceiveDateEntries({present});
  RandomEntriesRequest request{
      .window =
          DatePeriod(Date::FromYmd(2030, 1, 1), Date::FromYmd(2031, 1, 1)),
      .probability = 0.5,
  };

  document.CreateRandomEntries(request);

  const DateEntryList& entries = document.DateEntries().Get();
  EXPECT_GT(entries.Items().size(), 1U);
  EXPECT_EQ(entries.FirstYear(), 2001);
  EXPECT_TRUE(document.HasUnsavedChanges());

  request.replaces_entries = true;
  document.CreateRandomEntries(request);

  EXPECT_EQ(entries.FirstYear(), 2030);
}
