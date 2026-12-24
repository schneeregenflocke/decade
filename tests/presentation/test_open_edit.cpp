#include <gtest/gtest.h>

#include <QtCore/QObject>
#include <QtCore/QPointer>
#include <QtCore/Qt>
#include <QtTest/QTest>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QTableWidgetItem>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>

#include "presentation/make_owned.hpp"
#include "presentation/open_edit.hpp"

namespace {

// A window with a table and a spin box that reports finished input alone.
class OpenEditTest : public testing::Test {
 protected:
  OpenEditTest()
      : table_(MakeOwned<QTableWidget>(1, 1, &window_)),
        number_(MakeOwned<QSpinBox>(&window_)) {
    table_->setItem(0, 0, MakeOwned<QTableWidgetItem>("before"));
    number_->setKeyboardTracking(false);
    auto* layout = MakeOwned<QVBoxLayout>(&window_);
    layout->addWidget(table_);
    layout->addWidget(number_);
    window_.show();
    EXPECT_TRUE(QTest::qWaitForWindowActive(&window_));
  }

  [[nodiscard]] const QWidget& window() const { return window_; }
  [[nodiscard]] QTableWidget& table() { return *table_; }
  [[nodiscard]] QSpinBox& number() { return *number_; }

 private:
  QWidget window_;
  QPointer<QTableWidget> table_;
  QPointer<QSpinBox> number_;
};

}  // namespace

TEST_F(OpenEditTest, ATableCellTakesOverWhatWasTyped) {
  table().setFocus();
  table().editItem(table().item(0, 0));
  auto* editor = table().findChild<QLineEdit*>();
  ASSERT_NE(editor, nullptr);
  editor->selectAll();
  QTest::keyClicks(editor, "after");
  ASSERT_EQ(table().item(0, 0)->text(), "before");

  CommitOpenEdit(window());

  EXPECT_EQ(table().item(0, 0)->text(), "after");
  EXPECT_TRUE(table().hasFocus());
}

TEST_F(OpenEditTest, ASpinBoxTakesOverWhatWasTypedAndKeepsTheFocus) {
  int reported = 0;
  QObject::connect(&number(), &QSpinBox::valueChanged, &number(),
                   [&reported](int value) { reported = value; });
  number().setFocus();
  number().selectAll();
  QTest::keyClicks(&number(), "42");
  ASSERT_EQ(reported, 0);

  CommitOpenEdit(window());

  EXPECT_EQ(reported, 42);
  EXPECT_TRUE(number().hasFocus());
}

TEST(CommitOpenEditTest, AWindowWithoutAFocusedFieldIsFine) {
  const QWidget window;
  CommitOpenEdit(window);
}
