#ifndef TEXT_COPY_MENU_HPP
#define TEXT_COPY_MENU_HPP

#include <QtCore/QEvent>
#include <QtCore/QObject>
#include <QtCore/QPoint>
#include <QtCore/QString>
#include <QtWidgets/QWidget>

// The text a person reads at `position` on a widget: a label, a button, a tab,
// a column header, a cell. Empty where there is none, and on a widget that
// brings a context menu of its own, such as an input field.
[[nodiscard]] QString ReadableTextAt(const QWidget& widget,
                                     const QPoint& position);

// Offers the text under the pointer for copying on a right click, on every
// widget of the application.
class TextCopyMenu : public QObject {
 public:
  explicit TextCopyMenu(QObject* parent);

  bool eventFilter(QObject* watched, QEvent* event) override;
};

#endif  // TEXT_COPY_MENU_HPP
