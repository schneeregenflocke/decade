#ifndef FONT_CONFIG_HPP
#define FONT_CONFIG_HPP

#include <cstdint>
#include <string>

enum class FontSlant : std::uint8_t {
  kUpright,
  kItalic,
  kOblique,
};

// The font of the calendar's labels the way a user names it. Which file that is
// depends on the machine; `FontLookup` answers it. A pure domain value, no
// serialisation, no signal -> rule of zero, copyable.
class FontConfig {
 public:
  // The bounds of the OpenType and CSS scale: 400 is regular, 700 bold.
  static constexpr int kMinWeight = 1;
  static constexpr int kMaxWeight = 1000;

  FontConfig() = default;

  [[nodiscard]] const std::string& Family() const;
  void SetFamily(std::string value);

  // The cut within the family, such as "Condensed SemiBold"; empty names none.
  // It tells widths apart, which weight and slant cannot, and those two stand
  // in for it where the family has no cut of that name.
  [[nodiscard]] const std::string& StyleName() const;
  void SetStyleName(std::string value);

  [[nodiscard]] int Weight() const;
  void SetWeight(int value);

  [[nodiscard]] FontSlant Slant() const;
  void SetSlant(FontSlant value);

  [[nodiscard]] float SizePoints() const;
  void SetSizePoints(float value);

  [[nodiscard]] float SizeMillimetres() const;

  friend bool operator==(const FontConfig&, const FontConfig&) = default;

 private:
  static constexpr int kRegularWeight = 400;
  static constexpr float kDefaultSizePoints = 10.0F;

  // Not a font but a role, which every system fills with one of its own.
  std::string family_{"sans-serif"};
  std::string style_name_;
  int weight_{kRegularWeight};
  FontSlant slant_{FontSlant::kUpright};
  float size_points_{kDefaultSizePoints};
};
#endif  // FONT_CONFIG_HPP
