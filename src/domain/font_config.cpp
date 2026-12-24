#include "font_config.hpp"

#include <string>
#include <utility>

#include "typography.hpp"

const std::string& FontConfig::Family() const { return family_; }

void FontConfig::SetFamily(std::string value) { family_ = std::move(value); }

const std::string& FontConfig::StyleName() const { return style_name_; }

void FontConfig::SetStyleName(std::string value) {
  style_name_ = std::move(value);
}

int FontConfig::Weight() const { return weight_; }

void FontConfig::SetWeight(int value) { weight_ = value; }

FontSlant FontConfig::Slant() const { return slant_; }

void FontConfig::SetSlant(FontSlant value) { slant_ = value; }

float FontConfig::SizePoints() const { return size_points_; }

void FontConfig::SetSizePoints(float value) { size_points_ = value; }

float FontConfig::SizeMillimetres() const {
  return domain::MillimetresFromPoints(size_points_);
}
