#ifndef CSV_IO_HPP
#define CSV_IO_HPP

// CSV import/export for date entries (Infrastructure).
//
// CSV files are user-facing data: each row is "from,to" with the to-date
// inclusive, formatted in the formatter's locale. Reading also takes a
// semicolon or a tab as the separator and ISO-8601 dates, which other programs
// write. Like the date table, this is a boundary where the inclusive user form
// is converted to the internal half-open period (PeriodFromInclusiveDates on
// read, Last() on write).

#include <expected>
#include <optional>
#include <string>
#include <vector>

#include "../../domain/date_entry.hpp"
#include "../../domain/locale_format.hpp"

namespace persistence {

struct CsvDateEntries {
  std::vector<DateEntry> entries;
  // The rows without a valid period, counted from 1. Blank rows count but do
  // not get rejected.
  std::vector<int> rejected_rows;
};

// The error: display-ready, why the file could not be read.
[[nodiscard]] std::expected<CsvDateEntries, std::string> ReadDateEntriesFromCsv(
    const std::string& file_path, LocaleFormatter& locale_formatter);

// The return: empty on success, otherwise the display-ready error message — as
// with the project I/O. An export that failed unnoticed would look to the user
// like a successful one.
[[nodiscard]] std::optional<std::string> WriteDateEntriesToCsv(
    const std::string& file_path, const std::vector<DateEntry>& date_entries,
    LocaleFormatter& locale_formatter);

}  // namespace persistence

#endif  // CSV_IO_HPP
