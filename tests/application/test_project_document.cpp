#include <gtest/gtest.h>

#include <QtCore/QObject>
#include <fstream>
#include <string>
#include <vector>

#include "application/event_bus.hpp"
#include "application/project_document.hpp"
#include "domain/csv_import_options.hpp"
#include "domain/date_format.hpp"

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
// see the six stores inside one open bracket.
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
        &bus.title_config, &domain::TitleConfigTopic::Published,
        [this](const TitleConfig&) { events.emplace_back("store"); });
    QObject::connect(
        &bus.shape_config_set, &domain::ShapeConfigSetTopic::Published,
        [this](const ShapeConfigSet&) { events.emplace_back("store"); });
    QObject::connect(
        &bus.calendar_config, &domain::CalendarConfigTopic::Published,
        [this](const CalendarConfig&) { events.emplace_back("store"); });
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

}  // namespace

// The file path has no store: loading and saving alone set it, and the display
// learns it over the topic alone.
TEST(ProjectDocumentTest, SavePublishesFilePath) {
  EventBus bus;
  LocaleDateFormatter formatter;
  application::ProjectDocument document(bus, formatter);
  const PathRecorder recorder(bus);

  const std::string path = TempFilePath("decade_document_save.json");
  ASSERT_FALSE(document.SaveProject(path).has_value());

  EXPECT_EQ(recorder.published, std::vector<std::string>{path});
  EXPECT_EQ(document.FilePath(), path);
}

TEST(ProjectDocumentTest, LoadPublishesFilePath) {
  EventBus bus;
  LocaleDateFormatter formatter;
  application::ProjectDocument document(bus, formatter);

  const std::string path = TempFilePath("decade_document_load.json");
  ASSERT_FALSE(document.SaveProject(path).has_value());

  const PathRecorder recorder(bus);
  ASSERT_FALSE(document.LoadProject(path).has_value());

  EXPECT_EQ(recorder.published, std::vector<std::string>{path});
}

// A failed load must misplace neither the path nor the display.
TEST(ProjectDocumentTest, FailedLoadKeepsFilePath) {
  EventBus bus;
  LocaleDateFormatter formatter;
  application::ProjectDocument document(bus, formatter);

  const std::string path = TempFilePath("decade_document_kept.json");
  ASSERT_FALSE(document.SaveProject(path).has_value());

  const PathRecorder recorder(bus);
  ASSERT_TRUE(
      document.LoadProject(TempFilePath("decade_missing.json")).has_value());

  EXPECT_TRUE(recorder.published.empty());
  EXPECT_EQ(document.FilePath(), path);
}

TEST(ProjectDocumentTest, FreshDocumentHasNoFilePath) {
  EventBus bus;
  LocaleDateFormatter formatter;
  const application::ProjectDocument document(bus, formatter);

  EXPECT_FALSE(document.HasFilePath());
}

// Loading fills six stores one after another and every one of them publishes.
// Whoever rebuilds on that must be able to do it once, so the publishes have to
// arrive inside one bracket (#36).
TEST(ProjectDocumentTest, LoadBracketsEveryStorePublishInOneBurst) {
  EventBus bus;
  LocaleDateFormatter formatter;
  application::ProjectDocument document(bus, formatter);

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
  LocaleDateFormatter formatter;
  application::ProjectDocument document(bus, formatter);

  const BurstRecorder recorder(bus);
  document.ImportCsv(csv_path);

  EXPECT_TRUE(recorder.EveryStoreInsideOneBracket()) << recorder.events.size();
}

// A failed load closes its bracket too — otherwise a consumer would hold its
// rebuild for the rest of the session.
TEST(ProjectDocumentTest, AFailedLoadStillClosesTheBurst) {
  EventBus bus;
  LocaleDateFormatter formatter;
  application::ProjectDocument document(bus, formatter);

  std::vector<bool> brackets;
  QObject::connect(&bus.state_burst, &domain::StateBurstTopic::Published,
                   [&](bool open) { brackets.push_back(open); });
  ASSERT_TRUE(document.LoadProject(TempFilePath("decade_no_such_file.json"))
                  .has_value());

  EXPECT_EQ(brackets, (std::vector<bool>{true, false}));
}

namespace {

std::string WriteOneEntryCsv(const std::string& name) {
  const std::string csv_path = TempFilePath(name);
  std::ofstream csv(csv_path);
  csv << "23.09.1998,24.11.1998\n";
  return csv_path;
}

}  // namespace

TEST(ProjectDocumentTest, CsvImportTitlesTheCalendarAfterTheFile) {
  const std::string csv_path = WriteOneEntryCsv("decade_trips_2024.csv");
  EventBus bus;
  LocaleDateFormatter formatter;
  application::ProjectDocument document(bus, formatter);

  document.ImportCsv(csv_path);

  EXPECT_EQ(document.TitleConfiguration().Get().TitleText(),
            "decade_trips_2024");
}

TEST(ProjectDocumentTest, CsvImportKeepsTheTitleWhenTheOptionIsOff) {
  const std::string csv_path = WriteOneEntryCsv("decade_trips_2025.csv");
  EventBus bus;
  LocaleDateFormatter formatter;
  application::ProjectDocument document(bus, formatter);
  const std::string title_before =
      document.TitleConfiguration().Get().TitleText();
  CsvImportOptions options;
  options.SetTitleFromFileName(false);
  document.ReceiveCsvImportOptions(options);

  document.ImportCsv(csv_path);

  EXPECT_EQ(document.TitleConfiguration().Get().TitleText(), title_before);
}
