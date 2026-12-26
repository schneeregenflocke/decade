#include "timeline_projection.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "calendar_config.hpp"
#include "calendar_view.hpp"
#include "date.hpp"
#include "date_period.hpp"

std::vector<DatePeriod> SplitAtYearBoundaries(const DatePeriod& period) {
  const auto span =
      static_cast<std::size_t>(period.Last().Year() - period.Begin().Year());

  std::vector<DatePeriod> split_periods;
  split_periods.push_back(period);

  for (std::size_t sub_index = 0; sub_index < span; ++sub_index) {
    const Date split_date =
        Date::FromYmd(split_periods[sub_index].Begin().Year() + 1, 1, 1);
    split_periods.emplace_back(split_date, split_periods[sub_index].End());
    split_periods[sub_index] =
        DatePeriod(split_periods[sub_index].Begin(), split_date);
  }

  return split_periods;
}

TimelineProjection::TimelineProjection(const CalendarConfig& config)
    : span_(config.Period()), view_(config.View()) {}

std::optional<int> TimelineProjection::MonthsPerRow() const {
  switch (view_) {
    case CalendarView::kYearPerRow:
      return kMonthsPerYear;
    case CalendarView::kAllYearsInOneRow:
      return std::nullopt;
    case CalendarView::kQuarterPerRow:
      return kMonthsPerQuarter;
    case CalendarView::kHalfYearPerRow:
      return kMonthsPerHalfYear;
    case CalendarView::kTwoYearsPerRow:
      return 2 * kMonthsPerYear;
  }
  return std::nullopt;
}

std::size_t TimelineProjection::RowCount() const {
  return RowOf(span_.Last()) + 1;
}

DatePeriod TimelineProjection::RowPeriod(std::size_t row) const {
  const std::optional<int> months = MonthsPerRow();
  if (!months) {
    return span_;
  }
  const Date begin = span_.Begin().AddMonths(static_cast<int>(row) * *months);
  // The date after the last supported year is no valid one, so the last row
  // gets its end from the span rather than from a step beyond it.
  return {begin, row + 1 < RowCount() ? begin.AddMonths(*months) : span_.End()};
}

std::size_t TimelineProjection::RowOf(const Date& date) const {
  const std::optional<int> months = MonthsPerRow();
  if (!months) {
    return 0;
  }
  const int months_into_span =
      ((date.Year() - span_.Begin().Year()) * kMonthsPerYear) + date.Month() -
      1;
  return static_cast<std::size_t>(months_into_span / *months);
}

std::int64_t TimelineProjection::RowDays() const {
  switch (view_) {
    case CalendarView::kYearPerRow:
      return kDaysInLeapYear;
    case CalendarView::kAllYearsInOneRow:
      return span_.LengthDays();
    case CalendarView::kQuarterPerRow:
      return kDaysInLongestQuarter;
    case CalendarView::kHalfYearPerRow:
      return kDaysInLongestHalfYear;
    case CalendarView::kTwoYearsPerRow:
      return kDaysInLeapYear + kDaysInCommonYear;
  }
  return 0;
}

ColumnUnit TimelineProjection::Columns() const {
  return MonthsPerRow() ? ColumnUnit::kMonth : ColumnUnit::kYear;
}

std::vector<DatePeriod> TimelineProjection::SplitAtRowBoundaries(
    const DatePeriod& period) const {
  const Date begin = std::max(period.Begin(), span_.Begin());
  const Date end = std::min(period.End(), span_.End());
  std::vector<DatePeriod> pieces;
  if (end <= begin) {
    return pieces;
  }
  for (std::size_t row = RowOf(begin); row <= RowOf(end.AddDays(-1)); ++row) {
    const DatePeriod row_period = RowPeriod(row);
    pieces.emplace_back(std::max(begin, row_period.Begin()),
                        std::min(end, row_period.End()));
  }
  return pieces;
}
