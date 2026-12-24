#ifndef CASTS_HPP
#define CASTS_HPP

#include <QtGui/QColor>
#include <glm/vec4.hpp>

glm::vec4 ToGlmVec4(const QColor& color);

// The colour of a ColorButton with the alpha byte of the AlphaSlider beside it.
glm::vec4 ToGlmVec4(const QColor& color, int alpha);

QColor ToQColor(const glm::vec4& color);

#endif  // CASTS_HPP
