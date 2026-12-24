#ifndef FONT_LOOKUP_HPP
#define FONT_LOOKUP_HPP

#include <fontconfig/fontconfig.h>

#include <expected>
#include <memory>
#include <string>

#include "../domain/font_config.hpp"

// Where a font lies on this machine.
struct FontFile {
  std::string path;
  // One file may hold several faces: a collection its members, a variable font
  // its named styles.
  int face_index{0};
  // The family asked for, or the closest one the machine has.
  std::string family;

  friend bool operator==(const FontFile&, const FontFile&) = default;
};

// Finds the file of a font. The user names a font by its family; the renderer
// needs a file, and fontconfig does the translation between them.
//
// Source: fontconfig font properties
// (https://fontconfig.pages.freedesktop.org/fontconfig/fontconfig-user.html) —
// names and types of FC_FAMILY, FC_STYLE, FC_WEIGHT, FC_SLANT, FC_SIZE.
class FontLookup {
 public:
  FontLookup();

  // The error, display-ready: why the calendar cannot draw with the font.
  [[nodiscard]] std::expected<FontFile, std::string> FileOf(
      const FontConfig& font_config) const;

 private:
  struct FcConfigDeleter {
    void operator()(FcConfig* config) const { FcConfigDestroy(config); }
  };

  // Loaded once: reading the system's fonts is expensive.
  std::unique_ptr<FcConfig, FcConfigDeleter> fc_config_;
};
#endif  // FONT_LOOKUP_HPP
