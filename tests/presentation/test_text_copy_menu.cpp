#include <gtest/gtest.h>

#include <QtCore/QCoreApplication>
#include <QtCore/QPoint>
#include <QtCore/QString>
#include <QtCore/Qt>
#include <QtGui/QAction>
#include <QtGui/QClipboard>
#include <QtGui/QContextMenuEvent>
#include <QtGui/QGuiApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMenu>
#include <QtWidgets/QTabBar>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QWidget>
#include <memory>

#include "presentation/text_copy_menu.hpp"

TEST(ReadableTextTest, LabelsAndButtonsReadWithoutMnemonics) {
  QLineEdit field;
  QLabel label("Page &width:");
  label.setBuddy(&field);

  EXPECT_EQ(ReadableTextAt(label, {}), "Page width:");
  EXPECT_EQ(ReadableTextAt(QCheckBox("&Fit years && rows"), {}),
            "Fit years & rows");
  EXPECT_EQ(ReadableTextAt(QGroupBox("Visible elements"), {}),
            "Visible elements");
}

// A label without a buddy draws its ampersand, and rich text its words alone.
TEST(ReadableTextTest, ALabelReadsAsItIsDrawn) {
  EXPECT_EQ(ReadableTextAt(QLabel("R&D"), {}), "R&D");
  EXPECT_EQ(ReadableTextAt(QLabel("<b>Bold</b> move"), {}), "Bold move");
}

TEST(ReadableTextTest, ATabReadsUnderThePointer) {
  QTabBar tabs;
  tabs.addTab("Entries");
  tabs.addTab("Shapes");
  tabs.resize(tabs.sizeHint());

  EXPECT_EQ(ReadableTextAt(tabs, tabs.tabRect(1).center()), "Shapes");
}

TEST(ReadableTextTest, ATableReadsItsHeaderAndItsCells) {
  QTableWidget table(1, 2);
  table.setHorizontalHeaderLabels({"From Date", "To Date"});
  table.setItem(0, 1,
                std::make_unique<QTableWidgetItem>("24.12.2026").release());
  table.resize(400, 200);
  table.show();
  const QHeaderView& header = *table.horizontalHeader();
  const QPoint second_section(header.sectionViewportPosition(1) + 2, 2);

  EXPECT_EQ(ReadableTextAt(*header.viewport(), second_section), "To Date");
  EXPECT_EQ(
      ReadableTextAt(*table.viewport(),
                     table.visualRect(table.model()->index(0, 1)).center()),
      "24.12.2026");
}

TEST(ReadableTextTest, AnInputFieldKeepsItsOwnMenu) {
  EXPECT_EQ(ReadableTextAt(QLineEdit("typed"), {}), "");
}

TEST(TextCopyMenuTest, ARightClickOffersTheTextUnderThePointer) {
  QWidget window;
  const TextCopyMenu copy_menu(&window);
  QLabel label("Assign category:", &window);
  window.show();

  QContextMenuEvent request(QContextMenuEvent::Mouse, {2, 2},
                            label.mapToGlobal(QPoint(2, 2)));
  QCoreApplication::sendEvent(&label, &request);
  auto* menu = label.findChild<QMenu*>();
  ASSERT_NE(menu, nullptr);
  menu->actions().front()->trigger();

  EXPECT_EQ(QGuiApplication::clipboard()->text(), "Assign category:");
}
