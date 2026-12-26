#ifndef CALENDAR_VIEW_HPP
#define CALENDAR_VIEW_HPP

#include <array>
#include <cstdint>
#include <string_view>

// The ways the calendar lays out the same entries. They differ in how much
// time a row shows; TimelineProjection holds what follows from that. A project
// file stores the number, so a new view joins at the end.
enum class CalendarView : std::uint8_t {
  kYearPerRow,
  kAllYearsInOneRow,
  kQuarterPerRow,
  kHalfYearPerRow,
  kTwoYearsPerRow,
};

// Every view, in the order a chooser offers them: from the shortest row to the
// longest.
inline constexpr std::array kCalendarViews{
    CalendarView::kQuarterPerRow,    CalendarView::kHalfYearPerRow,
    CalendarView::kYearPerRow,       CalendarView::kTwoYearsPerRow,
    CalendarView::kAllYearsInOneRow,
};

[[nodiscard]] std::string_view CalendarViewName(CalendarView view);

#endif  // CALENDAR_VIEW_HPP
