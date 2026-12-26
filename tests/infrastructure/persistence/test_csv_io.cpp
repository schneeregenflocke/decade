#include <gtest/gtest.h>

#include <expected>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

#include "domain/csv_import.hpp"
#include "domain/date.hpp"
#include "domain/date_entry.hpp"
#include "domain/date_period.hpp"
#include "domain/locale_format.hpp"
#include "infrastructure/persistence/csv_io.hpp"
#include "scoped_file_size_limit.hpp"

namespace {

// Fixed locale so the tests are machine-independent (dd.MM.yyyy).
LocaleFormatter MakeFormatter() { return LocaleFormatter("de_CH"); }

std::string TempCsvPath(const std::string& name) {
  return testing::TempDir() + name;
}

void WriteFile(const std::string& path, const std::string& content) {
  std::ofstream stream(path, std::ios_base::trunc);
  stream << content;
}

std::string ReadFile(const std::string& path) {
  std::ifstream stream(path);
  return {std::istreambuf_iterator<char>(stream),
          std::istreambuf_iterator<char>()};
}

DateEntry EntryOf(const Date& begin, const Date& end) {
  DateEntry entry;
  entry.SetDateInterval(DatePeriod(begin, end));
  return entry;
}

std::expected<CsvDateEntries, std::string> Read(const std::string& path,
                                                LocaleFormatter& formatter) {
  return persistence::ReadCsvText(path).transform(
      [&formatter](const std::string& text) {
        return persistence::ParseDateEntries(text, formatter);
      });
}

std::vector<int> WarnedRows(const CsvDateEntries& read) {
  std::vector<int> rows;
  for (const CsvWarning& warning : read.warnings) {
    rows.push_back(warning.row);
  }
  return rows;
}

std::vector<std::string> WarningTexts(const std::string& text,
                                      const std::string& locale) {
  LocaleFormatter formatter(locale);
  std::vector<std::string> texts;
  for (const CsvWarning& warning :
       persistence::ParseDateEntries(text, formatter).warnings) {
    texts.push_back(warning.text);
  }
  return texts;
}

}  // namespace

TEST(CsvIoTest, ReadsInclusiveDatesAsHalfOpenPeriods) {
  const std::string path = TempCsvPath("decade_read.csv");
  WriteFile(path,
            "23.09.1998,24.11.1998\n"
            "01.01.2022,01.01.2022\n");

  auto formatter = MakeFormatter();
  const auto read = Read(path, formatter);
  ASSERT_TRUE(read.has_value());
  const std::vector<DateEntry>& entries = read->entries;

  ASSERT_EQ(entries.size(), 2U);
  EXPECT_EQ(entries[0].GetDateInterval().Begin(), Date::FromYmd(1998, 9, 23));
  // The CSV to-date is inclusive; internally the end is exclusive.
  EXPECT_EQ(entries[0].GetDateInterval().End(), Date::FromYmd(1998, 11, 25));
  // 23.09. through 24.11. inclusive = 63 days.
  EXPECT_EQ(entries[0].GetDateInterval().LengthDays(), 63);
  // A same-day row is a single-day period, not a null period.
  EXPECT_EQ(entries[1].GetDateInterval().LengthDays(), 1);
}

TEST(CsvIoTest, RowsWithoutAValidPeriodAreRejectedByNumber) {
  const std::string path = TempCsvPath("decade_invalid.csv");
  WriteFile(path,
            "from,to\n"
            "23.09.1998,24.11.1998\n"
            "\n"
            "23.09.1998,soon\n"
            "24.11.1998,23.09.1998\n");

  auto formatter = MakeFormatter();
  const auto read = Read(path, formatter);

  ASSERT_TRUE(read.has_value());
  EXPECT_EQ(read->entries.size(), 1U);
  EXPECT_EQ(WarnedRows(*read), (std::vector<int>{1, 4, 5}));
}

TEST(CsvIoTest, WindowsLineEndsLeaveNoTrace) {
  const std::string path = TempCsvPath("decade_crlf.csv");
  WriteFile(path, "23.09.1998,24.11.1998\r\n\r\n01.01.2022\r\n");

  auto formatter = MakeFormatter();
  const auto read = Read(path, formatter);

  ASSERT_TRUE(read.has_value());
  EXPECT_EQ(read->entries.size(), 2U);
  EXPECT_TRUE(read->warnings.empty());
}

TEST(CsvIoTest, SpreadsheetSpellingsRead) {
  const std::string path = TempCsvPath("decade_spreadsheet.csv");
  WriteFile(path,
            "\xEF\xBB\xBF"
            "23.09.1998,24.11.1998\n"
            "\"01.01.2022\",\"03.01.2022\"\n"
            "\"05.01.2022\",\"\"\n");

  auto formatter = MakeFormatter();
  const auto read = Read(path, formatter);

  ASSERT_TRUE(read.has_value());
  EXPECT_TRUE(read->warnings.empty());
  ASSERT_EQ(read->entries.size(), 3U);
  EXPECT_EQ(read->entries[0].GetDateInterval().Begin(),
            Date::FromYmd(1998, 9, 23));
  EXPECT_EQ(read->entries[1].GetDateInterval().LengthDays(), 3);
  EXPECT_EQ(read->entries[2].GetDateInterval().LengthDays(), 1);
}

