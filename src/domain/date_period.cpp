#include "date_period.hpp"

#include <cstdint>
#include <optional>

#include "date.hpp"

DatePeriod::DatePeriod(const Date& begin, const Date& end)
    : begin_(begin), end_(end) {}

const Date& DatePeriod::Begin() const { return begin_; }

const Date& DatePeriod::End() const { return end_; }

Date DatePeriod::Last() const { return end_.AddDays(-1); }

bool DatePeriod::HasValidDates() const {
  return begin_.IsValid() && end_.IsValid();
}

bool DatePeriod::IsNull() const { return !HasValidDates() || end_ <= begin_; }

std::int64_t DatePeriod::LengthDays() const {
  return Date::DaysBetween(begin_, end_);
}

DatePeriod PeriodFromInclusiveDates(const Date& begin_date,
                                    const std::optional<Date>& last_date) {
  const Date last = last_date.value_or(begin_date);
  if (!begin_date.IsValid() || !last.IsValid() || last < begin_date) {
    return {};
  }
  return {begin_date, last.AddDays(1)};
}
