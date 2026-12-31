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

namespace {

std::optional<HoveredElement> FirstOf(
    const std::vector<HoveredElement>& elements) {
  return elements.empty() ? std::nullopt : std::optional(elements.front());
}

}  // namespace

InteractionController::InteractionController(
    domain::HoveredElementTopic& hovered_topic,
    domain::ElementsAtPointerTopic& at_pointer_topic,
    domain::NodePathsTopic& selected_topic,
    application::EditRequestTopic& edit_requested_topic)
    : hovered_topic_(hovered_topic),
      at_pointer_topic_(at_pointer_topic),
      selected_topic_(selected_topic),
      edit_requested_topic_(edit_requested_topic) {}

void InteractionController::SetPickSource(PickSource pick_source) {
  pick_source_ = std::move(pick_source);
}

void InteractionController::SetElementSource(ElementSource element_source) {
  element_source_ = std::move(element_source);
}

void InteractionController::ReceiveSelectedNodes(
    const std::vector<std::string>& paths) {
  selected_paths_ = paths;
}

void InteractionController::OnPointerMove(glm::vec2 page_point) {
  SetElementsAtPointer(ElementsAt(page_point));
}

void InteractionController::OnPointerLeave() { SetElementsAtPointer({}); }

void InteractionController::SetElementsAtPointer(
    const std::vector<HoveredElement>& elements) {
  if (elements == at_pointer_) {
    return;
  }
  at_pointer_ = elements;
  at_pointer_topic_.Publish(at_pointer_);
  SetHovered(FirstOf(at_pointer_));
}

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

std::optional<std::string> InteractionController::OnClick(glm::vec2 page_point,
                                                          Gesture gesture) {
  const std::optional<HoveredElement> element = FirstOf(ElementsAt(page_point));
  if (!element.has_value()) {
    if (gesture == Gesture::kReplace) {
      selected_topic_.Publish({});
    }
    return std::nullopt;
  }
  const std::string& path = element->node_path;
  std::vector<std::string> selection = selected_paths_;
  const bool deselects = std::erase(selection, path) > 0;
  if (!deselects) {
    if (gesture == Gesture::kReplace) {
      selection.clear();
    }
    selection.push_back(path);
  }
  selected_topic_.Publish(selection);
  return deselects ? std::nullopt : std::optional(path);
}

bool InteractionController::OnDoubleClick(glm::vec2 page_point) {
  const std::optional<PickId> hit =
      pick_source_ ? pick_source_(page_point) : std::nullopt;
  if (!hit.has_value() || hit->kind != PickId::Kind::kTitle) {
    return false;
  }
  edit_requested_topic_.Publish(*hit);
  return true;
}

std::vector<HoveredElement> InteractionController::ElementsAt(
    glm::vec2 page_point) const {
  return element_source_ ? element_source_(page_point)
                         : std::vector<HoveredElement>{};
}