TEST(CsvIoTest, TheFileSettlesItsSeparator) {
  for (const std::string separator : {",", ";", "\t"}) {
    const std::string path = TempCsvPath("decade_separator.csv");
    WriteFile(path, "01.01.2022\n23.09.1998" + separator + "24.11.1998\n\"" +
                        "05.01.2022\"" + separator + " 07.01.2022" + separator +
                        "\"a, b; c\"\n");

    auto formatter = MakeFormatter();
    const auto read = Read(path, formatter);

    ASSERT_TRUE(read.has_value());
    EXPECT_TRUE(read->warnings.empty()) << separator;
    ASSERT_EQ(read->entries.size(), 3U) << separator;
    EXPECT_EQ(read->entries[1].GetDateInterval().LengthDays(), 63);
    EXPECT_EQ(read->entries[2].GetDateInterval().LengthDays(), 3);
  }
}

TEST(CsvIoTest, ASeparatorInsideQuotesDoesNotCount) {
  const std::string path = TempCsvPath("decade_quoted_separator.csv");
  WriteFile(path,
            "\"from, or since\";to\n"
            "23.09.1998;24.11.1998\n");

  auto formatter = MakeFormatter();
  const auto read = Read(path, formatter);

  ASSERT_TRUE(read.has_value());
  EXPECT_EQ(read->entries.size(), 1U);
  EXPECT_EQ(WarnedRows(*read), (std::vector<int>{1}));
}

TEST(CsvIoTest, IsoDatesReadInEveryLocale) {
  const std::string path = TempCsvPath("decade_iso.csv");
  WriteFile(path, "1998-09-23,1998-11-24\n1998-02-30,1998-11-24\n");

  for (const char* locale : {"de_CH", "en_US", "en_GB", "sv_SE"}) {
    LocaleFormatter formatter(locale);
    const auto read = Read(path, formatter);

    ASSERT_TRUE(read.has_value());
    ASSERT_EQ(read->entries.size(), 1U) << locale;
    EXPECT_EQ(
        read->entries[0].GetDateInterval(),
        DatePeriod(Date::FromYmd(1998, 9, 23), Date::FromYmd(1998, 11, 25)))
        << locale;
    EXPECT_EQ(WarnedRows(*read), (std::vector<int>{2})) << locale;
  }
}

TEST(CsvIoTest, BlankLinesAreSkipped) {
  const std::string path = TempCsvPath("decade_blank_lines.csv");
  // A leading blank line and blank lines between rows are not entries.
  WriteFile(path,
            "\n"
            "01.01.1992,03.05.1993\n"
            "\n"
            "03.05.1994,05.05.1994\n"
            "\n"
            "\n"
            "01.03.1996,05.08.1997\n");

  auto formatter = MakeFormatter();
  const auto read = Read(path, formatter);
  ASSERT_TRUE(read.has_value());
  const std::vector<DateEntry>& entries = read->entries;

  ASSERT_EQ(entries.size(), 3U);
  for (const auto& entry : entries) {
    EXPECT_FALSE(entry.GetDateInterval().IsNull());
  }
}

TEST(CsvIoTest, SingleColumnRowsYieldSingleDayPeriods) {
  const std::string path = TempCsvPath("decade_single_column.csv");
  WriteFile(path,
            "02.05.2001\n"
            "01.03.1996,05.08.1997\n");

  auto formatter = MakeFormatter();
  const auto read = Read(path, formatter);
  ASSERT_TRUE(read.has_value());
  const std::vector<DateEntry>& entries = read->entries;

  ASSERT_EQ(entries.size(), 2U);
  // A missing to-date means "same as from-date": a single-day period.
  EXPECT_EQ(entries[0].GetDateInterval().Begin(), Date::FromYmd(2001, 5, 2));
  EXPECT_EQ(entries[0].GetDateInterval().LengthDays(), 1);
  EXPECT_FALSE(entries[1].GetDateInterval().IsNull());
}

TEST(CsvIoTest, MissingFileReportsError) {
  auto formatter = MakeFormatter();
  EXPECT_FALSE(Read("/nonexistent/decade.csv", formatter).has_value());
}

TEST(CsvIoTest, EmptyFileHoldsNoEntries) {
  const std::string path = TempCsvPath("decade_empty.csv");
  WriteFile(path, "");

  auto formatter = MakeFormatter();
  const auto read = Read(path, formatter);

  ASSERT_TRUE(read.has_value());
  EXPECT_TRUE(read->entries.empty());
  EXPECT_TRUE(read->warnings.empty());
}

