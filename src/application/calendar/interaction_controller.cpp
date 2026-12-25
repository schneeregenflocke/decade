#include "interaction_controller.hpp"

#include <glm/ext/vector_float2.hpp>
#include <iostream>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "../../common/debug_log.hpp"
#include "../../domain/hovered_element.hpp"
#include "../../domain/state_topics.hpp"
#include "../interaction_topics.hpp"
#include "graphics/pick_id.hpp"

InteractionController::InteractionController(
    domain::HoveredElementTopic& hovered_topic,
    domain::NodePathsTopic& selected_topic,
    application::EditRequestTopic& edit_requested_topic)
    : hovered_topic_(hovered_topic),
      selected_topic_(selected_topic),
      edit_requested_topic_(edit_requested_topic) {}

void InteractionController::SetPickSource(PickSource pick_source) {
  pick_source_ = std::move(pick_source);
}

void InteractionController::SetHoverSource(HoverSource hover_source) {
  hover_source_ = std::move(hover_source);
}

void InteractionController::SetPathSource(PathSource path_source) {
  path_source_ = std::move(path_source);
}

void InteractionController::ReceiveSelectedNodes(
    const std::vector<std::string>& paths) {
  selected_paths_ = paths;
}

void InteractionController::OnPointerMove(glm::vec2 page_point) {
  SetHovered(hover_source_ ? hover_source_(page_point) : std::nullopt);
}

void InteractionController::OnPointerLeave() { SetHovered(std::nullopt); }

void InteractionController::SetHovered(
    const std::optional<HoveredElement>& hovered) {
  if (hovered == hovered_) {
    return;
  }
  hovered_ = hovered;

  if (decade_debug::LogEnabled()) {
    if (hovered_.has_value()) {
      std::cout << "hover: " << hovered_->node_path;
      if (hovered_->box.has_value()) {
        std::cout << " box " << *hovered_->box;
      }
      std::cout << '\n';
    } else {
      std::cout << "hover: none\n";
    }
  }

  hovered_topic_.Publish(hovered_);
}

void InteractionController::OnPrimaryDown(glm::vec2 page_point,
                                          Gesture gesture) {
  const std::optional<std::string> path = PathAt(page_point);
  std::vector<std::string> selection;
  if (gesture == Gesture::kToggle) {
    if (!path.has_value()) {
      return;
    }
    selection = selected_paths_;
    if (std::erase(selection, *path) == 0) {
      selection.push_back(*path);
    }
  } else if (path.has_value()) {
    selection.push_back(*path);
  }
  selected_topic_.Publish(selection);
}

void InteractionController::OnDoubleClick(glm::vec2 page_point) {
  const std::optional<PickId> hit = Pick(page_point);
  if (!hit.has_value()) {
    return;
  }
  edit_requested_topic_.Publish(*hit);
}

std::optional<PickId> InteractionController::Pick(glm::vec2 page_point) const {
  if (!pick_source_) {
    return std::nullopt;
  }
  return pick_source_(page_point);
}

std::optional<std::string> InteractionController::PathAt(
    glm::vec2 page_point) const {
  const std::optional<PickId> hit = Pick(page_point);
  if (!hit.has_value() || !path_source_) {
    return std::nullopt;
  }
  return path_source_(*hit);
}
