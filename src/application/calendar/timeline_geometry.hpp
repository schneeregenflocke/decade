#ifndef TIMELINE_GEOMETRY_HPP
#define TIMELINE_GEOMETRY_HPP

#include <cstdint>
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

// The day drawn at `point`; empty beside the day strip, and right of the last
// one where a common year ends short of its row.
[[nodiscard]] std::optional<Date> DayAt(const CalendarLayout& layout,
                                        const TimelineProjection& projection,
                                        glm::vec2 point);

// The day nearest to `point`, for a drag that leaves the strip: the row at its
// height, or the outermost one, and the day in it.
[[nodiscard]] Date NearestDay(const CalendarLayout& layout,
                              const TimelineProjection& projection,
                              glm::vec2 point);

// What a pointer on a bar takes hold of.
enum class BarGrip : std::uint8_t { kBegin, kWhole, kEnd };

// The grip at `point` on the bar over `period`. An edge reaches `edge_reach`
// into the bar, but never past a third of the piece it bounds. The cuts at the
// end of a row are no edges.
[[nodiscard]] BarGrip GripAt(const CalendarLayout& layout,
                             const TimelineProjection& projection,
                             const DatePeriod& period, glm::vec2 point,
                             float edge_reach);

}  // namespace timeline_geometry

#endif  // TIMELINE_GEOMETRY_HPP
