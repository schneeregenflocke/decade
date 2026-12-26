#include "csv_io.hpp"

#include <QtCore/QByteArray>
#include <array>
#include <cstddef>
#include <csv2/parameters.hpp>
#include <csv2/reader.hpp>
#include <csv2/writer.hpp>
#include <expected>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "../../domain/date.hpp"
#include "../../domain/date_entry.hpp"
#include "../../domain/date_period.hpp"
#include "../../domain/locale_format.hpp"
#include "file_access.hpp"
#include "iso_date.hpp"

namespace persistence {
namespace {

template <char kSeparator>
using CsvReader =
    csv2::Reader<csv2::delimiter<kSeparator>, csv2::quote_character<'"'>,
                 csv2::first_row_is_header<false>,
                 csv2::trim_policy::trim_whitespace>;

constexpr char kComma = ',';
constexpr char kSemicolon = ';';
constexpr char kTab = '\t';

// csv2::Writer closes its stream on destruction, which a string stream cannot.
class CsvText : public std::ostringstream {
 public:
  static void close() {}
};

// Spreadsheets put it in front of a CSV file they write as UTF-8.
constexpr std::string_view kByteOrderMark = "\xEF\xBB\xBF";

// The first separator outside quotes settles the file: no locale writes one
// into its short date, so it stands between two cells.
char FindSeparator(std::string_view rows) {
  bool quoted = false;
  for (const char character : rows) {
    if (character == '"') {
      quoted = !quoted;
    } else if (!quoted && (character == kComma || character == kSemicolon ||
                           character == kTab)) {
      return character;
    }
  }
  return kComma;
}

// csv2 resolves the quotes inside a quoted cell and leaves the outer pair.
std::string CellText(const auto& cell) {
  std::string text;
  cell.read_value(text);
  if (text.size() >= 2 && text.starts_with('"') && text.ends_with('"')) {
    return text.substr(1, text.size() - 2);
  }
  return text;
}

Date ReadDate(const std::string& text, LocaleFormatter& locale_formatter) {
  const Date iso_date = DateFromIsoString(text);
  return iso_date.IsValid() ? iso_date : locale_formatter.Parse(text);
}

DatePeriod ReadPeriod(const std::string& begin_text,
                      const std::string& last_text,
                      LocaleFormatter& locale_formatter) {
  std::optional<Date> last_date;
  if (!last_text.empty()) {
    last_date = ReadDate(last_text, locale_formatter);
  }
  return PeriodFromInclusiveDates(ReadDate(begin_text, locale_formatter),
                                  last_date);
}

template <char kSeparator>
CsvDateEntries ReadRows(std::string_view rows,
                        LocaleFormatter& locale_formatter) {
  CsvReader<kSeparator> csv_reader;
  csv_reader.parse_view(rows);

  CsvDateEntries result;
  int row_number = 0;
  for (const auto& row : csv_reader) {
    ++row_number;
    size_t current_col = 0;
    std::string begin_date_string;
    std::string last_date_string;

    for (const auto& cell : row) {
      if (current_col == 0) {
        begin_date_string = CellText(cell);
      } else if (current_col == 1) {
        last_date_string = CellText(cell);
      }
      ++current_col;
    }

    if (begin_date_string.empty() && last_date_string.empty()) {
      continue;
    }

    const DatePeriod period =
        ReadPeriod(begin_date_string, last_date_string, locale_formatter);
    if (period.IsNull()) {
      result.rejected_rows.push_back(row_number);
      continue;
    }
    DateEntry date_entry;
    date_entry.SetDateInterval(period);
    result.entries.push_back(date_entry);
  }

  return result;
}

}  // namespace

std::expected<CsvDateEntries, std::string> ReadDateEntriesFromCsv(
    const std::string& file_path, LocaleFormatter& locale_formatter) {
  const auto file = ReadFile(file_path);
  if (!file) {
    return std::unexpected(file.error());
  }
  const std::string content = file->toStdString();
  std::string_view rows = content;
  if (rows.starts_with(kByteOrderMark)) {
    rows.remove_prefix(kByteOrderMark.size());
  }

  switch (FindSeparator(rows)) {
    case kSemicolon:
      return ReadRows<kSemicolon>(rows, locale_formatter);
    case kTab:
      return ReadRows<kTab>(rows, locale_formatter);
    default:
      return ReadRows<kComma>(rows, locale_formatter);
  }
}

std::optional<std::string> WriteDateEntriesToCsv(
    const std::string& file_path, const std::vector<DateEntry>& date_entries,
    LocaleFormatter& locale_formatter) {
  CsvText text;
  {
    csv2::Writer<csv2::delimiter<kComma>, CsvText> csv_writer(text);
    for (const auto& date_entry : date_entries) {
      const std::array<std::string, 2> date_interval_strings{
          locale_formatter.Format(date_entry.GetDateInterval().Begin()),
          locale_formatter.Format(date_entry.GetDateInterval().Last()),
      };
      csv_writer.write_row(date_interval_strings);
    }
  }
  return ReplaceFile(file_path, QByteArray::fromStdString(text.str()));
}

}  // namespace persistence
