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
#include <utility>
#include <vector>

#include "../../domain/csv_import.hpp"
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

struct CellDate {
  Date date;
  bool unlike_locale = false;
};

// Which of the common separators a date uses.
std::array<bool, 3> DateSeparators(std::string_view date_text) {
  return {
      date_text.contains('.'),
      date_text.contains('/'),
      date_text.contains('-'),
  };
}

CellDate ReadDate(const std::string& text, LocaleFormatter& locale_formatter) {
  if (const Date iso_date = DateFromIsoString(text); iso_date.IsValid()) {
    return {.date = iso_date};
  }
  const Date date = locale_formatter.Parse(text);
  return {
      .date = date,
      .unlike_locale =
          date.IsValid() &&
          DateSeparators(text) != DateSeparators(locale_formatter.Format(date)),
  };
}

std::string UnreadableDate(const std::string& text,
                           const LocaleFormatter& locale_formatter) {
  if (text.empty()) {
    return "Left out: the from date is missing.";
  }
  return "Left out: \"" + text + "\" is no date in " +
         LocaleLabel(locale_formatter.LocaleName()) + ".";
}

std::string UnlikeLocale(const std::string& text, const Date& date,
                         const LocaleFormatter& locale_formatter) {
  return "Check: \"" + text + "\" is not how " +
         LocaleLabel(locale_formatter.LocaleName()) +
         " writes a date. Read as " +
         locale_formatter.FormatWithMonthName(date) + ".";
}

// An empty to-date stands for a single day.
void AddRow(int row_number, const std::string& begin_text,
            const std::string& last_text, LocaleFormatter& locale_formatter,
            CsvDateEntries& result) {
  const auto warn = [&result, row_number](std::string text) {
    result.warnings.push_back({.row = row_number, .text = std::move(text)});
  };
  const CellDate begin = ReadDate(begin_text, locale_formatter);
  if (!begin.date.IsValid()) {
    warn(UnreadableDate(begin_text, locale_formatter));
    return;
  }
  const CellDate last =
      last_text.empty() ? begin : ReadDate(last_text, locale_formatter);
  if (!last.date.IsValid()) {
    warn(UnreadableDate(last_text, locale_formatter));
    return;
  }
  const DatePeriod period = PeriodFromInclusiveDates(begin.date, last.date);
  if (period.IsNull()) {
    warn("Left out: it ends on " +
         locale_formatter.FormatWithMonthName(last.date) +
         ", before it begins on " +
         locale_formatter.FormatWithMonthName(begin.date) + ".");
    return;
  }
  if (begin.unlike_locale) {
    warn(UnlikeLocale(begin_text, begin.date, locale_formatter));
  } else if (last.unlike_locale) {
    warn(UnlikeLocale(last_text, last.date, locale_formatter));
  }
  DateEntry date_entry;
  date_entry.SetDateInterval(period);
  result.entries.push_back(date_entry);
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

    AddRow(row_number, begin_date_string, last_date_string, locale_formatter,
           result);
  }

  return result;
}

}  // namespace

std::expected<std::string, std::string> ReadCsvText(
    const std::string& file_path) {
  return ReadFile(file_path).transform(
      [](const QByteArray& content) { return content.toStdString(); });
}

CsvDateEntries ParseDateEntries(std::string_view text,
                                LocaleFormatter& locale_formatter) {
  std::string_view rows = text;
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
    const LocaleFormatter& locale_formatter) {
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
