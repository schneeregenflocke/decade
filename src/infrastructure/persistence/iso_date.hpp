#ifndef ISO_DATE_HPP
#define ISO_DATE_HPP

#include <string>

#include "../../domain/date.hpp"

namespace persistence {

// Dates travel as ISO-8601 strings ("YYYY-MM-DD"); the invalid date is the
// empty string. A year beyond 9999 takes the expanded form with a sign,
// "+10000-01-01", which the exclusive end of an open period needs.
[[nodiscard]] std::string DateToIsoString(const Date& date);

[[nodiscard]] Date DateFromIsoString(const std::string& text);

}  // namespace persistence

#endif  // ISO_DATE_HPP
