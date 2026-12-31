#ifndef CALENDAR_SCENE_NODES_HPP
#define CALENDAR_SCENE_NODES_HPP

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>

#include "graphics/font.hpp"
#include "graphics/scene.hpp"
#include "graphics/scene_graph.hpp"
#include "graphics/shaders.hpp"
#include "graphics/shape_node.hpp"
#include "graphics/shapes.hpp"

// Painter draw layers for the calendar (lower = further back). The bars sit
// above the grid background so the day/sunday/month cells do not cover them;
// text sits on top, and the scene-tree selection overlay on top of everything.
// Shared by the skeleton factory (fixed nodes) and the section builders, whose
// dynamic children take the same layers.
namespace calendar_layers {
inline constexpr int kPage = 0;
inline constexpr int kArea = 10;
inline constexpr int kGrid = 20;
inline constexpr int kBars = 30;
inline constexpr int kTextSelection = 35;
inline constexpr int kText = 40;
inline constexpr int kCaret = 45;
inline constexpr int kOverlay = 50;
}  // namespace calendar_layers

// Stable handles to the fixed scene-skeleton nodes, created once and reached
// directly by the section builders. Container nodes (the date bars, the text
// groups, …) carry no shape; their dynamic children are (re)built each frame.
//
// Each node's display name lives here as a `k…Name` constant right next to its
// handle, so the name and the variable are defined together in one place (the
// single source of truth). The factory below wires both; these names are what
// the scene-tree panel shows, so they are written for humans (Title Case,
// describing the node's purpose).
struct CalendarSceneNodes {
  static constexpr std::string_view kPageName = "Page";
  ShapeNode<FillShape> page;

  static constexpr std::string_view kSelectionOverlayName = "Selection overlay";
  ShapeNode<BoxesShape> selection_overlay;

  static constexpr std::string_view kHoverOverlayName = "Hover overlay";
  ShapeNode<BoxesShape> hover_overlay;

  static constexpr std::string_view kPrintAreaName = "Print area";
  ShapeNode<BoxesShape> print_area;

  static constexpr std::string_view kTitleFrameName = "Title frame";
  ShapeNode<BoxesShape> title_area;

  static constexpr std::string_view kTitleTextName = "Title text";
  ShapeNode<FontShape> title_text;

  static constexpr std::string_view kTitleSelectionName = "Title selection";
  ShapeNode<FillShape> title_selection;

  static constexpr std::string_view kTitleCaretName = "Title caret";
  ShapeNode<FillShape> title_caret;

  static constexpr std::string_view kRowLabelsName = "Row labels";
  ShapeNode<BoxesShape> row_labels;

  static constexpr std::string_view kColumnLabelsName = "Column labels";
  ShapeNode<BoxesShape> column_labels;

  static constexpr std::string_view kYearCellsName = "Year cells";
  ShapeNode<BoxesShape> year_cells;

  static constexpr std::string_view kMonthCellsName = "Month cells";
  ShapeNode<BoxesShape> month_cells;

  static constexpr std::string_view kDayCellsName = "Day cells";
  ShapeNode<BoxesShape> day_cells;

  static constexpr std::string_view kSundayCellsName = "Sunday cells";
  ShapeNode<BoxesShape> sunday_cells;

  static constexpr std::string_view kDateBarsName = "Date bars";
  std::shared_ptr<SceneNode> date_bars;

  static constexpr std::string_view kCoverageName = "Coverage";
  ShapeNode<BoxesShape> coverage;

  static constexpr std::string_view kCoverageLabelsName = "Coverage labels";
  std::shared_ptr<SceneNode> coverage_labels;

  static constexpr std::string_view kLegendFrameName = "Legend frame";
  // The legend frame is a leaf with no later updates, so it has no handle here;
  // its name constant lives with the others to keep them all in one place.

  static constexpr std::string_view kLegendEntriesName = "Legend entries";
  std::shared_ptr<SceneNode> legend_entries;

  static constexpr std::string_view kLegendLabelsName = "Legend labels";
  std::shared_ptr<SceneNode> legend_labels;

  static constexpr std::string_view kColumnLabelTextsName =
      "Column label texts";
  std::shared_ptr<SceneNode> column_label_texts;

  static constexpr std::string_view kRowLabelTextsName = "Row label texts";
  std::shared_ptr<SceneNode> row_label_texts;
};

// The node of the date entry at `entry` (from 0), named by the number the
// entries table and the bar label show. A pure function of the index, so the
// path of an entry is known before the scene holding it is built.
[[nodiscard]] std::string EntryNodeName(std::size_t entry);

// Builds the fixed scene skeleton under the scene's root once: every named node
// plus its painter layer and parent attachment. Returns the handles for the
// section builders. The hierarchy is page -> print area -> (the calendar's
// areas), with the selection and hover overlays as hidden top-layer siblings of
// the page.
[[nodiscard]] CalendarSceneNodes BuildCalendarSceneNodes(
    Scene& scene, Shader& simple_shader, Shader& rectangles_shader,
    Shader& font_shader, const std::shared_ptr<Font>& font);

#endif  // CALENDAR_SCENE_NODES_HPP
