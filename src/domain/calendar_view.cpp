#include "calendar_view.hpp"

#include <string_view>

std::string_view CalendarViewName(CalendarView view) {
  switch (view) {
    case CalendarView::kYearPerRow:
      return "One Year per Row";
    case CalendarView::kAllYearsInOneRow:
      return "All Years in One Row";
    case CalendarView::kQuarterPerRow:
      return "One Quarter per Row";
    case CalendarView::kHalfYearPerRow:
      return "One Half-Year per Row";
    case CalendarView::kTwoYearsPerRow:
      return "Two Years per Row";
  }
  return {};
}
