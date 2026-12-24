#ifndef FONT_PANEL_HPP
#define FONT_PANEL_HPP

#include <fontconfig/fontconfig.h>

#include <QtCore/QPointer>
#include <QtGui/QFont>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QWidget>
#include <expected>
#include <memory>
#include <string>

#include "../domain/font_config.hpp"

// The font fontconfig resolves `font` to. The error, display-ready: why the
// calendar cannot draw with it.
[[nodiscard]] std::expected<FontConfig, std::string> FontConfigFor(
    FcConfig* config, const QFont& font);

// Chooses the application-wide font. Qt describes a font through family, size,
// weight and slant; the GL renderer, by contrast, needs a font file —
// fontconfig does the translation between them.
//
// Both get passed on: file and face (what to render with) and the point size
// (how large to render). The size is a pure domain number: Font always rasters
// at kFontPixelHeight and scales the em-normalised metrics, so the font file
// does not hang on it.
//
// Sources:
// - QFont (https://doc.qt.io/qt-6/qfont.html) — family(), pointSizeF(),
//   weight(), style() as the inputs of the mapping.
// - fontconfig font properties
//   (https://fontconfig.pages.freedesktop.org/fontconfig/fontconfig-user.html)
//   — names and types of FC_FAMILY, FC_WEIGHT, FC_SLANT, FC_SIZE.
class FontPanel : public QWidget {
  Q_OBJECT

 public:
  explicit FontPanel(QWidget* parent);

  [[nodiscard]] const FontConfig& GetFontConfig() const;

 signals:
  // The font the user picked. It has no store, so the binder puts it onto the
  // topic itself.
  void FontConfigChosen(const FontConfig& font_config);

 private:
  // Owns the fontconfig configuration for this panel's lifetime. Loading it
  // once (instead of FcInitLoadConfigAndFonts()/FcFini() on every font change)
  // avoids repeated, expensive global re-initialisation of fontconfig. RAII
  // keeps the class at Rule of Zero.
  struct FcConfigDeleter {
    void operator()(FcConfig* config) const { FcConfigDestroy(config); }
  };

  // Qt carries no inline font picker, only the modal dialogue — so the button
  // shows the current font and opens it.
  void ChooseFont();

  void RefreshButtonLabel();

  std::unique_ptr<FcConfig, FcConfigDeleter> fc_config_;
  QPointer<QPushButton> font_button_;
  QFont font_;
  FontConfig font_config_;
};
#endif  // FONT_PANEL_HPP
