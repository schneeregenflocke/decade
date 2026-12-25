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

// The day at `x`, or the row's first or last one beyond them.
Date DayInRow(const CalendarLayout& layout,
              const TimelineProjection& projection, std::size_t row, float x) {
  const DatePeriod row_period = projection.RowPeriod(row);
  const float offset = x - layout.GetPartArea(row, BandPart::kDayStrip).Left();
  const auto last_day = static_cast<float>(row_period.LengthDays() - 1);
  if (layout.DayWidth() <= 0.0F) {
    return row_period.Begin();
  }
  const float day = std::clamp(offset / layout.DayWidth(), 0.0F, last_day);
  return row_period.Begin().AddDays(static_cast<int>(day));
}

float VerticalDistance(const RectF& area, float y) {
  return std::max({area.Bottom() - y, y - area.Top(), 0.0F});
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
    const RectF day_strip = PeriodArea(
        layout, projection, projection.RowPeriod(row), BandPart::kDayStrip);
    if (Contains(day_strip, point)) {
      return DayInRow(layout, projection, row, point.x);
    }
  }
  return std::nullopt;
}

Date NearestDay(const CalendarLayout& layout,
                const TimelineProjection& projection, glm::vec2 point) {
  std::size_t nearest = 0;
  for (std::size_t row = 1; row < projection.RowCount(); ++row) {
    if (VerticalDistance(layout.GetRowArea(row), point.y) <
        VerticalDistance(layout.GetRowArea(nearest), point.y)) {
      nearest = row;
    }
  }
  return DayInRow(layout, projection, nearest, point.x);
}

BarGrip GripAt(const CalendarLayout& layout,
               const TimelineProjection& projection, const DatePeriod& period,
               glm::vec2 point, float edge_reach) {
  constexpr float kEdgeShare = 1.0F / 3.0F;
  for (const DatePeriod& piece : projection.SplitAtRowBoundaries(period)) {
    const RectF area =
        PeriodArea(layout, projection, piece, BandPart::kDayStrip);
    if (!Contains(area, point)) {
      continue;
    }
    const float reach = std::min(edge_reach, area.Width() * kEdgeShare);
    if (piece.Begin() == period.Begin() && point.x - area.Left() < reach) {
      return BarGrip::kBegin;
    }
    if (piece.End() == period.End() && area.Right() - point.x < reach) {
      return BarGrip::kEnd;
    }
  }
  return BarGrip::kWhole;
}

}  // namespace timeline_geometry
