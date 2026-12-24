#include <fontconfig/fontconfig.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cctype>
#include <memory>
#include <string>
#include <utility>

#include "domain/font_config.hpp"
#include "infrastructure/font_lookup.hpp"

namespace {

template <auto Destroy>
struct Destroyer {
  template <typename Object>
  void operator()(Object* object) const {
    Destroy(object);
  }
};
using OwnedConfig = std::unique_ptr<FcConfig, Destroyer<&FcConfigDestroy>>;
using OwnedPattern = std::unique_ptr<FcPattern, Destroyer<&FcPatternDestroy>>;
using OwnedObjects =
    std::unique_ptr<FcObjectSet, Destroyer<&FcObjectSetDestroy>>;
using OwnedFonts = std::unique_ptr<FcFontSet, Destroyer<&FcFontSetDestroy>>;

struct InstalledFont {
  std::string family;
  std::string style_name;
  std::string path;
};

std::string TextOf(const FcPattern& font, const char* object) {
  FcChar8* text = nullptr;
  return FcPatternGetString(&font, object, 0, &text) == FcResultMatch
             ? reinterpret_cast<const char*>(text)
             : std::string();
}

// Which fonts there are depends on the machine; an empty family means none.
InstalledFont FirstInstalled(OwnedPattern wanted) {
  const OwnedConfig config(FcInitLoadConfigAndFonts());
  const OwnedObjects objects(FcObjectSetCreate());
  for (const char* object : {FC_FAMILY, FC_STYLE, FC_FILE}) {
    FcObjectSetAdd(objects.get(), object);
  }
  const OwnedFonts found(FcFontList(config.get(), wanted.get(), objects.get()));
  if (!found || found->nfont == 0) {
    return {};
  }
  const FcPattern& font = **found->fonts;
  return {
      .family = TextOf(font, FC_FAMILY),
      .style_name = TextOf(font, FC_STYLE),
      .path = TextOf(font, FC_FILE),
  };
}

FontConfig FontNamed(const std::string& family) {
  FontConfig font_config;
  font_config.SetFamily(family);
  return font_config;
}

}  // namespace

TEST(FontLookupTest, TheDefaultFontHasAFile) {
  const auto font_file = FontLookup().FileOf(FontConfig());

  ASSERT_TRUE(font_file.has_value()) << font_file.error();
  EXPECT_FALSE(font_file->path.empty());
  EXPECT_FALSE(font_file->family.empty());
}

TEST(FontLookupTest, AMissingFamilyGetsTheClosestOne) {
  const std::string missing = "No Such Family";

  const auto font_file = FontLookup().FileOf(FontNamed(missing));

  ASSERT_TRUE(font_file.has_value()) << font_file.error();
  EXPECT_NE(font_file->family, missing);
}

TEST(FontLookupTest, AnInstalledFamilyAnswersToItsNameInAnyCase) {
  const FontLookup lookup;
  const auto installed = lookup.FileOf(FontConfig());
  ASSERT_TRUE(installed.has_value()) << installed.error();
  std::string shouted = installed->family;
  std::ranges::transform(shouted, shouted.begin(), [](char letter) {
    return static_cast<char>(std::toupper(static_cast<unsigned char>(letter)));
  });

  const auto font_file = lookup.FileOf(FontNamed(shouted));

  ASSERT_TRUE(font_file.has_value()) << font_file.error();
  EXPECT_EQ(font_file->family, shouted);
}

// Regression: such a font reached the renderer, whose exception ended the
// program.
TEST(FontLookupTest, ABitmapFontGetsRefused) {
  OwnedPattern bitmaps(FcPatternCreate());
  FcPatternAddBool(bitmaps.get(), FC_OUTLINE, FcFalse);
  const InstalledFont bitmap = FirstInstalled(std::move(bitmaps));
  if (bitmap.family.empty()) {
    GTEST_SKIP() << "no bitmap font installed";
  }

  EXPECT_FALSE(FontLookup().FileOf(FontNamed(bitmap.family)).has_value());
}

// Regression: weight and slant alone led to the cut of normal width.
TEST(FontLookupTest, TheStyleNameFindsANarrowCut) {
  OwnedPattern narrow_cuts(FcPatternCreate());
  FcPatternAddInteger(narrow_cuts.get(), FC_WIDTH, FC_WIDTH_CONDENSED);
  FcPatternAddInteger(narrow_cuts.get(), FC_WEIGHT, FC_WEIGHT_REGULAR);
  FcPatternAddInteger(narrow_cuts.get(), FC_SLANT, FC_SLANT_ROMAN);
  FcPatternAddBool(narrow_cuts.get(), FC_VARIABLE, FcFalse);
  const InstalledFont narrow = FirstInstalled(std::move(narrow_cuts));
  if (narrow.family.empty()) {
    GTEST_SKIP() << "no condensed font installed";
  }
  FontConfig font_config = FontNamed(narrow.family);
  font_config.SetStyleName(narrow.style_name);

  const auto font_file = FontLookup().FileOf(font_config);

  ASSERT_TRUE(font_file.has_value()) << font_file.error();
  EXPECT_EQ(font_file->path, narrow.path);
}
