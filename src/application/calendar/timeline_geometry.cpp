#include "timeline_geometry.hpp"

#include <algorithm>
#include <cstddef>
#include <glm/ext/vector_float2.hpp>
#include <optional>

#include "../../domain/band_part.hpp"
#include "../../domain/date.hpp"
#include "../../domain/date_period.hpp"
#include "../../domain/timeline_projection.hpp"
#include "calendar_layout.hpp"
#include "graphics/rect.hpp"

namespace timeline_geometry {

namespace {

bool Contains(const RectF& area, glm::vec2 point) {
  return point.x >= area.Left() && point.x < area.Right() &&
         point.y >= area.Bottom() && point.y < area.Top();
}

}  // namespace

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

std::optional<Date> DayAt(const CalendarLayout& layout,
                          const TimelineProjection& projection,
                          glm::vec2 point) {
  for (std::size_t row = 0; row < projection.RowCount(); ++row) {
    const DatePeriod row_period = projection.RowPeriod(row);
    const RectF days =
        PeriodArea(layout, projection, row_period, BandPart::kDays);
    if (Contains(days, point)) {
      const float day = (point.x - days.Left()) / layout.DayWidth();
      return std::min(row_period.Begin().AddDays(static_cast<int>(day)),
                      row_period.Last());
    }
  }
  return std::nullopt;
}

}  // namespace timeline_geometry
