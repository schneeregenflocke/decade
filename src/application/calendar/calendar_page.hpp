#ifndef CALENDAR_PAGE_HPP
#define CALENDAR_PAGE_HPP

#include <glm/vec2.hpp>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "../../domain/calendar_config.hpp"
#include "../../domain/date.hpp"
#include "../../domain/date_category.hpp"
#include "../../domain/date_entry.hpp"
#include "../../domain/date_entry_bars.hpp"
#include "../../domain/date_entry_preview.hpp"
#include "../../domain/font_config.hpp"
#include "../../domain/hovered_element.hpp"
#include "../../domain/locale_config.hpp"
#include "../../domain/locale_format.hpp"
#include "../../domain/page_setup_config.hpp"
#include "../../domain/shape_configuration.hpp"
#include "../../domain/state_topics.hpp"
#include "../../domain/text_edit_view.hpp"
#include "../../domain/title_config.hpp"
#include "../../infrastructure/font_lookup.hpp"
#include "../render_surface.hpp"
#include "calendar_scene_composer.hpp"
#include "graphics/font.hpp"
#include "graphics/graphics_engine.hpp"
#include "graphics/pick_id.hpp"
#include "graphics/rect.hpp"
#include "graphics/scene.hpp"
#include "physics/physics_world.hpp"
#include "timeline_geometry.hpp"

// Rendering adapter: owns the domain state relevant to the calendar drawing,
// receives updates via the Receive* slots, and drives the CalendarSceneComposer
// to (re)build the scene graph. All state is held as plain value objects
// (copyable); every incoming signal carries a value, so the slots just assign.
class CalendarPage {
 public:
  CalendarPage(GraphicsEngine& graphics_engine,
               application::RenderSurface& render_surface,
               const FontLookup& font_lookup, const FontConfig& font_config,
               const LocaleFormatter& locale_formatter,
               domain::SceneSnapshotTopic& snapshot_topic,
               domain::CalendarMetricsTopic& metrics_topic);

  void ReceiveDateCategories(
      const std::vector<DateCategory>& date_categories_in);

  void ReceiveDateEntries(const std::vector<DateEntry>& date_entries);

  void ReceivePageSetup(const PageSetupConfig& page_setup_config);

  // Reloading the font file pays off only when it changes; the size takes hold
  // without a reload, because Font rasters em-normalised.
  void ReceiveFont(const FontConfig& font_config);

  // The formatter speaks the new locale already; the labels follow.
  void ReceiveLocaleConfig(const LocaleConfig& locale_config);

  void ReceiveTitleConfig(const TitleConfig& incoming_title_config);

  void ReceiveCalendarConfig(const CalendarConfig& incoming_calendar_config);

  void ReceiveShapeConfigSet(const ShapeConfigSet& incoming_shape_config_set);

  // A burst of changes gets one rebuild, not one per change: while the bracket
  // stands the work is only noted, and the closing half does it once (#36).
  void ReceiveStateBurst(bool open);

  void Update();

  // Hit-tests a page-space point against the pickable elements, returning the
  // element's PickId.
  [[nodiscard]] std::optional<PickId> Pick(glm::vec2 page_point) const;

  // What is drawn at a point in page space, in the order it takes the hover: a
  // date entry by its bar, then whatever is painted last.
  [[nodiscard]] std::vector<HoveredElement> ElementsAt(
      glm::vec2 page_point) const;

  // Highlights the hovered element in place (no rebuild) and repaints.
  void ReceiveHovered(const std::optional<HoveredElement>& hovered);

  // Highlights the selected nodes in place and repaints. A path identifies a
  // node within the scene graph.
  void ReceiveSelectedNodes(const std::vector<std::string>& paths);

  // Hover and selection belong to the screen. Whoever wants the page alone
  // takes them off for the time of a render; what is hovered and selected
  // stays.
  void SetHighlightsVisible(bool visible);

  // Draws the running text edit. The text changes the geometry, so a rebuild is
  // needed — but no new scene snapshot: the user's tree does not change while
  // typing, and rebuilding it per keystroke would disturb the selection in the
  // panel.
  void ReceiveTextEdit(const std::optional<TextEditView>& text_edit);

  // Draws a dragged entry where it stands for now. Like a text edit it needs a
  // rebuild but no new scene snapshot, and picking keeps to the entries.
  void ReceiveDateEntryPreview(const DateEntryPreview& preview);

  // The path of the scene node a hit element means.
  [[nodiscard]] std::optional<std::string> NodePathFor(
      const PickId& picked) const;

  // The cursor index a click in page space means within the title line.
  [[nodiscard]] std::size_t TitleCaretIndexAt(glm::vec2 page_point) const;

  // The day drawn at a point in page space; empty beside the day strip.
  [[nodiscard]] std::optional<Date> DayAt(glm::vec2 page_point) const;

  [[nodiscard]] Date NearestDay(glm::vec2 page_point) const;

  // What a point takes hold of on the bar of the date entry; an edge reaches
  // `edge_reach` into the bar.
  [[nodiscard]] timeline_geometry::BarGrip GripAt(std::size_t entry,
                                                  glm::vec2 page_point,
                                                  float edge_reach) const;

  // The entries table speaks of date entries, the selection of node paths.
  // The paths of entries do not wait for the rebuild that makes their nodes:
  // the table sends its selection while the new entries are still on the way
  // to this page.
  [[nodiscard]] std::vector<std::string> EntryNodePaths(
      const std::vector<std::size_t>& entries) const;

  // The date entries among the selected nodes; every other node drops out.
  [[nodiscard]] std::vector<std::size_t> EntriesAt(
      const std::vector<std::string>& paths) const;

 private:
  void Rebuild();

  // The one place the scene gets built, so the debug channel sees every rebuild
  // and what it cost, and the one place that has to see to the GL context. A
  // rebuild allocates buffers and textures, and it is driven by the bus: a
  // panel edit, a loaded project, a keystroke in the title. None of those is a
  // paint, so nothing has made a context current by then.
  void BuildScene(const char* reason);

  application::RenderSurface& render_surface_;
  // Nested brackets are counted, not toggled: a load inside a load would
  // otherwise let the inner one rebuild while the outer still runs.
  std::size_t open_bursts_{0};
  bool pending_update_{false};
  std::size_t build_count_{0};
  domain::SceneSnapshotTopic& snapshot_topic_;
  domain::CalendarMetricsTopic& metrics_topic_;
  const FontLookup& font_lookup_;

  PhysicsWorld physics_world_;

  FontConfig font_config_;
  FontFile font_file_;
  std::shared_ptr<Font> font_;
  RectF page_size_;
  RectF page_margin_;

  DateEntryBars date_entry_bars_;
  DateCategories date_categories_;
  CalendarConfig calendar_config_;
  ShapeConfigSet shape_config_;
  TitleConfig title_config_;

  // The single owner (SSOT) of the render scene graph. Declared before the
  // builder, which borrows it; both outlive the GraphicsEngine's use of it.
  Scene scene_;

  // Declared last: binds references to the value members above, which must
  // already be constructed when the composer is initialised.
  CalendarSceneComposer scene_composer_;
};
#endif  // CALENDAR_PAGE_HPP
