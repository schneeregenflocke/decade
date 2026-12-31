#include "calendar_page.hpp"

#include <chrono>
#include <cstddef>
#include <exception>
#include <glm/ext/vector_float2.hpp>
#include <iostream>
#include <memory>
#include <optional>
#include <ratio>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "../../common/debug_log.hpp"
#include "../../domain/calendar_config.hpp"
#include "../../domain/date.hpp"
#include "../../domain/date_category.hpp"
#include "../../domain/date_entry.hpp"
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
#include "graphics/font.hpp"
#include "graphics/graphics_engine.hpp"
#include "graphics/pick_id.hpp"
#include "page_geometry.hpp"
#include "timeline_geometry.hpp"

namespace {

FontFile RequireFontFile(const FontLookup& font_lookup,
                         const FontConfig& font_config) {
  auto font_file = font_lookup.FileOf(font_config);
  if (!font_file) {
    throw std::runtime_error(font_file.error());
  }
  return *std::move(font_file);
}

}  // namespace

CalendarPage::CalendarPage(GraphicsEngine& graphics_engine,
                           application::RenderSurface& render_surface,
                           const FontLookup& font_lookup,
                           const FontConfig& font_config,
                           const LocaleFormatter& locale_formatter,
                           domain::SceneSnapshotTopic& snapshot_topic,
                           domain::CalendarMetricsTopic& metrics_topic)
    : render_surface_(render_surface),
      snapshot_topic_(snapshot_topic),
      metrics_topic_(metrics_topic),
      font_lookup_(font_lookup),
      font_config_(font_config),
      font_file_(RequireFontFile(font_lookup, font_config)),
      font_(std::make_shared<Font>(font_file_.path, font_file_.face_index)),
      scene_composer_(graphics_engine, scene_, font_, font_config_, page_size_,
                      page_margin_, title_config_, calendar_config_,
                      shape_config_, date_categories_, date_entry_bars_,
                      locale_formatter) {}

void CalendarPage::ReceiveDateCategories(
    const std::vector<DateCategory>& date_categories_in) {
  date_categories_.Assign(date_categories_in);
  date_entry_bars_.ReceiveDateCategories(date_categories_in);
  Update();
}

void CalendarPage::ReceiveDateEntries(
    const std::vector<DateEntry>& date_entries) {
  date_entry_bars_.ReceiveDateEntries(date_entries);
  Update();
}

void CalendarPage::ReceivePageSetup(const PageSetupConfig& page_setup_config) {
  page_size_ = PageRect(page_setup_config);
  page_margin_ = PageMarginRect(page_setup_config);
  Update();
}

void CalendarPage::ReceiveFont(const FontConfig& font_config) {
  // An exception out of a slot ends the program, and a font that does not load
  // is no reason to.
  try {
    const FontFile font_file = RequireFontFile(font_lookup_, font_config);
    if (font_file != font_file_) {
      // A font is GL: it rasters its glyphs into a texture.
      render_surface_.MakeGraphicsCurrent();
      font_ = std::make_shared<Font>(font_file.path, font_file.face_index);
      font_file_ = font_file;
    }
  } catch (const std::exception& error) {
    std::cerr << "The calendar keeps its font: " << error.what() << '\n';
    return;
  }
  font_config_ = font_config;
  Update();
}

void CalendarPage::ReceiveLocaleConfig(const LocaleConfig& /*locale_config*/) {
  Update();
}

void CalendarPage::ReceiveTitleConfig(
    const TitleConfig& incoming_title_config) {
  title_config_ = incoming_title_config;
  Update();
}

void CalendarPage::ReceiveCalendarConfig(
    const CalendarConfig& incoming_calendar_config) {
  calendar_config_ = incoming_calendar_config;
  Update();
}

void CalendarPage::ReceiveShapeConfigSet(
    const ShapeConfigSet& incoming_shape_config_set) {
  shape_config_ = incoming_shape_config_set;
  Update();
}

void CalendarPage::ReceiveStateBurst(bool open) {
  if (open) {
    ++open_bursts_;
    return;
  }
  if (open_bursts_ > 0) {
    --open_bursts_;
  }
  if (open_bursts_ == 0 && pending_update_) {
    pending_update_ = false;
    Rebuild();
  }
}

