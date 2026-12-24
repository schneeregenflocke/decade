#include "font_panel.hpp"

#include <QtCore/qtmetamacros.h>
#include <fontconfig/fontconfig.h>

#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtGui/QFont>
#include <QtWidgets/QFontDialog>
#include <QtWidgets/QHBoxLayout>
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

// The file fontconfig resolves `font` to. The error: why there is none.
std::expected<std::string, std::string> FontFilePath(FcConfig* config,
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
  return std::string(reinterpret_cast<const char*>(file_path));
}

}  // namespace

FontPanel::FontPanel(QWidget* parent)
    : QWidget(parent), fc_config_(FcInitLoadConfigAndFonts()) {
  constexpr int kBorderPx = 5;

  font_button_ = MakeOwned<QPushButton>(this);
  auto* horizontal_layout = MakeOwned<QHBoxLayout>();
  horizontal_layout->setContentsMargins(kBorderPx, kBorderPx, kBorderPx,
                                        kBorderPx);
  horizontal_layout->addWidget(font_button_);
  setLayout(horizontal_layout);

  RefreshButtonLabel();
  connect(font_button_.data(), &QPushButton::clicked, this,
          [this] { ChooseFont(); });

  ProcessFontData();
}

const FontConfig& FontPanel::GetFontConfig() const { return font_config_; }

void FontPanel::ProcessFontData() {
  const double point_size = font_.pointSizeF();

  if (decade_debug::LogEnabled()) {
    std::cout << "face_name: " << font_.family().toStdString()
              << "\tpoint_size: " << point_size
              << "\tfont_style: " << static_cast<int>(font_.style())
              << "\t font_weight: " << static_cast<int>(font_.weight()) << '\n';
  }

  const auto file_path = FontFilePath(fc_config_.get(), font_);
  if (!file_path) {
    std::cerr << "ProcessFontData: " << file_path.error() << '\n';
    return;
  }

  font_config_.SetFilePath(*file_path);
  font_config_.SetSizePoints(static_cast<float>(point_size));
  if (decade_debug::LogEnabled()) {
    std::cout << "font_filepath: " << font_config_.FilePath() << '\n';
  }
}

void FontPanel::ChooseFont() {
  bool accepted = false;
  const QFont chosen =
      QFontDialog::getFont(&accepted, font_, this, "Choose Font");
  if (!accepted) {
    return;
  }
  font_ = chosen;
  RefreshButtonLabel();
  ProcessFontData();
  emit FontConfigChosen(font_config_);
}

void FontPanel::RefreshButtonLabel() {
  font_button_->setText(
      QString("%1 %2").arg(font_.family()).arg(font_.pointSizeF()));
}
