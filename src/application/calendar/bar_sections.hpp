#ifndef BAR_SECTIONS_HPP
#define BAR_SECTIONS_HPP

#include "graphics/rect.hpp"
#include "section_context.hpp"

// The date bars with their labels and pick boxes, plus the coverage of
// each row beside them — both read the same bar data, hence one file.

namespace calendar_sections {

[[nodiscard]] BarSceneResult BuildBars(const SectionContext& ctx);

// Where the percentage beside a coverage bar stands: right of it, and inside
// its end once it would leave the calendar.
[[nodiscard]] RectF CoverageLabelArea(const RectF& bar, float text_width,
                                      const RectF& calendar_area);

void BuildCoverage(const SectionContext& ctx);

}  // namespace calendar_sections

#endif  // BAR_SECTIONS_HPP