void CalendarPage::Update() {
  if (open_bursts_ > 0) {
    pending_update_ = true;
    return;
  }
  Rebuild();
}

std::optional<PickId> CalendarPage::Pick(glm::vec2 page_point) const {
  return physics_world_.Raycast(page_point);
}

std::vector<HoveredElement> CalendarPage::ElementsAt(
    glm::vec2 page_point) const {
  std::vector<HoveredElement> elements = scene_composer_.ElementsAt(page_point);
  // The title is left to what is drawn: its text and its frame are two nodes.
  if (const auto picked = Pick(page_point);
      picked && picked->kind == PickId::Kind::kBar) {
    if (const auto path = NodePathFor(*picked)) {
      const HoveredElement entry{.node_path = *path, .box = std::nullopt};
      std::erase(elements, entry);
      elements.insert(elements.begin(), entry);
    }
  }
  return elements;
}

void CalendarPage::ReceiveHovered(
    const std::optional<HoveredElement>& hovered) {
  // The overlay fills a vertex buffer.
  render_surface_.MakeGraphicsCurrent();
  scene_composer_.SetHovered(hovered);
  render_surface_.Repaint();
}

void CalendarPage::ReceiveSelectedNodes(const std::vector<std::string>& paths) {
  // The overlay fills a vertex buffer.
  render_surface_.MakeGraphicsCurrent();
  scene_composer_.SetSelectedNodes(paths);
  render_surface_.Repaint();
}

void CalendarPage::SetHighlightsVisible(bool visible) {
  render_surface_.MakeGraphicsCurrent();
  scene_composer_.SetHighlightsVisible(visible);
}

void CalendarPage::ReceiveTextEdit(
    const std::optional<TextEditView>& text_edit) {
  scene_composer_.SetTextEdit(text_edit);
  BuildScene("text edit");
  render_surface_.Repaint();
}

void CalendarPage::ReceiveDateEntryPreview(const DateEntryPreview& preview) {
  date_entry_bars_.ReceiveDateEntryPreview(preview);
  BuildScene("entry preview");
  render_surface_.Repaint();
}

std::optional<std::string> CalendarPage::NodePathFor(
    const PickId& picked) const {
  return scene_composer_.NodePathFor(picked);
}

std::vector<std::string> CalendarPage::EntryNodePaths(
    const std::vector<std::size_t>& entries) const {
  std::vector<std::string> paths;
  paths.reserve(entries.size());
  for (const std::size_t entry : entries) {
    paths.push_back(scene_composer_.EntryNodePath(entry));
  }
  return paths;
}

std::vector<std::size_t> CalendarPage::EntriesAt(
    const std::vector<std::string>& paths) const {
  std::vector<std::size_t> entries;
  for (const std::string& path : paths) {
    if (const auto entry = scene_composer_.EntryAt(path); entry.has_value()) {
      entries.push_back(*entry);
    }
  }
  return entries;
}

std::size_t CalendarPage::TitleCaretIndexAt(glm::vec2 page_point) const {
  return scene_composer_.TitleCaretIndexAt(page_point);
}

std::optional<Date> CalendarPage::DayAt(glm::vec2 page_point) const {
  return scene_composer_.DayAt(page_point);
}

Date CalendarPage::NearestDay(glm::vec2 page_point) const {
  return scene_composer_.NearestDay(page_point);
}

timeline_geometry::BarGrip CalendarPage::GripAt(std::size_t entry,
                                                glm::vec2 page_point,
                                                float edge_reach) const {
  return scene_composer_.GripAt(entry, page_point, edge_reach);
}

void CalendarPage::Rebuild() {
  BuildScene("state change");
  physics_world_.Rebuild(scene_composer_.PickBoxes());
  render_surface_.ShowDrawing(scene_composer_.DrawingExtent(), page_size_);
  snapshot_topic_.Publish(scene_composer_.SceneSnapshot());
  metrics_topic_.Publish(scene_composer_.Metrics());
}

void CalendarPage::BuildScene(const char* reason) {
  render_surface_.MakeGraphicsCurrent();
  const auto started = std::chrono::steady_clock::now();
  scene_composer_.Build();
  if (decade_debug::LogEnabled()) {
    const auto elapsed = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - started);
    std::cout << "scene build #" << ++build_count_ << " (" << reason << ") "
              << elapsed.count() << " ms\n";
  }
}
