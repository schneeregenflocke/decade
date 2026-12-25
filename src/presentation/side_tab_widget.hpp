#ifndef SIDE_TAB_WIDGET_HPP
#define SIDE_TAB_WIDGET_HPP

#include <QtCore/QSize>
#include <QtGui/QPaintEvent>
#include <QtWidgets/QTabBar>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QWidget>

// Tabs stacked on the left with their captions level; Qt's own west side turns
// them by 90 degrees.
class SideTabBar : public QTabBar {
 public:
  explicit SideTabBar(QWidget* parent);

 protected:
  [[nodiscard]] QSize tabSizeHint(int index) const override;

  void paintEvent(QPaintEvent* event) override;
};

class SideTabWidget : public QTabWidget {
 public:
  explicit SideTabWidget(QWidget* parent);
};

#endif  // SIDE_TAB_WIDGET_HPP
