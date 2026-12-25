#include "scene_highlighter.hpp"

#include <algorithm>
#include <cstddef>
#include <glm/common.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "../../domain/hovered_element.hpp"
#include "../../domain/scene_snapshot.hpp"
#include "graphics/drawable.hpp"
#include "graphics/pick_id.hpp"
#include "graphics/rect.hpp"
#include "graphics/scene.hpp"
#include "graphics/scene_graph.hpp"
#include "graphics/shape_node.hpp"
#include "graphics/shapes.hpp"
#include "scene_snapshot_builder.hpp"

SceneHighlighter::SceneHighlighter(
    const Scene& scene, const ShapeNode<BoxesShape>& selection_overlay,
    const ShapeNode<BoxesShape>& hover_overlay,
    const ShapeNode<BoxesShape>& title_area_node)
    : scene_(scene),
      selection_overlay_(selection_overlay),
      hover_overlay_(hover_overlay),
      title_area_node_(title_area_node) {}

void SceneHighlighter::Refresh(
    std::vector<std::shared_ptr<SceneNode>> entry_nodes) {
  entry_nodes_ = std::move(entry_nodes);
  ApplyOverlays();
}

void SceneHighlighter::SetHovered(
    const std::optional<HoveredElement>& hovered) {
  if (hovered == hovered_) {
    return;
  }
  hovered_ = hovered;
  ApplyOverlays();
}

std::shared_ptr<SceneNode> SceneHighlighter::NodeFor(
    const PickId& picked) const {
  switch (picked.kind) {
    case PickId::Kind::kBar:
      return picked.index < entry_nodes_.size() ? entry_nodes_[picked.index]
                                                : nullptr;
    case PickId::Kind::kTitle:
      return title_area_node_.Node();
  }
  return nullptr;
}

std::optional<std::size_t> SceneHighlighter::EntryAt(
    const std::string& path) const {
  const auto placed = Resolve(path);
  if (!placed.has_value()) {
    return std::nullopt;
  }
  const auto found = std::ranges::find(
      entry_nodes_, placed->node,
      [](const std::shared_ptr<SceneNode>& node) { return node.get(); });
  if (found == entry_nodes_.end()) {
    return std::nullopt;
  }
  return static_cast<std::size_t>(found - entry_nodes_.begin());
}

void SceneHighlighter::SetSelectedNodes(const std::vector<std::string>& paths) {
  selected_paths_ = paths;
  ApplyOverlays();
}

void SceneHighlighter::SetVisible(bool visible) {
  visible_ = visible;
  ApplyOverlays();
}

void SceneHighlighter::ApplyOverlays() {
  std::vector<Coverage> selected;
  for (const std::string& path : selected_paths_) {
    if (const auto placed = Resolve(path); placed.has_value()) {
      AppendCoverage(*placed, selected);
    }
  }
  std::vector<Coverage> hovered;
  if (const auto placed =
          hovered_ ? Resolve(hovered_->node_path) : std::nullopt) {
    if (hovered_->box.has_value()) {
      AppendBox(*placed, *hovered_->box, hovered);
    } else {
      AppendCoverage(*placed, hovered);
    }
  }
  std::erase_if(hovered, [&](const Coverage& covered) {
    return std::ranges::contains(selected, covered.node, &Coverage::node);
  });

  Cover(selection_overlay_, selected, AccentColors(kSelectionLook));
  Cover(hover_overlay_, hovered, AccentColors(kHoverLook));
}

void SceneHighlighter::Cover(const ShapeNode<BoxesShape>& overlay,
                             const std::vector<Coverage>& coverage,
                             const OverlayColors& colors) const {
  constexpr float kOutlineWidth = 0.3F;
  BoxesShape& shape = overlay.Shape();
  if (coverage.empty() || !visible_) {
    shape.Hide();
    return;
  }
  std::vector<RectF> boxes;
  boxes.reserve(coverage.size());
  for (const Coverage& covered : coverage) {
    boxes.push_back(covered.box);
  }
  shape.SetShape(boxes, kOutlineWidth);
  shape.SetColors(colors.outline, colors.fill);
}

SceneHighlighter::OverlayColors SceneHighlighter::AccentColors(
    const Look& look) {
  constexpr glm::vec3 kAccent(1.0F, 0.67F, 0.0F);
  constexpr glm::vec3 kWhite(1.0F);
  const glm::vec3 color = glm::mix(kAccent, kWhite, look.lightening);
  return {
      .outline = glm::vec4(color, look.outline_alpha),
      .fill = glm::vec4(color, look.fill_alpha),
  };
}

std::optional<SceneHighlighter::PlacedNode> SceneHighlighter::Resolve(
    const std::string& path) const {
  std::vector<std::string> segments;
  std::size_t start = 0;
  while (start <= path.size()) {
    const std::size_t slash = path.find('/', start);
    const std::size_t end = (slash == std::string::npos) ? path.size() : slash;
    segments.push_back(path.substr(start, end - start));
    if (slash == std::string::npos) {
      break;
    }
    start = slash + 1;
  }
  if (segments.empty() || scene_.Root().GetNodeName() != segments.front()) {
    return std::nullopt;
  }

  const SceneNode* node = &scene_.Root();
  glm::mat4 parent_world(1.0F);
  for (std::size_t index = 1; index < segments.size(); ++index) {
    parent_world = parent_world * node->GetModelMatrix();
    const SceneNode* next = nullptr;
    for (const auto& child : node->GetChildren()) {
      if (child->GetNodeName() == segments[index]) {
        next = child.get();
        break;
      }
    }
    if (next == nullptr) {
      return std::nullopt;
    }
    node = next;
  }
  return PlacedNode{.node = node, .parent_world = parent_world};
}

void SceneHighlighter::AppendCoverage(const PlacedNode& placed,
                                      std::vector<Coverage>& coverage) {
  std::vector<PlacedNode> stack{placed};
  while (!stack.empty()) {
    const PlacedNode current = stack.back();
    stack.pop_back();
    if (current.node->GetShape() != nullptr) {
      if (const auto bounds = current.node->WorldBounds(current.parent_world);
          bounds.has_value()) {
        coverage.push_back({.node = current.node, .box = *bounds});
      }
      continue;
    }
    const glm::mat4 world =
        current.parent_world * current.node->GetModelMatrix();
    for (const auto& child : current.node->GetChildren()) {
      stack.push_back({.node = child.get(), .parent_world = world});
    }
  }
}

void SceneHighlighter::AppendBox(const PlacedNode& placed, std::size_t box,
                                 std::vector<Coverage>& coverage) {
  const Drawable* shape = placed.node->GetShape();
  if (shape == nullptr || box >= shape->Boxes().size()) {
    return;
  }
  const SnapshotBounds bounds = ToWorldBounds(
      shape->Boxes()[box], placed.parent_world * placed.node->GetModelMatrix());
  coverage.push_back({
      .node = placed.node,
      .box = RectF(bounds.left, bounds.right, bounds.bottom, bounds.top),
  });
}
