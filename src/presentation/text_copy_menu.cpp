#include "text_copy_menu.hpp"

#include <QtCore/QCoreApplication>
#include <QtCore/QEvent>
#include <QtCore/QModelIndex>
#include <QtCore/QObject>
#include <QtCore/QPoint>
#include <QtCore/QString>
#include <QtCore/Qt>
#include <QtCore/QtTypes>
#include <QtGui/QAction>
#include <QtGui/QClipboard>
#include <QtGui/QContextMenuEvent>
#include <QtGui/QGuiApplication>
#include <QtGui/QTextDocument>
#include <QtGui/QTextDocumentFragment>
#include <QtWidgets/QAbstractButton>
#include <QtWidgets/QAbstractItemView>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QTabBar>
#include <QtWidgets/QWidget>

#include "make_owned.hpp"

namespace {

// "&File" reads "File", and "&&" reads "&".
QString WithoutMnemonic(const QString& text) {
  QString readable;
  for (qsizetype index = 0; index < text.size(); ++index) {
    if (text[index] == '&' && index + 1 < text.size()) {
      ++index;
    }
    readable.append(text[index]);
  }
  return readable;
}

QString LabelText(const QLabel& label) {
  // A label with selectable text copies through a menu of its own.
  if (label.textInteractionFlags().testFlag(Qt::TextSelectableByMouse)) {
    return {};
  }
  const bool is_rich =
      label.textFormat() == Qt::RichText ||
      (label.textFormat() == Qt::AutoText && Qt::mightBeRichText(label.text()));
  if (is_rich) {
    return QTextDocumentFragment::fromHtml(label.text()).toPlainText();
  }
  return label.buddy() != nullptr ? WithoutMnemonic(label.text())
                                  : label.text();
}

QString HeaderText(const QHeaderView& header, const QPoint& position) {
  const int section = header.logicalIndexAt(position);
  return section < 0 ? QString()
                     : header.model()
                           ->headerData(section, header.orientation())
                           .toString();
}

QString MenuBarText(const QMenuBar& menu_bar, const QPoint& position) {
  const QAction* action = menu_bar.actionAt(position);
  return action != nullptr ? WithoutMnemonic(action->text()) : QString();
}

// Item views get their events on the viewport.
QString ItemViewText(const QWidget& viewport, const QPoint& position) {
  const auto* view =
      qobject_cast<const QAbstractItemView*>(viewport.parentWidget());
  if (view == nullptr || view->viewport() != &viewport) {
    return {};
  }
  if (const auto* header = qobject_cast<const QHeaderView*>(view)) {
    return HeaderText(*header, position);
  }
  return view->indexAt(position).data().toString();
}

void OpenMenu(QWidget& widget, const QString& text, const QPoint& position) {
  constexpr int kShownWidthPx = 300;
  auto* menu = MakeOwned<QMenu>(&widget);
  menu->setAttribute(Qt::WA_DeleteOnClose);
  const QString shown =
      menu->fontMetrics()
          .elidedText(text.simplified(), Qt::ElideRight, kShownWidthPx)
          .replace('&', "&&");
  const QAction* copy = menu->addAction("Copy “" + shown + "”");
  QObject::connect(copy, &QAction::triggered, menu,
                   [text] { QGuiApplication::clipboard()->setText(text); });
  menu->popup(position);
}

}  // namespace

QString ReadableTextAt(const QWidget& widget, const QPoint& position) {
  if (const auto* label = qobject_cast<const QLabel*>(&widget)) {
    return LabelText(*label);
  }
  if (const auto* button = qobject_cast<const QAbstractButton*>(&widget)) {
    return WithoutMnemonic(button->text());
  }
  if (const auto* group = qobject_cast<const QGroupBox*>(&widget)) {
    return WithoutMnemonic(group->title());
  }
  if (const auto* combo_box = qobject_cast<const QComboBox*>(&widget)) {
    return combo_box->currentText();
  }
  if (const auto* tabs = qobject_cast<const QTabBar*>(&widget)) {
    return WithoutMnemonic(tabs->tabText(tabs->tabAt(position)));
  }
  if (const auto* menu_bar = qobject_cast<const QMenuBar*>(&widget)) {
    return MenuBarText(*menu_bar, position);
  }
  return ItemViewText(widget, position);
}

TextCopyMenu::TextCopyMenu(QObject* parent) : QObject(parent) {
  QCoreApplication::instance()->installEventFilter(this);
}

bool TextCopyMenu::eventFilter(QObject* watched, QEvent* event) {
  if (event->type() == QEvent::ContextMenu) {
    if (auto* widget = qobject_cast<QWidget*>(watched)) {
      const auto& request = static_cast<const QContextMenuEvent&>(*event);
      const QString text = ReadableTextAt(*widget, request.pos());
      if (!text.isEmpty()) {
        OpenMenu(*widget, text, request.globalPos());
        return true;
      }
    }
  }
  return QObject::eventFilter(watched, event);
}
