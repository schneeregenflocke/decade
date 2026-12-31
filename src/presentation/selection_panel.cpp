#include "selection_panel.hpp"

#include <QtCore/QString>
#include <QtGui/QFont>
#include <QtWidgets/QAbstractItemView>
#include <QtWidgets/QLabel>
#include <QtWidgets/QTreeWidget>
#include <QtWidgets/QTreeWidgetItem>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>
#include <vector>

#include "../domain/hovered_element.hpp"
#include "make_owned.hpp"

SelectionPanel::SelectionPanel(QWidget* parent) : QWidget(parent) {
  auto* explanation = MakeOwned<QLabel>(
      "Under the pointer in the calendar, topmost first. The first one is "
      "hovered, and a click selects it.",
      this);
  explanation->setWordWrap(true);

  list_ = MakeOwned<QTreeWidget>(this);
  list_->setColumnCount(kColumnCount);
  list_->setHeaderLabels({"#", "Node", "Box", "Path"});
  list_->setRootIsDecorated(false);
  list_->setSelectionMode(QAbstractItemView::NoSelection);

  auto* layout = MakeOwned<QVBoxLayout>();
  layout->addWidget(explanation);
  layout->addWidget(list_);
  setLayout(layout);
}

void SelectionPanel::ReceiveElementsAtPointer(
    const std::vector<HoveredElement>& elements) {
  if (list_ == nullptr) {
    return;
  }
  list_->clear();
  for (const HoveredElement& element : elements) {
    const QString path = QString::fromStdString(element.node_path);
    auto* row = MakeOwned<QTreeWidgetItem>(list_.data());
    row->setText(kPositionColumn, QString::number(list_->topLevelItemCount()));
    row->setText(kNodeColumn, path.section('/', -1));
    if (element.box.has_value()) {
      row->setText(kBoxColumn, QString::number(*element.box + 1));
    }
    row->setText(kPathColumn, path);
  }
  if (QTreeWidgetItem* hovered = list_->topLevelItem(0); hovered != nullptr) {
    QFont bold = list_->font();
    bold.setBold(true);
    for (int column = 0; column < kColumnCount; ++column) {
      hovered->setFont(column, bold);
    }
  }
  for (int column = 0; column < kColumnCount; ++column) {
    list_->resizeColumnToContents(column);
  }
}
