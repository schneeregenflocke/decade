#include <fontconfig/fontconfig.h>
#include <gtest/gtest.h>

#include <QtCore/QString>
#include <QtGui/QFont>
#include <memory>
#include <string>

#include "presentation/font_panel.hpp"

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
std::string InstalledBitmapFamily(FcConfig* config) {
  const OwnedPattern bitmaps(FcPatternCreate());
  FcPatternAddBool(bitmaps.get(), FC_OUTLINE, FcFalse);
  const OwnedObjects wanted(FcObjectSetCreate());
  FcObjectSetAdd(wanted.get(), FC_FAMILY);
  const OwnedFonts found(FcFontList(config, bitmaps.get(), wanted.get()));
  FcChar8* family = nullptr;
  if (!found || found->nfont == 0 ||
      FcPatternGetString(*found->fonts, FC_FAMILY, 0, &family) !=
          FcResultMatch) {
    return {};
  }
  return reinterpret_cast<const char*>(family);
}

class FontConfigForTest : public testing::Test {
 protected:
  FcConfig* config() { return config_.get(); }

 private:
  OwnedConfig config_{FcInitLoadConfigAndFonts()};
};

}  // namespace

TEST_F(FontConfigForTest, AnOutlineFontCarriesFileAndSize) {
  QFont font("sans-serif");
  font.setPointSizeF(17.0);

  const auto font_config = FontConfigFor(config(), font);

  ASSERT_TRUE(font_config.has_value()) << font_config.error();
  EXPECT_FALSE(font_config->FilePath().empty());
  EXPECT_EQ(font_config->SizePoints(), 17.0F);
}

// Regression: such a font reached the renderer, whose exception ended the
// program.
TEST_F(FontConfigForTest, ABitmapFontGetsRefused) {
  const std::string family = InstalledBitmapFamily(config());
  if (family.empty()) {
    GTEST_SKIP() << "no bitmap font installed";
  }

  const auto font_config =
      FontConfigFor(config(), QFont(QString::fromStdString(family)));

  EXPECT_FALSE(font_config.has_value());
}
