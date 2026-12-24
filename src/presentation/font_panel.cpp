#include "font_panel.hpp"

#include <QtCore/qtmetamacros.h>
#include <fontconfig/fontconfig.h>

#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtGui/QFont>
#include <QtWidgets/QFontDialog>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QWidget>
#include <expected>
#include <iostream>
#include <memory>
#include <string>

#include "../common/debug_log.hpp"
#include "../domain/font_config.hpp"
#include "make_owned.hpp"

namespace {

struct FcPatternDeleter {
  void operator()(FcPattern* pattern) const { FcPatternDestroy(pattern); }
};
using OwnedPattern = std::unique_ptr<FcPattern, FcPatternDeleter>;

// Qt counts its weights in the OpenType and CSS scale (Thin 100 … Black 900,
// and any number in between), fontconfig in its own uneven 0…215 one
// (fontconfig.h, FC_WEIGHT_*). fontconfig converts between them itself, and
// interpolates — which a table of the named steps could not.
//
// Source: FcWeightFromOpenTypeDouble
// (https://man.archlinux.org/man/FcWeightFromOpenTypeDouble.3)
double FcWeightFromQtWeight(QFont::Weight weight) {
  const double fc_weight =
      FcWeightFromOpenTypeDouble(static_cast<double>(weight));

  if (decade_debug::LogEnabled()) {
    std::cout << "FcWeightFromQtWeight: " << static_cast<int>(weight)
              << " to: " << fc_weight << '\n';
  }

  return fc_weight;
}

// Qt knows three styles, fontconfig the same three slants — the mapping is
// one to one.
int FcSlantFromQtStyle(QFont::Style style) {
  switch (style) {
    case QFont::StyleItalic:
      return FC_SLANT_ITALIC;
    case QFont::StyleOblique:
      return FC_SLANT_OBLIQUE;
    case QFont::StyleNormal:
      break;
  }
  return FC_SLANT_ROMAN;
}

OwnedPattern PatternOf(const QFont& font) {
  OwnedPattern pattern(FcPatternCreate());
  if (!pattern) {
    return pattern;
  }
  const std::string family = font.family().toStdString();
  FcPatternAddString(pattern.get(), FC_FAMILY,
                     reinterpret_cast<const FcChar8*>(family.c_str()));

  // FC_SIZE is a double according to fontconfig.h (the point size); an
  // integer here would be a type break that fontconfig matches worse in
  // silence. For scalable fonts the size chooses no other file anyway — it
  // stands in the pattern so that size-specific cuts (bitmap fonts, optical
  // grades) resolve correctly.
  FcPatternAddDouble(pattern.get(), FC_SIZE, font.pointSizeF());

  // As a double, so an interpolated value survives instead of being cut
  // back onto a step.
  FcPatternAddDouble(pattern.get(), FC_WEIGHT,
                     FcWeightFromQtWeight(font.weight()));
  FcPatternAddInteger(pattern.get(), FC_SLANT,
                      FcSlantFromQtStyle(font.style()));
  return pattern;
}

}  // namespace

std::expected<FontConfig, std::string> FontConfigFor(FcConfig* config,
                                                     const QFont& font) {
  const OwnedPattern pattern = PatternOf(font);
  if (!pattern) {
    return std::unexpected("FcPatternCreate failed");
  }

  // The mandatory prelude to FcFontMatch: FcConfigSubstitute applies the
  // rules of the system configuration (aliases such as "sans-serif"),
  // FcDefaultSubstitute fills in the underspecified and converts the point
  // size into a pixel size. Without both, fontconfig matches wrongly
  // according to the manual. https://man.archlinux.org/man/FcFontMatch.3.en
  FcConfigSubstitute(config, pattern.get(), FcMatchPattern);
  FcDefaultSubstitute(pattern.get());

  FcResult match_result = FcResultNoMatch;
  const OwnedPattern match(FcFontMatch(config, pattern.get(), &match_result));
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
    return std::unexpected(font.family().toStdString() +
                           " holds bitmaps; the calendar needs outlines.");
  }
  int face_index = 0;
  FcPatternGetInteger(match.get(), FC_INDEX, 0, &face_index);

  FontConfig font_config;
  font_config.SetFilePath(reinterpret_cast<const char*>(file_path));
  font_config.SetFaceIndex(face_index);
  font_config.SetSizePoints(static_cast<float>(font.pointSizeF()));
  if (decade_debug::LogEnabled()) {
    std::cout << "font: " << font.family().toStdString() << " "
              << font.pointSizeF() << " pt, face " << face_index << " of "
              << font_config.FilePath() << '\n';
  }
  return font_config;
}

FontPanel::FontPanel(QWidget* parent)
    : QWidget(parent), fc_config_(FcInitLoadConfigAndFonts()) {
  constexpr int kBorderPx = 5;

  font_button_ = MakeOwned<QPushButton>(this);
  auto* horizontal_layout = MakeOwned<QHBoxLayout>();
  horizontal_layout->setContentsMargins(kBorderPx, kBorderPx, kBorderPx,
                                        kBorderPx);
  horizontal_layout->addWidget(font_button_);
  setLayout(horizontal_layout);

  auto font_config = FontConfigFor(fc_config_.get(), font_);
  if (!font_config) {
    // The desktop may run on a font the calendar cannot draw with.
    std::cerr << font_config.error() << '\n';
    font_.setFamily("sans-serif");
    font_config = FontConfigFor(fc_config_.get(), font_);
  }
  if (font_config) {
    font_config_ = *font_config;
  }

  RefreshButtonLabel();
  connect(font_button_.data(), &QPushButton::clicked, this,
          [this] { ChooseFont(); });
}

const FontConfig& FontPanel::GetFontConfig() const { return font_config_; }

void FontPanel::ChooseFont() {
  bool accepted = false;
  const QFont chosen =
      QFontDialog::getFont(&accepted, font_, this, "Choose Font");
  if (!accepted) {
    return;
  }
  const auto font_config = FontConfigFor(fc_config_.get(), chosen);
  if (!font_config) {
    QMessageBox::warning(this, "Choose Font",
                         QString::fromStdString(font_config.error()));
    return;
  }
  font_ = chosen;
  font_config_ = *font_config;
  RefreshButtonLabel();
  emit FontConfigChosen(font_config_);
}

void FontPanel::RefreshButtonLabel() {
  font_button_->setText(
      QString("%1 %2").arg(font_.family()).arg(font_.pointSizeF()));
}
