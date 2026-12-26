#include <gtest/gtest.h>

#include <QtCore/QObject>
#include <cstddef>
#include <fstream>
#include <optional>
#include <string>

#include "application/csv_exchange.hpp"
#include "application/event_bus.hpp"
#include "application/project_document.hpp"
#include "burst_recorder.hpp"
#include "domain/csv_import.hpp"
#include "domain/csv_options.hpp"
#include "domain/date.hpp"
#include "domain/date_entry.hpp"
#include "domain/date_period.hpp"
#include "domain/locale_config.hpp"
#include "domain/locale_format.hpp"
#include "domain/state_topics.hpp"

namespace {

std::string WriteCsv(const std::string& name, const std::string& content) {
  std::string csv_path = testing::TempDir() + name;
  std::ofstream(csv_path) << content;
  return csv_path;
}

std::string WriteOneEntryCsv(const std::string& name) {
  return WriteCsv(name, "23.09.1998,24.11.1998\n");
}

class CsvExchangeTest : public testing::Test {
 protected:
  CsvExchangeTest() {
    QObject::connect(&bus_.pending_csv_import,
                     &domain::PendingCsvImportTopic::Published, &recorder_,
                     [this](const std::optional<PendingCsvImport>& pending) {
                       published_ = pending;
                     });
  }

  void ReadAndTransfer(const std::string& path) {
    ASSERT_EQ(csv_exchange_.Read(path), std::nullopt);
    csv_exchange_.Transfer();
  }

  void ChooseFileLocale(const std::string& name) {
    CsvOptions options = csv_exchange_.Options();
    options.SetLocaleName(name);
    csv_exchange_.ReceiveOptions(options);
  }

  void ChooseProjectLocale(const std::string& name) {
    LocaleConfig config;
    config.SetName(name);
    document_.LocaleConfiguration().ReceiveLocaleConfig(config);
  }

  [[nodiscard]] std::size_t EntryCount() {
    return document_.DateEntries().Get().Items().size();
  }

  [[nodiscard]] std::string Title() {
    return document_.TitleConfiguration().Get().TitleText();
  }

  // The begin of the one entry the waiting file holds.
  [[nodiscard]] Date PublishedBegin() const {
    return published_.has_value() && published_->content.entries.size() == 1
               ? published_->content.entries.front().GetDateInterval().Begin()
               : Date();
  }

  EventBus& bus() { return bus_; }
  application::ProjectDocument& document() { return document_; }
  application::CsvExchange& csv_exchange() { return csv_exchange_; }
  [[nodiscard]] const std::optional<PendingCsvImport>& published() const {
    return published_;
  }

 private:
  EventBus bus_;
  LocaleFormatter formatter_{"de_CH"};
  application::ProjectDocument document_{bus_, formatter_};
  application::CsvExchange csv_exchange_{bus_, document_, formatter_};
  std::optional<PendingCsvImport> published_;
  QObject recorder_;
};

}  // namespace

TEST_F(CsvExchangeTest, ReadingAFileLeavesTheProjectAlone) {
  const std::string title = Title();

  ASSERT_EQ(csv_exchange().Read(WriteCsv("decade_read_only.csv",
                                         "from,to\n23.09.1998,24.11.1998\n")),
            std::nullopt);

  EXPECT_EQ(EntryCount(), 0U);
  EXPECT_EQ(Title(), title);
  EXPECT_FALSE(document().HasUnsavedChanges());
  ASSERT_TRUE(published().has_value());
  EXPECT_EQ(published()->content.entries.size(), 1U);
  ASSERT_EQ(published()->content.warnings.size(), 1U);
  EXPECT_EQ(published()->content.warnings.front().row, 1);
}

TEST_F(CsvExchangeTest, TheTransferReplacesEntriesAndTitleInOneBurst) {
  ReadAndTransfer(WriteOneEntryCsv("decade_trips_2023.csv"));
  const BurstRecorder recorder(bus());

  ReadAndTransfer(WriteCsv("decade_trips_2024.csv",
                           "23.09.1998,24.11.1998\n23.12.1998,16.01.1999\n"));

  EXPECT_EQ(EntryCount(), 2U);
  EXPECT_EQ(Title(), "decade_trips_2024");
  EXPECT_TRUE(document().HasUnsavedChanges());
  EXPECT_TRUE(recorder.EveryStoreInsideOneBracket()) << recorder.events.size();
}

