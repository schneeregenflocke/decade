#include <gtest/gtest.h>

#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/Qt>
#include <QtGui/QAction>
#include <QtTest/QTest>
#include <QtWidgets/QAbstractButton>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QMenu>
#include <QtWidgets/QTabBar>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QWidget>
#include <optional>
#include <string>
#include <vector>

#include "application/app_config.hpp"
#include "domain/date_category.hpp"
#include "domain/hovered_element.hpp"
#include "domain/locale_format.hpp"
#include "presentation/date_panel.hpp"
#include "presentation/main_window.hpp"
#include "presentation/random_panel.hpp"

namespace {

// The window never gets shown, so it needs no graphics.
class MainWindowTest : public testing::Test {
 protected:
  MainWindow& window() { return window_; }

 private:
  LocaleFormatter locale_formatter_{"de_CH"};
  MainWindow window_{nullptr,
                     application::MainWindowConfig{.title = "Decade",
                                                   .position = {},
                                                   .size = {800, 600},
                                                   .maximize_on_start = false},
                     locale_formatter_};
};

void ClickButton(const QWidget& panel, const QString& label) {
  for (auto* button : panel.findChildren<QAbstractButton*>()) {
    if (button->text() == label) {
      button->click();
      return;
    }
  }
  FAIL() << "no button labelled " << label.toStdString();
}

}  // namespace

TEST_F(MainWindowTest, TheTitleNamesTheProject) {
  EXPECT_EQ(window().windowTitle(), "New project[*] — Decade");

  window().ReceiveProjectFilePath("/plans/holidays.json");

  EXPECT_EQ(window().windowTitle(), "holidays.json[*] — Decade");
}

TEST_F(MainWindowTest, TheTitleMarksUnsavedChanges) {
  window().ReceiveUnsavedChanges(true);
  EXPECT_TRUE(window().isWindowModified());

  window().ReceiveUnsavedChanges(false);
  EXPECT_FALSE(window().isWindowModified());
}

TEST_F(MainWindowTest, TheCloseQueryDecides) {
  bool may_close = false;
  int closed = 0;
  QObject::connect(&window(), &MainWindow::Closing, [&closed] { ++closed; });
  window().SetCloseQuery([&may_close] { return may_close; });

  EXPECT_FALSE(window().close());
  EXPECT_EQ(closed, 0);

  may_close = true;
  EXPECT_TRUE(window().close());
  EXPECT_EQ(closed, 1);
}

TEST_F(MainWindowTest, AnUnaskedCloseSkipsTheQuery) {
  int closed = 0;
  QObject::connect(&window(), &MainWindow::Closing, [&closed] { ++closed; });
  window().SetCloseQuery([] {
    ADD_FAILURE() << "nobody is there to answer";
    return false;
  });

  window().CloseUnasked();

  EXPECT_EQ(closed, 1);
}

TEST_F(MainWindowTest, TheTabsStackWithLevelCaptions) {
  const QTabBar* bar = window().findChild<QTabWidget*>()->tabBar();

  EXPECT_EQ(bar->tabRect(1).left(), bar->tabRect(0).left());
  EXPECT_GT(bar->tabRect(1).top(), bar->tabRect(0).top());
  EXPECT_GT(bar->tabRect(0).width(), bar->tabRect(0).height());
}

TEST_F(MainWindowTest, RevealingAnEntryBringsItsTableToTheFront) {
  ASSERT_TRUE(window().SelectTab("Shapes"));

  window().RevealEntry(0);

  EXPECT_EQ(window().findChild<QTabWidget*>()->currentWidget(),
            &window().DataTable());
}

TEST_F(MainWindowTest, RevealingAnEntryKeepsAnOpenSceneTree) {
  ASSERT_TRUE(window().SelectTab("Scene"));

  window().RevealEntry(0);

  EXPECT_EQ(window().findChild<QTabWidget*>()->currentWidget(),
            &window().SceneTree());
}

TEST_F(MainWindowTest, RevealingAnEntryKeepsAnOpenSelectionTab) {
  ASSERT_TRUE(window().SelectTab("Selection"));

  window().RevealEntry(0);

  EXPECT_EQ(window().findChild<QTabWidget*>()->currentWidget(),
            &window().Selection());
}

TEST_F(MainWindowTest, TheElementMenuReportsTheChoiceAndOpensTheSceneTree) {
  std::vector<std::string> chosen;
  QObject::connect(
      &window(), &MainWindow::ElementChosen,
      [&chosen](const std::string& path) { chosen.push_back(path); });

  window().OpenElementMenu(
      {{.node_path = "root/Page/entry 1", .box = std::nullopt},
       {.node_path = "root/Page", .box = 0}},
      {});
  auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
  ASSERT_NE(menu, nullptr);
  const auto choices = menu->actions();
  ASSERT_EQ(choices.size(), 2);
  EXPECT_EQ(choices[0]->text(), "entry 1");
  EXPECT_EQ(choices[1]->text(), "Page");
  QTest::mouseClick(menu, Qt::LeftButton, {},
                    menu->actionGeometry(choices[1]).center());

  EXPECT_EQ(chosen, std::vector<std::string>{"root/Page"});
  EXPECT_EQ(window().findChild<QTabWidget*>()->currentWidget(),
            &window().SceneTree());
}

TEST_F(MainWindowTest, NothingToChooseOpensNoMenu) {
  window().OpenElementMenu({}, {});

  EXPECT_EQ(QApplication::activePopupWidget(), nullptr);
}

// Regression: a row still being typed survived the entries it stood between.
TEST_F(MainWindowTest, RandomEntriesThatReplaceClearAwayUnfinishedRows) {
  const auto& table = *window().DataTable().findChild<QTableWidget*>();
  window().DataTable().ReceiveDateCategories({DateCategory("Default")});
  ClickButton(window().DataTable(), "Add row");

  auto* replaces_entries = window().Random().findChild<QCheckBox*>();
  replaces_entries->setChecked(false);
  ClickButton(window().Random(), "Create entries");
  EXPECT_EQ(table.rowCount(), 1);

  replaces_entries->setChecked(true);
  ClickButton(window().Random(), "Create entries");
  EXPECT_EQ(table.rowCount(), 0);
}
