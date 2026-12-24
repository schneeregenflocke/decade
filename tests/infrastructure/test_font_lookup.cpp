#include <fontconfig/fontconfig.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cctype>
#include <memory>
#include <string>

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

// Which fonts there are depends on the machine; an empty name means none.
std::string InstalledBitmapFamily() {
  const OwnedConfig config(FcInitLoadConfigAndFonts());
  const OwnedPattern bitmaps(FcPatternCreate());
  FcPatternAddBool(bitmaps.get(), FC_OUTLINE, FcFalse);
  const OwnedObjects wanted(FcObjectSetCreate());
  FcObjectSetAdd(wanted.get(), FC_FAMILY);
  const OwnedFonts found(FcFontList(config.get(), bitmaps.get(), wanted.get()));
  FcChar8* family = nullptr;
  if (!found || found->nfont == 0 ||
      FcPatternGetString(*found->fonts, FC_FAMILY, 0, &family) !=
          FcResultMatch) {
    return {};
  }
  return reinterpret_cast<const char*>(family);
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
  const std::string family = InstalledBitmapFamily();
  if (family.empty()) {
    GTEST_SKIP() << "no bitmap font installed";
  }

  EXPECT_FALSE(FontLookup().FileOf(FontNamed(family)).has_value());
}
