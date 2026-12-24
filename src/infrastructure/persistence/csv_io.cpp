#include "csv_io.hpp"

#include <QtCore/QByteArray>
#include <QtCore/QFile>
#include <QtCore/QIODevice>
#include <array>
#include <cstddef>
#include <csv2/parameters.hpp>
#include <csv2/reader.hpp>
#include <csv2/writer.hpp>
#include <expected>
#include <filesystem>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "../../domain/date.hpp"
#include "../../domain/date_entry.hpp"
#include "../../domain/date_format.hpp"
#include "../../domain/date_period.hpp"
#include "file_replacement.hpp"

namespace persistence {
namespace {

using CsvReader = csv2::Reader<csv2::delimiter<','>, csv2::quote_character<'"'>,
                               csv2::first_row_is_header<false>,
                               csv2::trim_policy::trim_whitespace>;

// csv2::Writer closes its stream on destruction, which a string stream cannot.
class CsvText : public std::ostringstream {
 public:
  static void close() {}
};

// Spreadsheets put it in front of a CSV file they write as UTF-8.
constexpr std::string_view kByteOrderMark = "\xEF\xBB\xBF";

// csv2 resolves the quotes inside a quoted cell and leaves the outer pair.
std::string CellText(const CsvReader::Cell& cell) {
  std::string text;
  cell.read_value(text);
  if (text.size() >= 2 && text.starts_with('"') && text.ends_with('"')) {
    return text.substr(1, text.size() - 2);
  }
  return text;
}

// A row without a to-date is a single day. One whose to-date does not parse is
// none, because reading it as a single day would lose the end in silence.
DatePeriod ReadPeriod(const std::string& begin_text,
                      const std::string& last_text,
                      LocaleDateFormatter& date_format) {
  const Date last_date = date_format.Parse(last_text);
  if (!last_text.empty() && !last_date.IsValid()) {
    return {};
  }
  return PeriodFromInclusiveDates(date_format.Parse(begin_text), last_date);
}

}  // namespace

std::expected<CsvDateEntries, std::string> ReadDateEntriesFromCsv(
    const std::string& file_path, LocaleDateFormatter& date_format) {
  QFile file(std::filesystem::path{file_path});
  if (!file.open(QIODevice::ReadOnly)) {
    return std::unexpected("Cannot open CSV file: " + file_path);
  }
  const std::string content = file.readAll().toStdString();
  std::string_view rows = content;
  if (rows.starts_with(kByteOrderMark)) {
    rows.remove_prefix(kByteOrderMark.size());
  }

  CsvReader csv_reader;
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
        ReadPeriod(begin_date_string, last_date_string, date_format);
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

std::optional<std::string> WriteDateEntriesToCsv(
    const std::string& file_path, const std::vector<DateEntry>& date_entries,
    LocaleDateFormatter& date_format) {
  CsvText text;
  {
    csv2::Writer<csv2::delimiter<','>, CsvText> csv_writer(text);
    for (const auto& date_entry : date_entries) {
      const std::array<std::string, 2> date_interval_strings{
          date_format.Format(date_entry.GetDateInterval().Begin()),
          date_format.Format(date_entry.GetDateInterval().Last()),
      };
      csv_writer.write_row(date_interval_strings);
    }
  }
  return ReplaceFile(file_path, QByteArray::fromStdString(text.str()));
}

}  // namespace persistence
