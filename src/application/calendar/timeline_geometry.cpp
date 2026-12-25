#include "timeline_geometry.hpp"

#include <cstddef>

#include "../../domain/band_part.hpp"
#include "../../domain/date.hpp"
#include "../../domain/date_period.hpp"
#include "../../domain/timeline_projection.hpp"
#include "calendar_layout.hpp"
#include "graphics/rect.hpp"

namespace timeline_geometry {

RectF PeriodArea(const CalendarLayout& layout,
                 const TimelineProjection& projection, const DatePeriod& period,
                 BandPart part) {
  const std::size_t row = projection.RowOf(period.Begin());
  const Date row_begin = projection.RowPeriod(row).Begin();
  const auto offset = [&](const Date& date) {
    return static_cast<float>(Date::DaysBetween(row_begin, date)) *
           layout.DayWidth();
  };
  RectF area = layout.GetPartArea(row, part);
  const float row_left = area.Left();
  area.SetLeft(row_left + offset(period.Begin()));
  area.SetRight(row_left + offset(period.End()));
  return area;
}

}  // namespace timeline_geometry
