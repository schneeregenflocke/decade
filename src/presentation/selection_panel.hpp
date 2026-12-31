#ifndef SELECTION_PANEL_HPP
#define SELECTION_PANEL_HPP

#include <QtCore/QPointer>
#include <QtWidgets/QTreeWidget>
#include <QtWidgets/QWidget>
#include <vector>

#include "../domain/hovered_element.hpp"

// Shows live what lies under the pointer in the canvas, in the order it takes
// the hover: the first row, in bold, has it.
class SelectionPanel : public QWidget {
 public:
  explicit SelectionPanel(QWidget* parent);

  void ReceiveElementsAtPointer(const std::vector<HoveredElement>& elements);

 private:
  static constexpr int kPositionColumn = 0;
  static constexpr int kNodeColumn = 1;
  static constexpr int kBoxColumn = 2;
  static constexpr int kPathColumn = 3;
  static constexpr int kColumnCount = 4;

  QPointer<QTreeWidget> list_;
};

#endif  // SELECTION_PANEL_HPP
