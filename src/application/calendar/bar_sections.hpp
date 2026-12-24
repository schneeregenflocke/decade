#ifndef BAR_SECTIONS_HPP
#define BAR_SECTIONS_HPP

#include "graphics/rect.hpp"
#include "section_context.hpp"

// The date bars with their labels and pick boxes, plus the per-year coverage
// beside them — both read the same bar data, hence one file.

namespace calendar_sections {

[[nodiscard]] BarSceneResult BuildBars(const SectionContext& ctx);

// Returns the area drawn on. Overlapping entries count more than once, so a
// bar may run past the calendar area, and its label stands behind it.
[[nodiscard]] RectF BuildAnnualCoverage(const SectionContext& ctx);

}  // namespace calendar_sections

#endif  // BAR_SECTIONS_HPP
