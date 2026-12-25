#include <gtest/gtest.h>

#include <QtCore/QObject>
#include <QtWidgets/QTabBar>
#include <QtWidgets/QTabWidget>

#include "application/app_config.hpp"
#include "domain/date_format.hpp"
#include "presentation/main_window.hpp"

namespace {

// The window never gets shown, so it needs no graphics.
class MainWindowTest : public testing::Test {
 protected:
  MainWindow& window() { return window_; }

 private:
  LocaleDateFormatter date_formatter_{"de_CH"};
  MainWindow window_{nullptr,
                     application::MainWindowConfig{.title = "Decade",
                                                   .position = {},
                                                   .size = {800, 600},
                                                   .maximize_on_start = false},
                     date_formatter_};
};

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
