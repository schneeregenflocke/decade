#include "calendar_view.hpp"

#include <string_view>

std::string_view CalendarViewName(CalendarView view) {
  switch (view) {
    case CalendarView::kYearPerRow:
      return "One year per row";
    case CalendarView::kAllYearsInOneRow:
      return "All years in one row";
    case CalendarView::kQuarterPerRow:
      return "One quarter per row";
    case CalendarView::kHalfYearPerRow:
      return "One half-year per row";
    case CalendarView::kTwoYearsPerRow:
      return "Two years per row";
  }
  return {};
}
