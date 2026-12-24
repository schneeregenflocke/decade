#include "iso_date.hpp"

#include <charconv>
#include <cstddef>
#include <format>
#include <string>
#include <system_error>

#include "../../domain/date.hpp"

namespace persistence {
namespace {

constexpr int kLastFourDigitYear = 9999;

}  // namespace

std::string DateToIsoString(const Date& date) {
  if (!date.IsValid()) {
    return {};
  }
  return std::format("{}{:04}-{:02}-{:02}",
                     date.Year() > kLastFourDigitYear ? "+" : "", date.Year(),
                     date.Month(), date.Day());
}

Date DateFromIsoString(const std::string& text) {
  // Seen from the end, because the expanded form has a longer year.
  constexpr std::size_t kMonthAndDayLength = 6;  // "-MM-DD"
  constexpr std::size_t kYearLength = 4;
  const bool expanded = text.starts_with('+');
  const std::size_t year_begin = expanded ? 1 : 0;
  if (text.size() < year_begin + kYearLength + kMonthAndDayLength) {
    return {};
  }
  const std::size_t year_end = text.size() - kMonthAndDayLength;
  const std::size_t month_begin = year_end + 1;
  const std::size_t month_end = month_begin + 2;
  const std::size_t day_begin = month_end + 1;
  const bool long_year = year_end - year_begin > kYearLength;
  if (long_year != expanded || text[year_end] != '-' ||
      text[month_end] != '-') {
    return {};
  }
  const auto parse_int = [](const char* first, const char* last, int& out) {
    const auto [end, error] = std::from_chars(first, last, out);
    return error == std::errc{} && end == last;
  };
  int year = 0;
  int month = 0;
  int day = 0;
  const char* data = text.data();
  if (!parse_int(data + year_begin, data + year_end, year) ||
      !parse_int(data + month_begin, data + month_end, month) ||
      !parse_int(data + day_begin, data + text.size(), day)) {
    return {};
  }
  return Date::FromYmd(year, month, day);
}

}  // namespace persistence
