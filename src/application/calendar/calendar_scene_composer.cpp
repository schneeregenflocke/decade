#include "calendar_scene_composer.hpp"

#include <algorithm>
#include <cstddef>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "../../domain/calendar_config.hpp"
#include "../../domain/calendar_metrics.hpp"
#include "../../domain/date.hpp"
#include "../../domain/date_category.hpp"
#include "../../domain/date_entry_bars.hpp"
#include "../../domain/font_config.hpp"
#include "../../domain/hovered_element.hpp"
#include "../../domain/locale_format.hpp"
#include "../../domain/scene_snapshot.hpp"
#include "../../domain/shape_configuration.hpp"
#include "../../domain/text_edit_view.hpp"
#include "../../domain/timeline_projection.hpp"
#include "../../domain/title_config.hpp"
#include "bar_sections.hpp"
#include "calendar_layout.hpp"
#include "calendar_scene_nodes.hpp"
#include "graphics/font.hpp"
#include "graphics/graphics_engine.hpp"
#include "graphics/pick_id.hpp"
#include "graphics/rect.hpp"
#include "graphics/scene.hpp"
#include "graphics/scene_graph.hpp"
#include "graphics/shaders.hpp"
#include "graphics/shapes.hpp"
#include "grid_sections.hpp"
#include "legend_section.hpp"
#include "scene_highlighter.hpp"
#include "scene_snapshot_builder.hpp"
#include "section_context.hpp"
#include "timeline_geometry.hpp"
#include "title_section.hpp"

CalendarSceneComposer::CalendarSceneComposer(
    GraphicsEngine& graphics_engine_in, Scene& scene_in,
    const std::shared_ptr<Font>& font_in, const FontConfig& font_config_in,
    const RectF& page_size_in, const RectF& page_margin_in,
    const TitleConfig& title_config_in,
    const CalendarConfig& calendar_config_in,
    const ShapeConfigSet& shape_config_in,
    const DateCategories& date_categories_in,
    const DateEntryBars& date_entry_bars_in,
    const LocaleFormatter& locale_formatter_in)
    : scene_(scene_in),
      graphics_engine_(graphics_engine_in),
      rectangles_shader_(
          RequireShader(graphics_engine_in, "Rectangles Shader")),
      font_shader_(RequireShader(graphics_engine_in, "Font Shader")),
      font_(font_in),
      font_config_(font_config_in),
      page_size_(page_size_in),
      page_margin_(page_margin_in),
      title_config_(title_config_in),
      calendar_config_(calendar_config_in),
      shape_config_(shape_config_in),
      date_categories_(date_categories_in),
      date_entry_bars_(date_entry_bars_in),
      locale_formatter_(locale_formatter_in) {
  graphics_engine_.SetScene(scene_);
  Shader& simple_shader = RequireShader(graphics_engine_, "Simple Shader");

  // The fixed scene skeleton (named nodes, their painter layers and parent
  // attachments) is built once here; the handles drive the section builders.
  nodes_ = BuildCalendarSceneNodes(scene_, simple_shader, rectangles_shader_,
                                   font_shader_, font_);
}

Shader& CalendarSceneComposer::RequireShader(GraphicsEngine& graphics_engine,
                                             const std::string& name) {
  const auto found = graphics_engine.SearchShader(name);
  if (!found.has_value()) {
    throw std::runtime_error("shader not found: " + name);
  }
  return found->get();
}

void CalendarSceneComposer::Build() {
  FillShape& page_shape = nodes_.page.Shape();
  page_shape.SetShape(page_size_);
  page_shape.SetColor(glm::vec4(kOne, kOne, kOne, kOne));

  projection_ = TimelineProjection(calendar_config_);
  layout_ = CalendarLayout(page_size_, page_margin_, title_config_.AreaHeight(),
                           calendar_config_);

  // The print-area node carries the print area's offset within the page;
  // every descendant is computed in print-area-local coordinates (origin at
  // the print area's bottom-left). The page rectangle itself stays in
  // absolute page space on the untransformed page node above.
  nodes_.print_area.Node()->SetModelMatrix(
      glm::translate(glm::mat4(1.0F), layout_.PrintAreaOrigin()));

  const calendar_sections::SectionContext ctx = MakeContext();
  calendar_sections::BuildPrintArea(ctx);
  pick_boxes_.clear();
  pick_boxes_.push_back(calendar_sections::BuildTitle(ctx));
  label_text_sizes_ = calendar_sections::BuildCalendarLabels(ctx);
  calendar_sections::BuildDays(ctx);
  calendar_sections::BuildMonths(ctx);
  calendar_sections::BuildYears(ctx);
  calendar_sections::BarSceneResult bars = calendar_sections::BuildBars(ctx);
  pick_boxes_.insert(pick_boxes_.end(), bars.pick_boxes.begin(),
                     bars.pick_boxes.end());
  calendar_sections::BuildCoverage(ctx);
  legend_ = calendar_sections::BuildLegend(ctx);

  // Hand the fresh entry nodes to the highlighter, which re-applies the
  // persisted hover and selection highlights to the new geometry.
  highlighter_.Refresh(std::move(bars.entry_nodes));
}

