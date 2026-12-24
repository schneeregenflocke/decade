#include <gtest/gtest.h>

#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QThread>
#include <QtWidgets/QApplication>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QTableWidgetItem>
#include <fstream>
#include <string>

#include "presentation/gui_script.hpp"
#include "presentation/gui_script_runner.hpp"
#include "presentation/make_owned.hpp"

namespace {

// A window whose File menu saves the way the application does: through the
// static save dialogue, which returns only once it closed.
class GuiScriptRunnerTest : public testing::Test {
 protected:
  GuiScriptRunnerTest() {
    QObject::connect(window_.menuBar()->addMenu("File")->addAction("Save As"),
                     &QAction::triggered, &window_, [this] {
                       chosen_ = QFileDialog::getSaveFileName(
                                     &window_, "Save", QString(), QString(),
                                     nullptr, QFileDialog::DontUseNativeDialog)
                                     .toStdString();
                     });
    window_.show();
  }

  int ExitCodeOf(const std::string& script) {
    auto steps = ParseGuiScript(script);
    EXPECT_TRUE(steps.has_value());
    GuiScriptRunner runner(*steps, window_, [this] { window_.close(); });
    runner.Start();
    return QApplication::exec();
  }

  // A table of one cell, headed "Name".
  QTableWidgetItem& ShowCellReading(const QString& text) {
    auto* table = MakeOwned<QTableWidget>(1, 1);
    table->setHorizontalHeaderLabels({"Name"});
    auto* cell = MakeOwned<QTableWidgetItem>(text);
    table->setItem(0, 0, cell);
    window_.setCentralWidget(table);
    return *cell;
  }

  const std::string& Chosen() const { return chosen_; }

  static std::string ExistingFile(const std::string& name) {
    const std::string path = testing::TempDir() + name;
    std::ofstream(path) << "previous";
    return path;
  }

 private:
  QMainWindow window_;
  std::string chosen_;
};

}  // namespace

TEST_F(GuiScriptRunnerTest, AFailingStepEndsTheRunWithExitCodeOne) {
  EXPECT_EQ(ExitCodeOf("quit\n"), 0);
  EXPECT_EQ(ExitCodeOf("click Nowhere\nquit\n"), 1);
}

TEST_F(GuiScriptRunnerTest, AFileDialogTakesAPathThatIsFree) {
  const std::string path = testing::TempDir() + "decade_script_free.json";

  EXPECT_EQ(ExitCodeOf("menu File \"Save As\"\nfile-dialog " + path + "\nquit"),
            0);
  EXPECT_EQ(Chosen(), path);
}

// Regression: the question whether to replace the file held the dialogue open,
// nothing got saved, and the run still ended with exit code 0 (#116).
TEST_F(GuiScriptRunnerTest, AFileDialogHeldOpenByAQuestionFails) {
  const std::string path = ExistingFile("decade_script_unanswered.json");

  EXPECT_EQ(ExitCodeOf("menu File \"Save As\"\nfile-dialog " + path + "\nquit"),
            1);
  EXPECT_EQ(Chosen(), "");
}

TEST_F(GuiScriptRunnerTest, AnAnsweredQuestionLetsTheFileDialogClose) {
  const std::string path = ExistingFile("decade_script_answered.json");

  EXPECT_EQ(ExitCodeOf("menu File \"Save As\"\nfile-dialog " + path +
                       "\nclick Yes\nquit"),
            0);
  EXPECT_EQ(Chosen(), path);
}

TEST_F(GuiScriptRunnerTest, EditingACellReplacesItsText) {
  const QTableWidgetItem& cell = ShowCellReading("before");

  EXPECT_EQ(ExitCodeOf("edit-cell 1 Name after\nquit"), 0);
  EXPECT_EQ(cell.text(), "after");
}

TEST_F(GuiScriptRunnerTest, AnEmptyTextClearsTheCell) {
  const QTableWidgetItem& cell = ShowCellReading("before");

  EXPECT_EQ(ExitCodeOf("edit-cell 1 Name \"\"\nquit"), 0);
  EXPECT_EQ(cell.text(), "");
}

// The timer of the next step runs out while a slow machine still edits.
TEST_F(GuiScriptRunnerTest, ASlowEditEndsBeforeTheNextStepBegins) {
  const QTableWidgetItem& cell = ShowCellReading("before");
  QObject::connect(cell.tableWidget(), &QTableWidget::cellClicked,
                   [] { QThread::msleep(300); });

  EXPECT_EQ(ExitCodeOf("edit-cell 1 Name first\n"
                       "edit-cell 1 Name second\nquit"),
            0);
  EXPECT_EQ(cell.text(), "second");
}
