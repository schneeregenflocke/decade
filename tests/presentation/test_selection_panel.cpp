#include <gtest/gtest.h>

#include <QtWidgets/QTreeWidget>
#include <QtWidgets/QTreeWidgetItem>
#include <optional>
#include <string>
#include <vector>

#include "domain/hovered_element.hpp"
#include "presentation/selection_panel.hpp"

namespace {

using Cells = std::vector<std::string>;

const HoveredElement kEntry{.node_path = "root/Page/Date bars/entry 3",
                            .box = std::nullopt};
const HoveredElement kDay{.node_path = "root/Page/Day cells", .box = 41};

std::vector<Cells> RowsOf(const SelectionPanel& panel) {
  const auto& list = *panel.findChild<QTreeWidget*>();
  std::vector<Cells> rows;
  for (int row = 0; row < list.topLevelItemCount(); ++row) {
    Cells cells;
    for (int column = 0; column < list.columnCount(); ++column) {
      cells.push_back(list.topLevelItem(row)->text(column).toStdString());
    }
    rows.push_back(cells);
  }
  return rows;
}

}  // namespace

TEST(SelectionPanelTest, ListsTheElementsInTheirOrder) {
  SelectionPanel panel(nullptr);

  panel.ReceiveElementsAtPointer({kEntry, kDay});

  EXPECT_EQ(
      RowsOf(panel),
      (std::vector<Cells>{{"1", "entry 3", "", "root/Page/Date bars/entry 3"},
                          {"2", "Day cells", "42", "root/Page/Day cells"}}));
}

TEST(SelectionPanelTest, TheHoveredElementAloneStandsInBold) {
  SelectionPanel panel(nullptr);

  panel.ReceiveElementsAtPointer({kEntry, kDay});

  const auto& list = *panel.findChild<QTreeWidget*>();
  EXPECT_TRUE(list.topLevelItem(0)->font(0).bold());
  EXPECT_FALSE(list.topLevelItem(1)->font(0).bold());
}

TEST(SelectionPanelTest, NothingUnderThePointerEmptiesTheList) {
  SelectionPanel panel(nullptr);
  panel.ReceiveElementsAtPointer({kEntry, kDay});

  panel.ReceiveElementsAtPointer({});

  EXPECT_TRUE(RowsOf(panel).empty());
}
