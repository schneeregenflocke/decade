#include "font_panel.hpp"

#include <QtCore/qtmetamacros.h>

#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtGui/QFont>
#include <QtGui/QFontInfo>
#include <QtWidgets/QFontDialog>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>
#include <string>
#include <utility>

#include "../domain/font_config.hpp"
#include "make_owned.hpp"

namespace {

FontSlant SlantFrom(QFont::Style style) {
  switch (style) {
    case QFont::StyleItalic:
      return FontSlant::kItalic;
    case QFont::StyleOblique:
      return FontSlant::kOblique;
    case QFont::StyleNormal:
      break;
  }
  return FontSlant::kUpright;
}

QFont::Style QtStyleFrom(FontSlant slant) {
  switch (slant) {
    case FontSlant::kItalic:
      return QFont::StyleItalic;
    case FontSlant::kOblique:
      return QFont::StyleOblique;
    case FontSlant::kUpright:
      break;
  }
  return QFont::StyleNormal;
}

}  // namespace

FontConfig FontConfigFrom(const QFont& font) {
  // A font sized in pixels names no size in points.
  const double size_points = font.pointSizeF() > 0.0
                                 ? font.pointSizeF()
                                 : QFontInfo(font).pointSizeF();
  FontConfig font_config;
  font_config.SetFamily(font.family().toStdString());
  font_config.SetStyleName(font.styleName().toStdString());
  font_config.SetWeight(font.weight());
  font_config.SetSlant(SlantFrom(font.style()));
  font_config.SetSizePoints(static_cast<float>(size_points));
  return font_config;
}

QFont QFontFrom(const FontConfig& font_config) {
  QFont font(QString::fromStdString(font_config.Family()));
  font.setStyleName(QString::fromStdString(font_config.StyleName()));
  font.setWeight(static_cast<QFont::Weight>(font_config.Weight()));
  font.setStyle(QtStyleFrom(font_config.Slant()));
  font.setPointSizeF(static_cast<double>(font_config.SizePoints()));
  return font;
}

FontPanel::FontPanel(QWidget* parent) : QWidget(parent) {
  constexpr int kBorderPx = 5;

  font_button_ = MakeOwned<QPushButton>(this);
  drawn_family_note_ = MakeOwned<QLabel>(this);
  drawn_family_note_->setWordWrap(true);
  drawn_family_note_->hide();
  auto* vertical_layout = MakeOwned<QVBoxLayout>();
  vertical_layout->setContentsMargins(kBorderPx, kBorderPx, kBorderPx,
                                      kBorderPx);
  vertical_layout->addWidget(font_button_);
  vertical_layout->addWidget(drawn_family_note_);
  setLayout(vertical_layout);

  RefreshButtonLabel();
  connect(font_button_.data(), &QPushButton::clicked, this,
          [this] { ChooseFont(); });
}

void FontPanel::SetDrawnFamilySource(DrawnFamilySource drawn_family_source) {
  drawn_family_source_ = std::move(drawn_family_source);
}

void FontPanel::ReceiveFontConfig(const FontConfig& font_config) {
  font_config_ = font_config;
  RefreshButtonLabel();
  RefreshDrawnFamilyNote();
}

void FontPanel::ChooseFont() {
  bool accepted = false;
  const QFont chosen = QFontDialog::getFont(&accepted, QFontFrom(font_config_),
                                            this, "Choose Font");
  if (!accepted) {
    return;
  }
  const FontConfig font_config = FontConfigFrom(chosen);
  if (drawn_family_source_) {
    if (const auto family = drawn_family_source_(font_config); !family) {
      QMessageBox::warning(this, "Choose Font",
                           QString::fromStdString(family.error()));
      return;
    }
  }
  emit FontConfigEdited(font_config);
}

void FontPanel::RefreshButtonLabel() {
  std::string name = font_config_.Family();
  if (!font_config_.StyleName().empty()) {
    name += " " + font_config_.StyleName();
  }
  font_button_->setText(QString("%1 %2")
                            .arg(QString::fromStdString(name))
                            .arg(font_config_.SizePoints()));
}

void FontPanel::RefreshDrawnFamilyNote() {
  QString note;
  if (drawn_family_source_) {
    const auto family = drawn_family_source_(font_config_);
    if (!family) {
      note = QString::fromStdString(family.error());
    } else if (*family != font_config_.Family()) {
      note = QString("The calendar draws with %1.")
                 .arg(QString::fromStdString(*family));
    }
  }
  drawn_family_note_->setText(note);
  drawn_family_note_->setVisible(!note.isEmpty());
}