TEST(CsvIoTest, WriteReadRoundTripPreservesPeriods) {
  const std::string path = TempCsvPath("decade_roundtrip.csv");

  std::vector<DateEntry> entries(2);
  entries[0].SetDateInterval(
      DatePeriod(Date::FromYmd(2030, 6, 10), Date::FromYmd(2030, 6, 21)));
  entries[1].SetDateInterval(
      DatePeriod(Date::FromYmd(2022, 1, 1), Date::FromYmd(2022, 1, 2)));

  auto formatter = MakeFormatter();
  EXPECT_FALSE(persistence::WriteDateEntriesToCsv(path, entries, formatter));
  const auto read = Read(path, formatter);
  ASSERT_TRUE(read.has_value());
  const std::vector<DateEntry>& loaded = read->entries;

  ASSERT_EQ(loaded.size(), entries.size());
  for (size_t index = 0; index < entries.size(); ++index) {
    EXPECT_EQ(loaded[index].GetDateInterval(), entries[index].GetDateInterval())
        << "row " << index;
  }
}

// Regression: an export to an unwritable path failed in silence — the user saw
// a successful export without a file.
TEST(CsvIoTest, UnwritablePathReportsError) {
  std::vector<DateEntry> entries(1);
  entries[0].SetDateInterval(
      DatePeriod(Date::FromYmd(2030, 6, 10), Date::FromYmd(2030, 6, 11)));

  auto formatter = MakeFormatter();
  EXPECT_TRUE(persistence::WriteDateEntriesToCsv("/nonexistent/decade.csv",
                                                 entries, formatter));
}

TEST(CsvIoTest, WritesOneRowOfInclusiveDatesPerEntry) {
  const std::string path = TempCsvPath("decade_format.csv");
  auto formatter = MakeFormatter();

  ASSERT_FALSE(persistence::WriteDateEntriesToCsv(
      path,
      {EntryOf(Date::FromYmd(1998, 9, 23), Date::FromYmd(1998, 11, 25)),
       EntryOf(Date::FromYmd(2022, 1, 1), Date::FromYmd(2022, 1, 2))},
      formatter));

  EXPECT_EQ(ReadFile(path),
            "23.09.1998,24.11.1998\n"
            "01.01.2022,01.01.2022\n");
}

TEST(CsvIoTest, FailedExportKeepsThePreviousFile) {
  const std::string path = TempCsvPath("decade_failed_export.csv");
  const std::string previous = "23.09.1998,24.11.1998\n";
  WriteFile(path, previous);
  const std::vector<DateEntry> entries(
      50, EntryOf(Date::FromYmd(2030, 6, 10), Date::FromYmd(2030, 6, 21)));
  auto formatter = MakeFormatter();

  std::optional<std::string> error;
  {
    const ScopedFileSizeLimit limit(100);
    error = persistence::WriteDateEntriesToCsv(path, entries, formatter);
  }

  EXPECT_TRUE(error.has_value());
  EXPECT_EQ(ReadFile(path), previous);
}

TEST(CsvIoTest, AWarningNamesTheReason) {
  EXPECT_EQ(WarningTexts("23.09.1998,soon\n"
                         ",24.11.1998\n"
                         "24.11.1998,23.09.1998\n",
                         "de_CH"),
            (std::vector<std::string>{
                "Left out: \"soon\" is no date in German (Switzerland).",
                "Left out: the from date is missing.",
                "Left out: it ends on 23. Sept. 1998, before it begins on "
                "24. Nov. 1998.",
            }));
}

// A Swiss file in an American project: what does not fail to read swaps the day
// and the month.
TEST(CsvIoTest, ADateSpelledUnlikeTheLocaleReadsWithAWarning) {
  EXPECT_EQ(WarningTexts("10.06.2030,12.06.2030\n", "en_US"),
            (std::vector<std::string>{
                "Check: \"10.06.2030\" is not how English (United States) "
                "writes a date. Read as Oct 6, 2030.",
            }));
  EXPECT_EQ(WarningTexts("10/6/2030,12.06.2030\n", "en_US").size(), 1U);
  EXPECT_TRUE(WarningTexts("10/6/2030,2030-12-06\n", "en_US").empty());
  EXPECT_TRUE(WarningTexts("1.6.30,12.6.2030\n", "de_CH").empty());
}

// What the export writes must come back without a warning.
TEST(CsvIoTest, EveryLocaleReadsWhatItWrites) {
  const std::string path = TempCsvPath("decade_every_locale.csv");
  const DateEntry entry =
      EntryOf(Date::FromYmd(2030, 6, 10), Date::FromYmd(2030, 6, 22));
  for (const LocaleChoice& locale : AvailableLocales()) {
    LocaleFormatter formatter(locale.name);
    ASSERT_FALSE(persistence::WriteDateEntriesToCsv(path, {entry}, formatter));

    const auto read = Read(path, formatter);

    ASSERT_TRUE(read.has_value());
    EXPECT_TRUE(read->warnings.empty())
        << locale.name << ": " << read->warnings.front().text;
    ASSERT_EQ(read->entries.size(), 1U) << locale.name;
    EXPECT_EQ(read->entries[0].GetDateInterval(), entry.GetDateInterval())
        << locale.name;
  }
}
