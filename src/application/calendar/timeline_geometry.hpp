#ifndef TIMELINE_GEOMETRY_HPP
#define TIMELINE_GEOMETRY_HPP

#include <glm/vec2.hpp>
#include <optional>

#include "../../domain/band_part.hpp"
#include "../../domain/date.hpp"
#include "../../domain/date_period.hpp"
#include "../../domain/timeline_projection.hpp"
#include "calendar_layout.hpp"
#include "graphics/rect.hpp"

// Where calendar time lies on the page. Every place is local to the print area,
// as the layout states it.
namespace timeline_geometry {

// Where `period` lies in the given part of its row. Precondition: the period
// lies within one row, as SplitAtRowBoundaries cuts it.
[[nodiscard]] RectF PeriodArea(const CalendarLayout& layout,
                               const TimelineProjection& projection,
                               const DatePeriod& period, BandPart part);

// The day drawn at `point`; empty beside the days, and right of the last one
// where a common year ends short of its row.
[[nodiscard]] std::optional<Date> DayAt(const CalendarLayout& layout,
                                        const TimelineProjection& projection,
                                        glm::vec2 point);

}  // namespace timeline_geometry

#endif  // TIMELINE_GEOMETRY_HPP
