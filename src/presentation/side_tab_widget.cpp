#include "side_tab_widget.hpp"

#include <QtCore/QSize>
#include <QtGui/QPaintEvent>
#include <QtWidgets/QStyle>
#include <QtWidgets/QStyleOptionTab>
#include <QtWidgets/QStylePainter>
#include <QtWidgets/QTabBar>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QWidget>

#include "make_owned.hpp"

SideTabBar::SideTabBar(QWidget* parent) : QTabBar(parent) {}

QSize SideTabBar::tabSizeHint(int index) const {
  return QTabBar::tabSizeHint(index).transposed();
}

void SideTabBar::paintEvent(QPaintEvent* /*event*/) {
  QStylePainter painter(this);
  const auto draw_tab = [this, &painter](int index) {
    QStyleOptionTab option;
    initStyleOption(&option, index);
    painter.drawControl(QStyle::CE_TabBarTabShape, option);
    // The style turns the caption by the side the tab claims to sit on.
    option.shape = QTabBar::RoundedNorth;
    painter.drawControl(QStyle::CE_TabBarTabLabel, option);
  };
  for (int index = 0; index < count(); ++index) {
    if (index != currentIndex()) {
      draw_tab(index);
    }
  }
  // Last, because the current tab overlaps its neighbours.
  if (currentIndex() >= 0) {
    draw_tab(currentIndex());
  }
}

SideTabWidget::SideTabWidget(QWidget* parent) : QTabWidget(parent) {
  setTabBar(MakeOwned<SideTabBar>(this));
  setTabPosition(QTabWidget::West);
}
