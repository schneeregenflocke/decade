#ifndef SCENE_HIGHLIGHTER_HPP
#define SCENE_HIGHLIGHTER_HPP

#include <cstddef>
#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "../../domain/hovered_element.hpp"
#include "graphics/pick_id.hpp"
#include "graphics/rect.hpp"
#include "graphics/scene.hpp"
#include "graphics/scene_graph.hpp"
#include "graphics/shape_node.hpp"
#include "graphics/shapes.hpp"

// Application/Infrastructure bridge: the interactive highlighting of the
// calendar scene, kept apart from the construction concern
// (CalendarSceneComposer / section builders). It owns the two transient
// highlights:
//
//   * the hovered element: a node, or one box of it; and
//   * the selected nodes.
//
// Translucent boxes cover both, in one hue: the hover is the lighter and more
// transparent of the two. What is both looks selected.
//
// Both are applied without a scene rebuild. The coordinator calls Refresh()
// once per rebuild to hand over the freshly built entry nodes and re-apply the
// persisted highlights to the new geometry.
class SceneHighlighter {
 public:
  SceneHighlighter(const Scene& scene,
                   const ShapeNode<BoxesShape>& selection_overlay,
                   const ShapeNode<BoxesShape>& hover_overlay,
                   const ShapeNode<BoxesShape>& title_area_node);

  // Adopts the entry nodes from the latest rebuild, indexed like the entries,
  // and re-applies the persisted hover and selection highlights.
  void Refresh(std::vector<std::shared_ptr<SceneNode>> entry_nodes);

  // Covers the hovered element with the overlay — no scene rebuild. A null
  // value clears it.
  void SetHovered(const std::optional<HoveredElement>& hovered);

  // The scene node a hit element means — empty when its index points into the
  // void after a rebuild. The highlighter keeps the nodes anyway, so nobody has
  // to hold them a second time.
  [[nodiscard]] std::shared_ptr<SceneNode> NodeFor(const PickId& picked) const;

  // The date entry whose node `path` names; empty for any other node.
  [[nodiscard]] std::optional<std::size_t> EntryAt(
      const std::string& path) const;

  // Covers the nodes the paths identify with the overlay — no rebuild. A path
  // that resolves to nothing covers nothing.
  void SetSelectedNodes(const std::vector<std::string>& paths);

  // Takes both highlights off the scene or puts them back on, whatever is
  // hovered and selected. They start out visible.
  void SetVisible(bool visible);

 private:
  // A node the scene holds, with the world transform of its parent.
  struct PlacedNode {
    const SceneNode* node;
    glm::mat4 parent_world;
  };

  // A drawing node and the page-space box to cover: around its subtree, or
  // one of its own.
  struct Coverage {
    const SceneNode* node{nullptr};
    RectF box;
  };

  struct OverlayColors {
    glm::vec4 outline;
    glm::vec4 fill;
  };

  void ApplyOverlays();

  void Cover(const ShapeNode<BoxesShape>& overlay,
             const std::vector<Coverage>& coverage,
             const OverlayColors& colors) const;

  // How far the accent gets mixed with white, which keeps its hue, and how
  // opaque it is.
  struct Look {
    float lightening;
    float outline_alpha;
    float fill_alpha;
  };

  static constexpr Look kSelectionLook{
      .lightening = 0.0F,
      .outline_alpha = 1.0F,
      .fill_alpha = 0.55F,
  };
  static constexpr Look kHoverLook{
      .lightening = 0.25F,
      .outline_alpha = 0.7F,
      .fill_alpha = 0.35F,
  };

  [[nodiscard]] static OverlayColors AccentColors(const Look& look);

  // Resolves a "root/.../name" path; empty when a segment does not resolve.
  [[nodiscard]] std::optional<PlacedNode> Resolve(
      const std::string& path) const;

  // What to cover to highlight a node. A drawing node gets one box around its
  // subtree; a group dissolves into its members, so an entry
  // whose bar breaks across rows shows its pieces rather than one box spanning
  // the rows between them.
  static void AppendCoverage(const PlacedNode& placed,
                             std::vector<Coverage>& coverage);

  // The one box of a drawing node; nothing once a rebuild has left it fewer.
  static void AppendBox(const PlacedNode& placed, std::size_t box,
                        std::vector<Coverage>& coverage);

  // Borrowed (non-owning) collaborators, owned by CalendarPage / the builder.
  const Scene& scene_;
  const ShapeNode<BoxesShape>& selection_overlay_;
  const ShapeNode<BoxesShape>& hover_overlay_;
  const ShapeNode<BoxesShape>& title_area_node_;

  std::vector<std::shared_ptr<SceneNode>> entry_nodes_;
  std::optional<HoveredElement> hovered_;
  // Paths of the selected nodes ("root/.../name"); they persist across
  // rebuilds so the overlay is re-applied to the fresh geometry.
  std::vector<std::string> selected_paths_;
  bool visible_{true};
};

#endif  // SCENE_HIGHLIGHTER_HPP
