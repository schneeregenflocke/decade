#include <gtest/gtest.h>

#include <QtCore/QObject>
#include <QtCore/QRect>
#include <QtCore/Qt>
#include <QtTest/QTest>
#include <QtWidgets/QTreeWidget>
#include <QtWidgets/QTreeWidgetItem>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "domain/scene_snapshot.hpp"
#include "presentation/scene_tree_panel.hpp"

namespace {

using Paths = std::vector<std::string>;

SceneNodeSnapshot Node(const std::string& name,
                       std::vector<SceneNodeSnapshot> children = {}) {
  SceneNodeSnapshot node;
  node.values.name = name;
  // A leaf draws; the tree marks a node without a shape in its label.
  node.values.has_shape = children.empty();
  node.children = std::move(children);
  return node;
}

constexpr int kMoreThanFit = 200;

SceneNodeSnapshot TreeOfEntries(int count) {
  std::vector<SceneNodeSnapshot> entries;
  for (int number = 1; number <= count; ++number) {
    entries.push_back(Node("entry " + std::to_string(number)));
  }
  return Node("root", {Node("Date Bars", std::move(entries))});
}

// root -> Date Bars -> entry 1, entry 2, shown and listening to what the
// panel reports.
struct ShownTree {
  SceneTreePanel panel{nullptr};
  std::optional<Paths> reported;

  ShownTree() {
    panel.ReceiveSceneSnapshot(
        Node("root", {Node("Date Bars", {Node("entry 1"), Node("entry 2")})}));
    QObject::connect(&panel, &SceneTreePanel::SelectedNodesChanged,
                     [this](const Paths& paths) { reported = paths; });
    constexpr int kWidth = 500;
    constexpr int kHeight = 400;
    panel.resize(kWidth, kHeight);
    panel.show();
  }

  // The panel holds two tree widgets; the node tree is the one without a
  // header, the detail list beside it names its columns.
  [[nodiscard]] QTreeWidget& Tree() const {
    for (QTreeWidget* tree : panel.findChildren<QTreeWidget*>()) {
      if (tree->isHeaderHidden()) {
        return *tree;
      }
    }
    throw std::logic_error("the panel carries no node tree");
  }

  [[nodiscard]] QTreeWidgetItem* ItemNamed(const QString& name) const {
    const auto found =
        Tree().findItems(name, Qt::MatchExactly | Qt::MatchRecursive);
    return found.isEmpty() ? nullptr : found.first();
  }

  [[nodiscard]] bool RowIsVisible(const QString& name) const {
    const QRect row = Tree().visualItemRect(ItemNamed(name));
    return !row.isEmpty() && row.top() >= 0 &&
           row.bottom() <= Tree().viewport()->height();
  }

  void Click(const QString& name, Qt::KeyboardModifiers modifiers = {}) {
    QTreeWidgetItem* item = ItemNamed(name);
    ASSERT_NE(item, nullptr);
    const QRect row = Tree().visualItemRect(item);
    QTest::mouseClick(Tree().viewport(), Qt::LeftButton, modifiers,
                      row.center());
  }
};

}  // namespace

TEST(SceneTreePanelTest, ControlClicksSelectSeveralNodes) {
  ShownTree shown;
  shown.Click("entry 1");
  shown.Click("entry 2", Qt::ControlModifier);

  EXPECT_EQ(shown.reported,
            (Paths{"root/Date Bars/entry 1", "root/Date Bars/entry 2"}));
}

TEST(SceneTreePanelTest, ASelectionFromOutsideIsShownWithoutBeingReported) {
  ShownTree shown;
  shown.panel.ReceiveSelectedNodes(
      {"root/Date Bars/entry 1", "root/Date Bars/entry 2"});

  ASSERT_NE(shown.ItemNamed("entry 1"), nullptr);
  EXPECT_TRUE(shown.ItemNamed("entry 1")->isSelected());
  EXPECT_TRUE(shown.ItemNamed("entry 2")->isSelected());
  EXPECT_FALSE(shown.reported.has_value());
}

TEST(SceneTreePanelTest, ARebuildKeepsTheSelection) {
  ShownTree shown;
  shown.panel.ReceiveSelectedNodes(
      {"root/Date Bars/entry 1", "root/Date Bars/entry 2"});
  shown.panel.ReceiveSceneSnapshot(
      Node("root", {Node("Date Bars", {Node("entry 1"), Node("entry 2")})}));

  ASSERT_NE(shown.ItemNamed("entry 1"), nullptr);
  EXPECT_TRUE(shown.ItemNamed("entry 1")->isSelected());
  EXPECT_TRUE(shown.ItemNamed("entry 2")->isSelected());
  EXPECT_FALSE(shown.reported.has_value());
}

// The entries table selects a new entry before the scene has drawn it.
TEST(SceneTreePanelTest, ASelectionMayPrecedeItsNode) {
  ShownTree shown;
  shown.panel.ReceiveSelectedNodes({"root/Date Bars/entry 3"});

  shown.panel.ReceiveSceneSnapshot(
      Node("root", {Node("Date Bars", {Node("entry 1"), Node("entry 3")})}));

  ASSERT_NE(shown.ItemNamed("entry 3"), nullptr);
  EXPECT_TRUE(shown.ItemNamed("entry 3")->isSelected());
  EXPECT_FALSE(shown.reported.has_value());
}

TEST(SceneTreePanelTest, ASelectionFromOutsideScrollsToItsRow) {
  ShownTree shown;
  shown.panel.ReceiveSceneSnapshot(TreeOfEntries(kMoreThanFit));

  shown.panel.ReceiveSelectedNodes({"root/Date Bars/entry 150"});
  EXPECT_TRUE(shown.RowIsVisible("entry 150"));

  shown.panel.ReceiveSelectedNodes({"root/Date Bars/entry 1"});
  EXPECT_TRUE(shown.RowIsVisible("entry 1"));
}

TEST(SceneTreePanelTest, ASelectionFromOutsideOpensACollapsedGroup) {
  ShownTree shown;
  shown.panel.ReceiveSceneSnapshot(TreeOfEntries(kMoreThanFit));
  shown.ItemNamed("root  •")->setExpanded(false);

  shown.panel.ReceiveSelectedNodes({"root/Date Bars/entry 150"});

  EXPECT_TRUE(shown.RowIsVisible("entry 150"));
}

// The scene tab may stand behind another one while the canvas selects.
TEST(SceneTreePanelTest, ASelectionMadeWhileHiddenIsInViewOnceShown) {
  ShownTree shown;
  shown.panel.hide();
  shown.panel.ReceiveSceneSnapshot(TreeOfEntries(kMoreThanFit));
  shown.panel.ReceiveSelectedNodes({"root/Date Bars/entry 150"});
  constexpr int kWidth = 500;
  constexpr int kLowHeight = 150;
  shown.panel.resize(kWidth, kLowHeight);

  shown.panel.show();

  EXPECT_TRUE(shown.RowIsVisible("entry 150"));
}
