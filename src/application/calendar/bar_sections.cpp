#include "bar_sections.hpp"

#include <cstddef>
#include <cstdint>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/vector_float3.hpp>
#include <string>
#include <vector>

#include "../../domain/band_part.hpp"
#include "../../domain/calendar_config.hpp"
#include "../../domain/date_period.hpp"
#include "../../domain/locale_format.hpp"
#include "../../domain/shape_configuration.hpp"
#include "../../domain/timeline_projection.hpp"
#include "calendar_scene_nodes.hpp"
#include "graphics/child_pool.hpp"
#include "graphics/font.hpp"
#include "graphics/pick_id.hpp"
#include "graphics/rect.hpp"
#include "graphics/scene_shape_filler.hpp"
#include "graphics/shapes.hpp"
#include "section_context.hpp"
#include "timeline_geometry.hpp"

namespace calendar_sections {

BarSceneResult BuildBars(const SectionContext& ctx) {
  BarSceneResult result;

  // One group per entry: it carries the category style and holds the bar
  // pieces — one per row the entry reaches — beside their labels.
  ChildPool entry_pool(ctx.nodes.date_bars);
  for (size_t entry = 0; entry < ctx.date_entry_bars.GetNumberBars(); ++entry) {
    const auto& bar_data = ctx.date_entry_bars.GetBar(entry);
    const auto shape_config = ctx.shape_config.GetDynamicConfiguration(
        static_cast<size_t>(bar_data.GetCategory()));

    const auto entry_node = entry_pool.Next(EntryNodeName(entry));
    entry_node->SetStyleId(shape_config.Key());
    result.entry_nodes.push_back(entry_node);

    const std::vector<DatePeriod> pieces =
        ctx.projection.SplitAtRowBoundaries(bar_data.Period());
    ChildPool members(entry_node);
    for (size_t index = 0; index < pieces.size(); ++index) {
      const RectF bar_area = timeline_geometry::PeriodArea(
          ctx.layout, ctx.projection, pieces[index], BandPart::kDayStrip);

      // The position lives in the node transform (ready for dragging), the
      // size in the shape geometry. A pure translation keeps the outline width
      // constant, which a scale matrix would distort.
      const auto piece = members.NextShape<BoxesShape>(
          "piece " + std::to_string(index), calendar_layers::kBars,
          ctx.rectangles_shader);
      piece.node->SetModelMatrix(glm::translate(
          glm::mat4(1.0F),
          glm::vec3(bar_area.Left(), bar_area.Bottom(), detail::kZero)));
      piece.shape.SetShape(RectF(detail::kZero, bar_area.Width(), detail::kZero,
                                 bar_area.Height()),
                           shape_config.LineWidth());
      piece.shape.SetColors(shape_config.OutlineColor(),
                            shape_config.FillColor());

      // Page-space box for hit-testing: the piece's world position is
      // layout.PrintAreaOrigin() + the bar's corner.
      result.pick_boxes.push_back(PickBox{
          .id = {.kind = PickId::Kind::kBar, .index = entry},
          .rect = bar_area.Shift(ctx.layout.PrintAreaOrigin().x,
                                 ctx.layout.PrintAreaOrigin().y),
      });
    }
    for (size_t index = 0; index < pieces.size(); ++index) {
      const auto label =
          members.NextShape<FontShape>("label " + std::to_string(index),
                                       calendar_layers::kText, ctx.font_shader);
      scene_shapes::SetCenteredText(
          label.shape, bar_data.GetText(),
          timeline_geometry::PeriodArea(ctx.layout, ctx.projection,
                                        pieces[index], BandPart::kEntryLabels)
              .Center(),
          ctx.layout.BandPartHeight(BandPart::kEntryLabels), ctx.font);
    }
  }

  return result;
}

RectF CoverageLabelArea(const RectF& bar, float text_width,
                        const RectF& calendar_area) {
  const float gap = bar.Height();
  RectF label = bar;
  label.SetLeft(bar.Right() + gap);
  label.SetRight(label.Left() + text_width);
  if (label.Right() > calendar_area.Right()) {
    label.SetRight(bar.Right() - gap);
    label.SetLeft(label.Right() - text_width);
  }
  return label;
}

void BuildCoverage(const SectionContext& ctx) {
  auto labels = detail::TextPool(ctx, ctx.nodes.coverage_labels);
  const float text_size = ctx.layout.BandPartHeight(BandPart::kCoverage);
  const bool drawn =
      ctx.calendar_config.ShowsCoverage() && !ctx.date_entry_bars.is_empty();
  const std::size_t drawn_rows = drawn ? ctx.projection.RowCount() : 0;
  std::vector<RectF> bars;

  for (std::size_t row = 0; row < drawn_rows; ++row) {
    const DatePeriod row_period = ctx.projection.RowPeriod(row);
    const std::int64_t covered_days =
        ctx.date_entry_bars.CoveredDaysIn(row_period);

    RectF bar = ctx.layout.GetPartArea(row, BandPart::kCoverage);
    bar.SetRight(bar.Left() +
                 (static_cast<float>(covered_days) * ctx.layout.DayWidth()));
    bars.push_back(bar);

    const std::string share = ctx.locale_formatter.FormatPercent(
        static_cast<double>(covered_days) /
        static_cast<double>(row_period.LengthDays()));
    const RectF label_area = CoverageLabelArea(
        bar, ctx.font->TextWidth(share, text_size), ctx.layout.CalendarArea());
    detail::SetCenteredText(ctx, labels,
                            "coverage label " + std::to_string(row), share,
                            label_area.Center(), text_size);
  }

  detail::FillRectangles(
      ctx.nodes.coverage, bars,
      ctx.shape_config.GetShapeConfiguration(ShapeConfigSet::kCoverageKey));
}

}  // namespace calendar_sections
