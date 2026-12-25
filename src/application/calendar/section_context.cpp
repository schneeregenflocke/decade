#include "section_context.hpp"

#include <algorithm>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <string>
#include <vector>

#include "calendar_scene_nodes.hpp"
#include "graphics/font.hpp"
#include "graphics/rect.hpp"
#include "graphics/scene_graph.hpp"
#include "graphics/scene_shape_filler.hpp"

namespace calendar_sections::detail {

scene_shapes::TextChildPool TextPool(const SectionContext& ctx,
                                     const std::shared_ptr<SceneNode>& parent) {
  return {parent, ctx.font_shader, calendar_layers::kText};
}

void SetCenteredText(const SectionContext& ctx,
                     scene_shapes::TextChildPool& pool, const std::string& name,
                     const std::string& text, const glm::vec3& center,
                     float size) {
  scene_shapes::SetCenteredText(pool.Next(name).shape, text, center, size,
                                ctx.font);
}

float CommonTextSize(const SectionContext& ctx, const RectF& frame,
                     const std::vector<std::string>& labels,
                     Font::TextScale scale) {
  const auto widest =
      std::ranges::max_element(labels, {}, [&](const std::string& label) {
        return ctx.font->TextWidth(label, 1.0F);
      });
  return ctx.font->AdjustTextSize(frame, *widest, scale);
}

}  // namespace calendar_sections::detail
