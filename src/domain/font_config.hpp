#ifndef FONT_CONFIG_HPP
#define FONT_CONFIG_HPP

#include <string>

// The application-wide chosen font: the file, which of its faces, and the size
// in points. A pure domain value, no serialisation, no signal -> rule of zero,
// copyable.
class FontConfig {
 public:
  FontConfig() = default;

  [[nodiscard]] const std::string& FilePath() const;
  void SetFilePath(std::string value);

  // One file may hold several faces: a collection its members, a variable font
  // its named styles.
  [[nodiscard]] int FaceIndex() const;
  void SetFaceIndex(int value);

  [[nodiscard]] float SizePoints() const;
  void SetSizePoints(float value);

  [[nodiscard]] float SizeMillimetres() const;

 private:
  static constexpr float kDefaultSizePoints = 10.0F;

  std::string file_path_;
  int face_index_{0};
  float size_points_{kDefaultSizePoints};
};
#endif  // FONT_CONFIG_HPP