RectF CalendarSceneComposer::DrawingExtent() const {
  const glm::vec3& origin = layout_.PrintAreaOrigin();
  // What runs past the page keeps the page's margin there too.
  const RectF drawn =
      layout_.CalendarArea().Enclosing(legend_.area).Expand(page_margin_);
  return page_size_.Enclosing(drawn.Shift(origin.x, origin.y));
}

CalendarMetrics CalendarSceneComposer::Metrics() const {
  return {{
              .day = layout_.DayWidth(),
              .row_labels = layout_.YLabelsArea().Width(),
              .legend_entry = legend_.entry_width,
          },
          {
              .parts = layout_.BandPartHeights(),
              .column_labels = layout_.XLabelsArea().Height(),
              .legend = layout_.LegendArea().Height(),
          },
          label_text_sizes_};
}

calendar_sections::SectionContext CalendarSceneComposer::MakeContext() const {
  return calendar_sections::SectionContext{
      .nodes = nodes_,
      .layout = layout_,
      .projection = projection_,
      .shape_config = shape_config_,
      .calendar_config = calendar_config_,
      .title_config = title_config_,
      .date_categories = date_categories_,
      .date_entry_bars = date_entry_bars_,
      .text_edit = text_edit_,
      .font = font_,
      .font_config = font_config_,
      .locale_formatter = locale_formatter_,
      .rectangles_shader = rectangles_shader_,
      .font_shader = font_shader_,
  };
}

SceneNodeSnapshot CalendarSceneComposer::SceneSnapshot() const {
  return BuildSceneSnapshot(scene_.Root());
}

const std::vector<PickBox>& CalendarSceneComposer::PickBoxes() const {
  return pick_boxes_;
}

void CalendarSceneComposer::SetHovered(
    const std::optional<HoveredElement>& hovered) {
  highlighter_.SetHovered(hovered);
}

void CalendarSceneComposer::SetSelectedNodes(
    const std::vector<std::string>& paths) {
  highlighter_.SetSelectedNodes(paths);
}

void CalendarSceneComposer::SetHighlightsVisible(bool visible) {
  highlighter_.SetVisible(visible);
}

void CalendarSceneComposer::SetTextEdit(
    const std::optional<TextEditView>& text_edit) {
  text_edit_ = text_edit;
}

std::optional<std::string> CalendarSceneComposer::NodePathFor(
    const PickId& picked) const {
  const auto node = highlighter_.NodeFor(picked);
  if (!node) {
    return std::nullopt;
  }
  return FindNodePath(scene_.Root(), *node);
}

std::vector<HoveredElement> CalendarSceneComposer::ElementsAt(
    glm::vec2 page_point) const {
  std::vector<HoveredElement> elements;
  for (const SceneHit& hit : nodes_.page.Node()->HitsAt(page_point)) {
    if (const auto element = ElementOf(hit);
        element && !std::ranges::contains(elements, *element)) {
      elements.push_back(*element);
    }
  }
  return elements;
}

std::optional<HoveredElement> CalendarSceneComposer::ElementOf(
    const SceneHit& hit) const {
  const auto& entries = nodes_.date_bars->GetChildren();
  const auto entry = std::ranges::find_if(entries, [&](const auto& candidate) {
    return std::ranges::contains(candidate->GetChildren(), hit.node,
                                 &std::shared_ptr<SceneNode>::get);
  });
  const bool in_entry = entry != entries.end();
  const auto path = FindNodePath(scene_.Root(), in_entry ? **entry : *hit.node);
  if (!path) {
    return std::nullopt;
  }
  return HoveredElement{
      .node_path = *path,
      .box = in_entry ? std::nullopt : std::optional(hit.box),
  };
}

std::string CalendarSceneComposer::EntryNodePath(std::size_t entry) const {
  return FindNodePath(scene_.Root(), *nodes_.date_bars).value_or("") + '/' +
         EntryNodeName(entry);
}

std::optional<std::size_t> CalendarSceneComposer::EntryAt(
    const std::string& path) const {
  return highlighter_.EntryAt(path);
}

std::size_t CalendarSceneComposer::TitleCaretIndexAt(
    glm::vec2 page_point) const {
  const calendar_sections::SectionContext ctx = MakeContext();
  return calendar_sections::title_edit::CaretIndexAt(
      ctx, calendar_sections::title_edit::Layout(ctx), page_point);
}

std::optional<Date> CalendarSceneComposer::DayAt(glm::vec2 page_point) const {
  return timeline_geometry::DayAt(layout_, projection_,
                                  InPrintArea(page_point));
}

Date CalendarSceneComposer::NearestDay(glm::vec2 page_point) const {
  return timeline_geometry::NearestDay(layout_, projection_,
                                       InPrintArea(page_point));
}

timeline_geometry::BarGrip CalendarSceneComposer::GripAt(
    std::size_t entry, glm::vec2 page_point, float edge_reach) const {
  return timeline_geometry::GripAt(layout_, projection_,
                                   date_entry_bars_.GetBar(entry).Period(),
                                   InPrintArea(page_point), edge_reach);
}

glm::vec2 CalendarSceneComposer::InPrintArea(glm::vec2 page_point) const {
  return page_point - glm::vec2(layout_.PrintAreaOrigin());
}
