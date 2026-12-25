#ifndef INTERACTION_CONTROLLER_HPP
#define INTERACTION_CONTROLLER_HPP

#include <cstdint>
#include <functional>
#include <glm/vec2.hpp>
#include <optional>
#include <string>
#include <vector>

#include "../../domain/hovered_element.hpp"
#include "../../domain/state_topics.hpp"
#include "../interaction_topics.hpp"
#include "graphics/pick_id.hpp"

// Application: it turns pointer input into events on the scene. The canvas
// delivers points in page space, the controller tests them through an
// injectable pick source (so it knows neither CalendarPage nor PhysicsWorld)
// and reports:
//
//   * movement     -> hover, on a real change alone; leaving the canvas ends
//                     it;
//   * click        -> selection, as node paths — the same notion of selection
//                     the scene tree and the entries table use;
//   * double click -> please edit.
//
// Dragging a bar is the DateEntryEditor's.
class InteractionController {
 public:
  using PickSource = std::function<std::optional<PickId>(glm::vec2)>;
  // Everything drawn can be hovered, more than can be picked.
  using HoverSource = std::function<std::optional<HoveredElement>(glm::vec2)>;
  using PathSource = std::function<std::optional<std::string>(PickId)>;

  // What a click does to an element not selected yet: alone it replaces the
  // selection, with Shift it joins it. On a selected element both take that one
  // out and leave the rest standing.
  enum class Gesture : std::uint8_t { kReplace, kExtend };

  InteractionController(domain::HoveredElementTopic& hovered_topic,
                        domain::NodePathsTopic& selected_topic,
                        application::EditRequestTopic& edit_requested_topic);

  void SetPickSource(PickSource pick_source);

  void SetHoverSource(HoverSource hover_source);

  // Translates a hit element into the path of its scene node.
  void SetPathSource(PathSource path_source);

  // The selection as it stands, whoever changed it last; a toggle starts from
  // it.
  void ReceiveSelectedNodes(const std::vector<std::string>& paths);

  void OnPointerMove(glm::vec2 page_point);

  void OnPointerLeave();

  [[nodiscard]] bool IsSelected(const std::string& path) const;

  // A click on nothing cancels the selection, unless it extends. The return
  // value is the element the click selected; empty where it selected none.
  std::optional<PickId> OnClick(glm::vec2 page_point, Gesture gesture);

  // The return value says whether there is a title to edit; anywhere else a
  // double click is two clicks.
  bool OnDoubleClick(glm::vec2 page_point);

 private:
  void SetHovered(const std::optional<HoveredElement>& hovered);

  [[nodiscard]] std::optional<PickId> Pick(glm::vec2 page_point) const;

  domain::HoveredElementTopic& hovered_topic_;
  domain::NodePathsTopic& selected_topic_;
  application::EditRequestTopic& edit_requested_topic_;
  PickSource pick_source_;
  HoverSource hover_source_;
  PathSource path_source_;
  std::optional<HoveredElement> hovered_;
  std::vector<std::string> selected_paths_;
};

#endif  // INTERACTION_CONTROLLER_HPP
