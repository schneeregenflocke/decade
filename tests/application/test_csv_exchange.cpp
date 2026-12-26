#include <gtest/gtest.h>

#include <fstream>
#include <string>

#include "application/csv_exchange.hpp"
#include "application/event_bus.hpp"
#include "application/project_document.hpp"
#include "burst_recorder.hpp"
#include "domain/csv_options.hpp"
#include "domain/locale_format.hpp"

namespace {

std::string WriteCsv(const std::string& name, const std::string& content) {
  const std::string csv_path = testing::TempDir() + name;
  std::ofstream csv(csv_path);
  csv << content;
  return csv_path;
}

std::string WriteOneEntryCsv(const std::string& name) {
  return WriteCsv(name, "23.09.1998,24.11.1998\n");
}

}  // namespace

// The same for the CSV import, which publishes the entries and the title. The
// file gets written here rather than taken from examples/, so the test does not
// hang on the working directory.
TEST(CsvExchangeTest, ImportBracketsItsPublishes) {
  const std::string csv_path =
      testing::TempDir() + ("decade_document_burst.csv");
  {
    std::ofstream csv(csv_path);
    ASSERT_TRUE(csv.is_open());
    csv << "23.09.1998,24.11.1998\n23.12.1998,16.01.1999\n";
  }

  EventBus bus;
  LocaleFormatter formatter("de_CH");
  application::ProjectDocument document(bus, formatter);
  application::CsvExchange csv_exchange(bus, document, formatter);

  const BurstRecorder recorder(bus);
  ASSERT_TRUE(csv_exchange.Import(csv_path).has_value());

  EXPECT_TRUE(recorder.EveryStoreInsideOneBracket()) << recorder.events.size();
}

TEST(CsvExchangeTest, ImportTitlesTheCalendarAfterTheFile) {
  const std::string csv_path = WriteOneEntryCsv("decade_trips_2024.csv");
  EventBus bus;
  LocaleFormatter formatter("de_CH");
  application::ProjectDocument document(bus, formatter);
  application::CsvExchange csv_exchange(bus, document, formatter);

  ASSERT_TRUE(csv_exchange.Import(csv_path).has_value());

  EXPECT_EQ(document.TitleConfiguration().Get().TitleText(),
            "decade_trips_2024");
}

TEST(CsvExchangeTest, ImportKeepsTheTitleWhenTheOptionIsOff) {
  const std::string csv_path = WriteOneEntryCsv("decade_trips_2025.csv");
  EventBus bus;
  LocaleFormatter formatter("de_CH");
  application::ProjectDocument document(bus, formatter);
  application::CsvExchange csv_exchange(bus, document, formatter);
  const std::string title_before =
      document.TitleConfiguration().Get().TitleText();
  CsvOptions options;
  options.SetTitleFromFileName(false);
  csv_exchange.ReceiveOptions(options);

  ASSERT_TRUE(csv_exchange.Import(csv_path).has_value());

  EXPECT_EQ(document.TitleConfiguration().Get().TitleText(), title_before);
}

// The import used to clear the entries for whatever it could not read, and to
// rename the calendar after it.
TEST(CsvExchangeTest, FailedImportLeavesTheDocumentAlone) {
  EventBus bus;
  LocaleFormatter formatter("de_CH");
  application::ProjectDocument document(bus, formatter);
  application::CsvExchange csv_exchange(bus, document, formatter);
  ASSERT_TRUE(
      csv_exchange.Import(WriteOneEntryCsv("decade_kept.csv")).has_value());
  const BurstRecorder recorder(bus);

  for (const std::string& path :
       {testing::TempDir() + ("decade_no_such_file.csv"),
        WriteCsv("decade_nothing.csv", ""),
        WriteCsv("decade_no_dates.csv", "one,two\nthree,four\n")}) {
    EXPECT_FALSE(csv_exchange.Import(path).has_value()) << path;
    EXPECT_EQ(document.DateEntries().Get().Items().size(), 1U) << path;
    EXPECT_EQ(document.TitleConfiguration().Get().TitleText(), "decade_kept")
        << path;
  }
  EXPECT_TRUE(recorder.events.empty());
}

TEST(CsvExchangeTest, ImportNamesTheRowsItLeftOut) {
  EventBus bus;
  LocaleFormatter formatter("de_CH");
  application::ProjectDocument document(bus, formatter);
  application::CsvExchange csv_exchange(bus, document, formatter);

  const auto clean = csv_exchange.Import(WriteOneEntryCsv("decade_clean.csv"));
  ASSERT_TRUE(clean.has_value());
  EXPECT_FALSE(clean->has_value());

  const auto partial = csv_exchange.Import(
      WriteCsv("decade_partial.csv", "from,to\n23.09.1998,24.11.1998\nx\n"));
  ASSERT_TRUE(partial.has_value());
  EXPECT_EQ(*partial, "Rows without a valid period were left out: 1, 3");
  EXPECT_EQ(document.DateEntries().Get().Items().size(), 1U);

  std::string rows = "23.09.1998,24.11.1998\n";
  for (int row = 0; row < 12; ++row) {
    rows += "x\n";
  }
  const auto many = csv_exchange.Import(WriteCsv("decade_many.csv", rows));
  ASSERT_TRUE(many.has_value());
  EXPECT_EQ(*many,
            "Rows without a valid period were left out: "
            "2, 3, 4, 5, 6, 7, 8, 9, 10, 11 and 2 more");
}

TEST(CsvExchangeTest, AnImportIsAnUnsavedChange) {
  EventBus bus;
  LocaleFormatter formatter("de_CH");
  application::ProjectDocument document(bus, formatter);
  application::CsvExchange csv_exchange(bus, document, formatter);

  ASSERT_TRUE(
      csv_exchange.Import(WriteOneEntryCsv("decade_unsaved.csv")).has_value());

  EXPECT_TRUE(document.HasUnsavedChanges());
}
