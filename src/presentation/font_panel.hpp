#ifndef FONT_PANEL_HPP
#define FONT_PANEL_HPP

#include <QtCore/QPointer>
#include <QtGui/QFont>
#include <QtWidgets/QLabel>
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

 signals:
  void FontConfigEdited(const FontConfig& font_config);

 private:
  // Qt carries no inline font picker, only the modal dialogue — so the button
  // shows the current font and opens it.
  void ChooseFont();

  void RefreshButtonLabel();

  // Names the family the calendar draws with when it is another one: a project
  // may ask for a font this machine does not have.
  void RefreshDrawnFamilyNote();

  DrawnFamilySource drawn_family_source_;
  QPointer<QPushButton> font_button_;
  QPointer<QLabel> drawn_family_note_;
  FontConfig font_config_;
};
#endif  // FONT_PANEL_HPP
