#ifndef TIMELINE_GEOMETRY_HPP
#define TIMELINE_GEOMETRY_HPP

#include "../../domain/band_part.hpp"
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

}  // namespace timeline_geometry

#endif  // TIMELINE_GEOMETRY_HPP
