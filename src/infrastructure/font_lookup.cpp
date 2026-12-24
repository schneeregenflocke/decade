#include "font_lookup.hpp"

#include <fontconfig/fontconfig.h>

#include <expected>
#include <iostream>
#include <memory>
#include <string>

#include "../common/debug_log.hpp"
#include "../domain/font_config.hpp"

namespace {

struct FcPatternDeleter {
  void operator()(FcPattern* pattern) const { FcPatternDestroy(pattern); }
};
using OwnedPattern = std::unique_ptr<FcPattern, FcPatternDeleter>;

int FcSlantOf(FontSlant slant) {
  switch (slant) {
    case FontSlant::kItalic:
      return FC_SLANT_ITALIC;
    case FontSlant::kOblique:
      return FC_SLANT_OBLIQUE;
    case FontSlant::kUpright:
      break;
  }
  return FC_SLANT_ROMAN;
}

const FcChar8* FcTextOf(const std::string& text) {
  return reinterpret_cast<const FcChar8*>(text.c_str());
}

OwnedPattern PatternOf(const FontConfig& font_config) {
  OwnedPattern pattern(FcPatternCreate());
  if (!pattern) {
    return pattern;
  }
  FcPatternAddString(pattern.get(), FC_FAMILY, FcTextOf(font_config.Family()));
  if (!font_config.StyleName().empty()) {
    FcPatternAddString(pattern.get(), FC_STYLE,
                       FcTextOf(font_config.StyleName()));
  }

  // FC_SIZE is a double according to fontconfig.h (the point size); an
  // integer here would be a type break that fontconfig matches worse in
  // silence. For scalable fonts the size chooses no other file anyway — it
  // stands in the pattern so that size-specific cuts (bitmap fonts, optical
  // grades) resolve correctly.
  FcPatternAddDouble(pattern.get(), FC_SIZE,
                     static_cast<double>(font_config.SizePoints()));

  // fontconfig counts its weights in an uneven 0…215 scale of its own and
  // converts them itself, interpolating between the named steps; as a double,
  // so an interpolated value survives.
  // https://man.archlinux.org/man/FcWeightFromOpenTypeDouble.3
  FcPatternAddDouble(
      pattern.get(), FC_WEIGHT,
      FcWeightFromOpenTypeDouble(static_cast<double>(font_config.Weight())));
  FcPatternAddInteger(pattern.get(), FC_SLANT, FcSlantOf(font_config.Slant()));
  return pattern;
}

// A face carries its family under several names: in several languages, or with
// the style as a part of it. The one asked for goes first.
std::string FamilyOf(const FcPattern& match, const std::string& asked_for) {
  std::string family;
  FcChar8* name = nullptr;
  for (int index = 0;
       FcPatternGetString(&match, FC_FAMILY, index, &name) == FcResultMatch;
       ++index) {
    if (FcStrCmpIgnoreCase(name, FcTextOf(asked_for)) == 0) {
      return asked_for;
    }
    if (family.empty()) {
      family = reinterpret_cast<const char*>(name);
    }
  }
  return family;
}

}  // namespace

FontLookup::FontLookup() : fc_config_(FcInitLoadConfigAndFonts()) {}

std::expected<FontFile, std::string> FontLookup::FileOf(
    const FontConfig& font_config) const {
  const OwnedPattern pattern = PatternOf(font_config);
  if (!pattern) {
    return std::unexpected("FcPatternCreate failed");
  }

  // The mandatory prelude to FcFontMatch: FcConfigSubstitute applies the
  // rules of the system configuration (aliases such as "sans-serif"),
  // FcDefaultSubstitute fills in the underspecified and converts the point
  // size into a pixel size. Without both, fontconfig matches wrongly
  // according to the manual. https://man.archlinux.org/man/FcFontMatch.3.en
  FcConfigSubstitute(fc_config_.get(), pattern.get(), FcMatchPattern);
  FcDefaultSubstitute(pattern.get());

  FcResult match_result = FcResultNoMatch;
  const OwnedPattern match(
      FcFontMatch(fc_config_.get(), pattern.get(), &match_result));
  if (!match) {
    return std::unexpected("no matching font found");
  }

  // The path belongs to the pattern.
  // https://fontconfig.pages.freedesktop.org/fontconfig/fontconfig-devel/fcpatternget.html
  FcChar8* file_path = nullptr;
  if (FcPatternGetString(match.get(), FC_FILE, 0, &file_path) !=
          FcResultMatch ||
      file_path == nullptr) {
    return std::unexpected("matched font has no file path");
  }
  // Glyphs get rastered far larger than any bitmap font holds them.
  FcBool has_outlines = FcTrue;
  FcPatternGetBool(match.get(), FC_OUTLINE, 0, &has_outlines);
  if (has_outlines == FcFalse) {
    return std::unexpected(font_config.Family() +
                           " holds bitmaps; the calendar needs outlines.");
  }

  FontFile font_file{
      .path = reinterpret_cast<const char*>(file_path),
      .family = FamilyOf(*match, font_config.Family()),
  };
  FcPatternGetInteger(match.get(), FC_INDEX, 0, &font_file.face_index);
  if (decade_debug::LogEnabled()) {
    std::cout << "font: " << font_config.Family() << " "
              << font_config.SizePoints() << " pt, face "
              << font_file.face_index << " of " << font_file.path << '\n';
  }
  return font_file;
}
