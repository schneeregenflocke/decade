#ifndef FONT_PANEL_HPP
#define FONT_PANEL_HPP

#include <QtCore/QPointer>
#include <QtGui/QFont>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QWidget>
#include <expected>
#include <functional>
#include <string>

#include "../domain/font_config.hpp"

// The two directions between the font of the calendar and the one Qt's dialogue
// speaks of.
[[nodiscard]] FontConfig FontConfigFrom(const QFont& font);
[[nodiscard]] QFont QFontFrom(const FontConfig& font_config);

// Chooses the font of the calendar's labels.
class FontPanel : public QWidget {
  Q_OBJECT

 public:
  // Answers with the family the calendar draws a font with, or with the
  // display-ready reason why it cannot draw it. Not every font the dialogue
  // offers has outlines.
  using DrawnFamilySource =
      std::function<std::expected<std::string, std::string>(
          const FontConfig& font_config)>;

  explicit FontPanel(QWidget* parent);

  void SetDrawnFamilySource(DrawnFamilySource drawn_family_source);

  void ReceiveFontConfig(const FontConfig& font_config);

  [[nodiscard]] const FontConfig& GetFontConfig() const;

 signals:
  // The font the user picked. It has no store, so the binder puts it onto the
  // topic itself.
  void FontConfigChosen(const FontConfig& font_config);

 private:
  // Qt carries no inline font picker, only the modal dialogue — so the button
  // shows the current font and opens it.
  void ChooseFont();

  void RefreshButtonLabel();

  DrawnFamilySource drawn_family_source_;
  QPointer<QPushButton> font_button_;
  FontConfig font_config_;
};
#endif  // FONT_PANEL_HPP
