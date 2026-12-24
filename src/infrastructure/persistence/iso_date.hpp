#ifndef ISO_DATE_HPP
#define ISO_DATE_HPP

#include <string>

#include "../../domain/date.hpp"

namespace persistence {

// Dates travel as ISO-8601 strings ("YYYY-MM-DD"); the invalid date is the
// empty string.
[[nodiscard]] std::string DateToIsoString(const Date& date);

[[nodiscard]] Date DateFromIsoString(const std::string& text);

}  // namespace persistence

#endif  // ISO_DATE_HPP
