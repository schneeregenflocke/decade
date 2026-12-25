#include "interaction_controller.hpp"

#include <algorithm>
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

bool InteractionController::IsSelected(const std::string& path) const {
  return std::ranges::contains(selected_paths_, path);
}

std::optional<PickId> InteractionController::OnClick(glm::vec2 page_point,
                                                     Gesture gesture) {
  const std::optional<PickId> hit = Pick(page_point);
  const std::optional<std::string> path =
      hit.has_value() && path_source_ ? path_source_(*hit) : std::nullopt;
  if (!path.has_value()) {
    if (gesture == Gesture::kReplace) {
      selected_topic_.Publish({});
    }
    return std::nullopt;
  }
  std::vector<std::string> selection = selected_paths_;
  const bool deselects = std::erase(selection, *path) > 0;
  if (!deselects) {
    if (gesture == Gesture::kReplace) {
      selection.clear();
    }
    selection.push_back(*path);
  }
  selected_topic_.Publish(selection);
  return deselects ? std::nullopt : hit;
}

bool InteractionController::OnDoubleClick(glm::vec2 page_point) {
  const std::optional<PickId> hit = Pick(page_point);
  if (!hit.has_value() || hit->kind != PickId::Kind::kTitle) {
    return false;
  }
  edit_requested_topic_.Publish(*hit);
  return true;
}

std::optional<PickId> InteractionController::Pick(glm::vec2 page_point) const {
  if (!pick_source_) {
    return std::nullopt;
  }
  return pick_source_(page_point);
}
