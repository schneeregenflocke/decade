#ifndef HOVERED_ELEMENT_HPP
#define HOVERED_ELEMENT_HPP

#include <cstddef>
#include <optional>
#include <string>

// What the pointer stands over: a scene node by its path, and where one node
// draws many boxes, the one of them. Without a box the node counts whole, its
// members included.
struct HoveredElement {
  std::string node_path;
  std::optional<std::size_t> box;

  friend bool operator==(const HoveredElement&,
                         const HoveredElement&) = default;
};

#endif  // HOVERED_ELEMENT_HPP