TEST_F(CsvExchangeTest, AFileGetsTransferredOnce) {
  ReadAndTransfer(WriteOneEntryCsv("decade_once.csv"));
  EXPECT_FALSE(published().has_value());
  document().DateEntries().ReceiveDateEntries({});

  csv_exchange().Transfer();

  EXPECT_EQ(EntryCount(), 0U);
}

TEST_F(CsvExchangeTest, TheTitleStaysWhenTheOptionIsOff) {
  const std::string title = Title();
  CsvOptions options;
  options.SetTitleFromFileName(false);
  csv_exchange().ReceiveOptions(options);

  ReadAndTransfer(WriteOneEntryCsv("decade_trips_2025.csv"));

  EXPECT_EQ(EntryCount(), 1U);
  EXPECT_EQ(Title(), title);
}

// The import used to clear the entries for whatever it could not read, and to
// rename the calendar after it.
TEST_F(CsvExchangeTest, AFileWithoutAnEntryChangesNothing) {
  ReadAndTransfer(WriteOneEntryCsv("decade_kept.csv"));
  const BurstRecorder recorder(bus());

  for (const std::string& path :
       {WriteCsv("decade_nothing.csv", ""),
        WriteCsv("decade_no_dates.csv", "one,two\nthree,four\n")}) {
    ReadAndTransfer(path);
    EXPECT_EQ(EntryCount(), 1U) << path;
    EXPECT_EQ(Title(), "decade_kept") << path;
  }
  EXPECT_TRUE(recorder.events.empty());
}

TEST_F(CsvExchangeTest, AMissingFileKeepsTheOneThatWaits) {
  ASSERT_EQ(csv_exchange().Read(WriteOneEntryCsv("decade_waits.csv")),
            std::nullopt);

  EXPECT_TRUE(csv_exchange()
                  .Read(testing::TempDir() + "decade_no_such_file.csv")
                  .has_value());

  csv_exchange().Transfer();
  EXPECT_EQ(Title(), "decade_waits");
}

TEST_F(CsvExchangeTest, AnotherLocaleReadsTheWaitingFileAnew) {
  ASSERT_EQ(
      csv_exchange().Read(WriteCsv("decade_ambiguous.csv", "10/6/2030\n")),
      std::nullopt);
  EXPECT_EQ(PublishedBegin(), Date::FromYmd(2030, 6, 10));

  ChooseFileLocale("en_US");
  EXPECT_EQ(PublishedBegin(), Date::FromYmd(2030, 10, 6));
  EXPECT_TRUE(published()->content.warnings.empty());

  // A locale of its own no longer follows the project's.
  ChooseProjectLocale("en_GB");
  EXPECT_EQ(PublishedBegin(), Date::FromYmd(2030, 10, 6));

  ChooseFileLocale("");
  EXPECT_EQ(PublishedBegin(), Date::FromYmd(2030, 6, 10));

  ChooseProjectLocale("en_US");
  EXPECT_EQ(PublishedBegin(), Date::FromYmd(2030, 10, 6));
}

TEST_F(CsvExchangeTest, TheExportWritesTheChosenLocale) {
  DateEntry entry;
  entry.SetDateInterval(
      DatePeriod(Date::FromYmd(2030, 6, 10), Date::FromYmd(2030, 6, 22)));
  document().DateEntries().ReceiveDateEntries({entry});
  const std::string path = testing::TempDir() + "decade_locale_export.csv";
  const auto exported = [&] {
    EXPECT_EQ(csv_exchange().Export(path), std::nullopt);
    std::string row;
    std::ifstream file(path);
    std::getline(file, row);
    return row;
  };

  EXPECT_EQ(exported(), "10.06.2030,21.06.2030");
  ChooseFileLocale("en_US");
  EXPECT_EQ(exported(), "6/10/2030,6/21/2030");
}
