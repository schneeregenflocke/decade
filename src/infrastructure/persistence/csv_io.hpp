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
#include <string_view>
#include <vector>

#include "../../domain/csv_import.hpp"
#include "../../domain/date_entry.hpp"
#include "../../domain/locale_format.hpp"

namespace persistence {

// The error: display-ready, why the file could not be read.
[[nodiscard]] std::expected<std::string, std::string> ReadCsvText(
    const std::string& file_path);

// A row without a valid period stays out and leaves a warning. A date that
// reads but is spelled unlike the locale's own leaves one as well, because the
// day and the month may have got swapped. Blank rows are neither.
[[nodiscard]] CsvDateEntries ParseDateEntries(
    std::string_view text, LocaleFormatter& locale_formatter);

// The return: empty on success, otherwise the display-ready error message — as
// with the project I/O. An export that failed unnoticed would look to the user
// like a successful one.
[[nodiscard]] std::optional<std::string> WriteDateEntriesToCsv(
    const std::string& file_path, const std::vector<DateEntry>& date_entries,
    const LocaleFormatter& locale_formatter);

}  // namespace persistence

#endif  // CSV_IO_HPP
