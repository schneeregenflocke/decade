#include <gtest/gtest.h>

#include <QtCore/QCoreApplication>
#include <QtCore/QObject>
#include <QtCore/QRect>
#include <QtCore/QString>
#include <QtCore/Qt>
#include <QtTest/QTest>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QTableWidget>
#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "domain/date.hpp"
#include "domain/date_category.hpp"
#include "domain/date_category_store.hpp"
#include "domain/date_entry.hpp"
#include "domain/date_entry_store.hpp"
#include "domain/date_period.hpp"
#include "domain/locale_format.hpp"
#include "domain/state_topics.hpp"
#include "presentation/date_panel.hpp"

namespace {

using Entries = std::vector<std::size_t>;

constexpr int kNumberColumn = 2;

DateEntry EntryInJanuary(int year, int number) {
  DateEntry entry;
  entry.SetDateInterval(
      DatePeriod(Date::FromYmd(year, 1, 1), Date::FromYmd(year, 1, 10)));
  entry.SetNumber(number);
  return entry;
}

// Three entries in three rows, shown, and what the panel reports.
class ShownEntries {
 public:
  ShownEntries() {
    panel_.ReceiveDateCategories({DateCategory("Default")});
    panel_.ReceiveDateEntries({EntryInJanuary(2001, 0), EntryInJanuary(2002, 1),
                               EntryInJanuary(2003, 2)});
    QObject::connect(&panel_, &DateTablePanel::SelectedEntriesChanged,
                     [this](const Entries& entries) { reported = entries; });
    constexpr int kWidth = 700;
    constexpr int kHeight = 400;
    panel_.resize(kWidth, kHeight);
    panel_.show();
  }

  DateTablePanel& Panel() { return panel_; }

  void ClickRow(int row, Qt::KeyboardModifiers modifiers = {}) {
    QTableWidget& table = Table();
    const QRect cell =
        table.visualRect(table.model()->index(row, kNumberColumn));
    QTest::mouseClick(table.viewport(), Qt::LeftButton, modifiers,
                      cell.center());
  }

  void Click(const QString& label) {
    for (QAbstractButton* button : panel_.findChildren<QAbstractButton*>()) {
      if (button->text() == label) {
        QTest::mouseClick(button, Qt::LeftButton);
        return;
      }
    }
    FAIL() << "no button labelled " << label.toStdString();
  }

  [[nodiscard]] std::vector<int> SelectedRows() {
    std::vector<int> rows;
    for (const QModelIndex& index : Table().selectionModel()->selectedRows()) {
      rows.push_back(index.row());
    }
    std::ranges::sort(rows);
    return rows;
  }

  [[nodiscard]] QString Cell(int row, int column) {
    return Table().item(row, column)->text();
  }

  [[nodiscard]] int CurrentRow() { return Table().currentRow(); }

  std::optional<Entries> reported;

 private:
  QTableWidget& Table() { return *panel_.findChild<QTableWidget*>(); }

  LocaleFormatter locale_formatter_{"de_CH"};
  DateTablePanel panel_{nullptr, locale_formatter_};
};

DateEntry EntryInCategory(int year, int category) {
  DateEntry entry = EntryInJanuary(year, 0);
  entry.SetCategory(category);
  return entry;
}

// The panel between the two stores, wired as the binder does it.
class EntriesInCategories {
 public:
  EntriesInCategories() {
    QObject::connect(&panel_, &DateTablePanel::DateEntriesEdited,
                     [this](const std::vector<DateEntry>& entries) {
                       entry_store_.ReceiveDateEntries(entries);
                     });
    QObject::connect(&entries_topic_, &domain::DateEntriesTopic::Published,
                     [this](const std::vector<DateEntry>& entries) {
                       panel_.ReceiveDateEntries(entries);
                     });
    QObject::connect(&categories_topic_,
                     &domain::DateCategoriesTopic::Published,
                     [this](const std::vector<DateCategory>& categories) {
                       entry_store_.ReceiveDateCategories(categories);
                       panel_.ReceiveDateCategories(categories);
                     });
    category_store_.ReceiveDateCategories(
        {DateCategory("Default"), DateCategory("Work"), DateCategory("Home")});
    entry_store_.ReceiveDateEntries({EntryInCategory(2001, 0),
                                     EntryInCategory(2002, 1),
                                     EntryInCategory(2003, 2)});
  }

  void RenameCategory(std::size_t number, const std::string& name) {
    std::vector<DateCategory> categories = category_store_.Get().Items();
    categories[number].SetName(name);
    category_store_.ReceiveDateCategories(categories);
  }

  void DeleteCategory(std::ptrdiff_t number) {
    std::vector<DateCategory> categories = category_store_.Get().Items();
    categories.erase(categories.begin() + number);
    category_store_.ReceiveDateCategories(categories);
  }

  void TypeFromDate(int row, const QString& text) {
    Table().item(row, kFromColumn)->setText(text);
  }

  void TypeToDate(int row, const QString& text) {
    Table().item(row, kToColumn)->setText(text);
  }

  [[nodiscard]] QString FromFault(int row) {
    return Table().item(row, kFromColumn)->toolTip();
  }

  [[nodiscard]] QString ToFault(int row) {
    return Table().item(row, kToColumn)->toolTip();
  }

  [[nodiscard]] QString ShownToDate(int row) {
    return Table().item(row, kToColumn)->text();
  }

  DateTablePanel& Panel() { return panel_; }

  QTableWidget& Table() { return *panel_.findChild<QTableWidget*>(); }

  // Types into a cell the way a person does and ends the edit with `key`.
  void EnterFromDate(int row, const QString& text, Qt::Key key) {
    panel_.show();
    ASSERT_TRUE(QTest::qWaitForWindowActive(&panel_));
    Table().selectRow(row);
    Table().setCurrentCell(row, kFromColumn);
    Table().edit(Table().currentIndex());
    TypeIntoOpenCell(text, key);
  }

  static void TypeIntoOpenCell(const QString& text, Qt::Key key) {
    auto* editor = qobject_cast<QLineEdit*>(QApplication::focusWidget());
    ASSERT_NE(editor, nullptr);
    editor->selectAll();
    QTest::keyClicks(editor, text);
    QTest::keyClick(editor, key);
    QCoreApplication::processEvents();
  }

  void ReplaceEntries(const std::vector<DateEntry>& entries) {
    entry_store_.ReceiveDateEntries(entries);
  }

  // The years of the rows, 0 for a row without a readable date.
  [[nodiscard]] std::vector<int> ShownYears() {
    std::vector<int> years;
    for (int row = 0; row < Table().rowCount(); ++row) {
      years.push_back(
          locale_formatter_
              .Parse(Table().item(row, kFromColumn)->text().toStdString())
              .Year());
    }
    return years;
  }

  [[nodiscard]] QString ShownCategory(int row) {
    return Table().item(row, kCategoryColumn)->text();
  }

  // The category of every entry in the store, in the order of the years.
  [[nodiscard]] std::vector<int> Categories() const {
    std::vector<int> categories;
    for (const DateEntry& entry : entry_store_.Get().Items()) {
      categories.push_back(entry.GetCategory());
    }
    return categories;
  }

 private:
  static constexpr int kFromColumn = 0;
  static constexpr int kToColumn = 1;
  static constexpr int kCategoryColumn = 3;

  domain::DateEntriesTopic entries_topic_;
  domain::DateCategoriesTopic categories_topic_;
  DateEntryStore entry_store_{entries_topic_};
  DateCategoryStore category_store_{categories_topic_};
  LocaleFormatter locale_formatter_{"de_CH"};
  DateTablePanel panel_{nullptr, locale_formatter_};
};

}  // namespace

TEST(DateTablePanelSelectionTest, SelectedRowsReportTheirEntries) {
  ShownEntries shown;
  shown.ClickRow(0);
  shown.ClickRow(2, Qt::ControlModifier);

  EXPECT_EQ(shown.reported, (Entries{0, 2}));
}

TEST(DateTablePanelSelectionTest, AHalfTypedRowIsNoEntry) {
  ShownEntries shown;
  shown.ClickRow(0);
  shown.Click("Add Row");
  EXPECT_EQ(shown.reported, Entries{});

  shown.ClickRow(0);
  shown.ClickRow(2, Qt::ControlModifier);
  EXPECT_EQ(shown.reported, (Entries{0, 1}));
}

TEST(DateTablePanelSelectionTest, ReceivedEntriesSelectTheirRowsQuietly) {
  ShownEntries shown;
  shown.reported.reset();
  shown.Panel().ReceiveSelectedEntries({1, 2});

  EXPECT_EQ(shown.SelectedRows(), (std::vector<int>{1, 2}));
  EXPECT_FALSE(shown.reported.has_value());
}

TEST(DateTablePanelPreviewTest, ADraggedEntryShowsWhereItStands) {
  ShownEntries shown;
  bool edited = false;
  QObject::connect(&shown.Panel(), &DateTablePanel::DateEntriesEdited,
                   [&edited](const std::vector<DateEntry>&) { edited = true; });

  shown.Panel().ReceiveDateEntryPreview(
      {.entry = 1,
       .period =
           DatePeriod(Date::FromYmd(2001, 1, 12), Date::FromYmd(2001, 1, 15))});

  EXPECT_EQ(shown.Cell(1, 0), "12.01.2001");
  EXPECT_EQ(shown.Cell(1, 1), "14.01.2001");
  EXPECT_EQ(shown.Cell(1, 4), "3");
  EXPECT_EQ(shown.Cell(0, 5), "2");
  EXPECT_EQ(shown.Cell(1, 5), "716");
  EXPECT_FALSE(edited);
}

// The rows keep their order during a drag, the free days follow the dates.
TEST(DateTablePanelPreviewTest, ADragPastAnotherEntryCountsItsFreeDays) {
  ShownEntries shown;

  shown.Panel().ReceiveDateEntryPreview(
      {.entry = 0,
       .period =
           DatePeriod(Date::FromYmd(2002, 1, 12), Date::FromYmd(2002, 1, 15))});

  EXPECT_EQ(shown.Cell(1, 5), "2");
  EXPECT_EQ(shown.Cell(0, 5), "351");
  EXPECT_EQ(shown.Cell(2, 5), "");
}

// The bus hands the panel's own selection straight back, translated by a
// scene that may not know a new entry yet; the panel must not take it.
TEST(DateTablePanelSelectionTest, ThePanelIgnoresTheEchoOfItsOwnSelection) {
  ShownEntries shown;
  QObject::connect(
      &shown.Panel(), &DateTablePanel::SelectedEntriesChanged,
      [&shown](const Entries&) { shown.Panel().ReceiveSelectedEntries({}); });
  shown.ClickRow(1);

  EXPECT_EQ(shown.SelectedRows(), std::vector<int>{1});
}

// Regression: the selection stayed on the row, so "Delete Row" hit whichever
// entry had moved there.
TEST(DateTablePanelSelectionTest, TheSelectionFollowsItsEntry) {
  ShownEntries shown;
  shown.ClickRow(1);

  shown.Panel().ReceiveDateEntries(
      {EntryInJanuary(1999, 0), EntryInJanuary(2000, 1),
       EntryInJanuary(2001, 2), EntryInJanuary(2002, 3),
       EntryInJanuary(2003, 4)});
  QCoreApplication::processEvents();

  EXPECT_EQ(shown.SelectedRows(), std::vector<int>{3});
  EXPECT_EQ(shown.reported, Entries{3});
  EXPECT_EQ(shown.CurrentRow(), 3);
}

TEST(DateTablePanelSelectionTest, OfEqualPeriodsTheSameOneStaysSelected) {
  ShownEntries shown;
  shown.Panel().ReceiveDateEntries(
      {EntryInJanuary(2001, 0), EntryInJanuary(2001, 1)});
  shown.ClickRow(1);

  shown.Panel().ReceiveDateEntries(
      {EntryInJanuary(2000, 0), EntryInJanuary(2001, 1),
       EntryInJanuary(2001, 2), EntryInJanuary(2001, 3)});

  EXPECT_EQ(shown.SelectedRows(), std::vector<int>{2});
}

TEST(DateTablePanelSelectionTest, AnEntryThatIsGoneLeavesTheSelection) {
  ShownEntries shown;
  shown.ClickRow(0);
  shown.ClickRow(1, Qt::ControlModifier);

  shown.Panel().ReceiveDateEntries(
      {EntryInJanuary(2002, 0), EntryInJanuary(2003, 1)});

  EXPECT_EQ(shown.SelectedRows(), std::vector<int>{0});
}

TEST(DateTablePanelSelectionTest, AHalfTypedRowStaysSelected) {
  ShownEntries shown;
  shown.Click("Add Row");
  ASSERT_EQ(shown.SelectedRows(), std::vector<int>{3});

  shown.Panel().ReceiveDateEntries(
      {EntryInJanuary(2000, 0), EntryInJanuary(2001, 1),
       EntryInJanuary(2002, 2), EntryInJanuary(2003, 3)});

  EXPECT_EQ(shown.SelectedRows(), std::vector<int>{3});
}

TEST(DateTablePanelSelectionTest, AnUntickedSyncBoxNeitherReportsNorFollows) {
  ShownEntries shown;
  shown.Click("Sync with calendar");
  shown.reported.reset();

  shown.ClickRow(1);
  shown.Panel().ReceiveSelectedEntries({2});

  EXPECT_FALSE(shown.reported.has_value());
  EXPECT_EQ(shown.SelectedRows(), std::vector<int>{1});
}

TEST(DateTablePanelSelectionTest, TickingTheSyncBoxReportsTheSelection) {
  ShownEntries shown;
  shown.Click("Sync with calendar");
  shown.ClickRow(2);

  shown.Click("Sync with calendar");

  EXPECT_EQ(shown.reported, Entries{2});
}

TEST(DateTablePanelCategoryTest, RenamingACategoryKeepsItsEntries) {
  EntriesInCategories shown;

  shown.RenameCategory(1, "Office");

  EXPECT_EQ(shown.Categories(), (std::vector<int>{0, 1, 2}));
  EXPECT_EQ(shown.ShownCategory(1), "Office");
}

TEST(DateTablePanelCategoryTest, DeletingACategoryMovesItsEntriesToTheDefault) {
  EntriesInCategories shown;

  shown.DeleteCategory(1);

  EXPECT_EQ(shown.Categories(), (std::vector<int>{0, 0, 1}));
  EXPECT_EQ(shown.ShownCategory(2), "Home");
}

TEST(DateTablePanelCategoryTest, EntriesOfEquallyNamedCategoriesStayApart) {
  EntriesInCategories shown;

  shown.RenameCategory(1, "Home");
  EXPECT_EQ(shown.Categories(), (std::vector<int>{0, 1, 2}));

  shown.DeleteCategory(1);
  EXPECT_EQ(shown.Categories(), (std::vector<int>{0, 0, 1}));
}

TEST(DateTablePanelCategoryTest, ACorrectedDateFindsItsCategoryAgain) {
  EntriesInCategories shown;

  shown.TypeFromDate(1, "no date");
  ASSERT_EQ(shown.Categories(), (std::vector<int>{0, 2}));
  shown.TypeFromDate(1, "01.01.2002");

  EXPECT_EQ(shown.Categories(), (std::vector<int>{0, 1, 2}));
}

// Regression: the entry shrank to a single day and the text disappeared.
TEST(DateTablePanelDateTest, AnUnreadableToDateStaysAsTyped) {
  EntriesInCategories shown;

  shown.TypeToDate(1, "32.01.2002");

  EXPECT_EQ(shown.ShownToDate(1), "32.01.2002");
  EXPECT_EQ(shown.Categories(), (std::vector<int>{0, 2}));
}

TEST(DateTablePanelDateTest, ABlankToDateBecomesTheFromDate) {
  EntriesInCategories shown;

  shown.TypeToDate(1, " ");

  EXPECT_EQ(shown.ShownToDate(1), "01.01.2002");
  EXPECT_EQ(shown.Categories(), (std::vector<int>{0, 1, 2}));
}

// The edit moves the entry of 2001 behind the one of 2003.
TEST(DateTablePanelDateTest, AnEditedEntryKeepsTheSelectionAndTheCurrentCell) {
  EntriesInCategories shown;
  shown.TypeToDate(0, "10.01.2005");

  shown.EnterFromDate(0, "01.01.2004", Qt::Key_Return);

  EXPECT_EQ(shown.ShownYears(), (std::vector<int>{2002, 2003, 2004}));
  // Qt commits a Return through the event loop, and the cell follows after it.
  EXPECT_TRUE(QTest::qWaitFor([&] { return shown.Table().currentRow() == 2; }));
  EXPECT_TRUE(shown.Table().item(2, 0)->isSelected());
  EXPECT_FALSE(shown.Table().item(0, 0)->isSelected());
}

// Regression: Tab went on in the row the entry had left, so the to-date typed
// next belonged to another entry.
TEST(DateTablePanelDateTest, TabGoesOnInTheRowTheEntryMovedTo) {
  EntriesInCategories shown;
  shown.TypeToDate(0, "10.01.2005");

  shown.EnterFromDate(0, "01.01.2004", Qt::Key_Tab);
  shown.TypeIntoOpenCell("05.01.2004", Qt::Key_Return);

  EXPECT_EQ(shown.ShownYears(), (std::vector<int>{2002, 2003, 2004}));
  EXPECT_EQ(shown.ShownToDate(2), "05.01.2004");
  EXPECT_EQ(shown.ShownToDate(0), "09.01.2002");
}

TEST(DateTablePanelMarkTest, TheCellAtFaultSaysWhy) {
  EntriesInCategories shown;

  shown.TypeFromDate(0, "no date");
  EXPECT_TRUE(shown.FromFault(0).startsWith("This is not a date."))
      << shown.FromFault(0).toStdString();
  EXPECT_EQ(shown.ToFault(0), "");

  shown.TypeFromDate(0, "");
  EXPECT_TRUE(shown.FromFault(0).startsWith("The first day is missing."));

  shown.TypeFromDate(0, "11.01.2001");
  EXPECT_EQ(shown.FromFault(0), "");
  EXPECT_TRUE(shown.ToFault(0).startsWith("The entry ends before it begins."));

  shown.TypeToDate(1, "32.01.2002");
  EXPECT_TRUE(shown.ToFault(1).startsWith("This is not a date."));
}

TEST(DateTablePanelMarkTest, ACorrectedDateTakesTheMarkAway) {
  EntriesInCategories shown;
  shown.TypeFromDate(0, "11.01.2001");
  ASSERT_NE(shown.ToFault(0), "");

  shown.TypeFromDate(0, "02.01.2001");

  EXPECT_EQ(shown.FromFault(0), "");
  EXPECT_EQ(shown.ToFault(0), "");
}

TEST(DateTablePanelMarkTest, ARowWithoutDatesIsNoError) {
  EntriesInCategories shown;

  shown.TypeFromDate(0, "");
  shown.TypeToDate(0, "");

  EXPECT_EQ(shown.FromFault(0), "");
  EXPECT_EQ(shown.ToFault(0), "");
}

// Regression: the invalid row of one project stood between the entries of the
// next one.
TEST(DateTablePanelDateTest, RemovedInvalidRowsLeaveTheEntriesAlone) {
  EntriesInCategories shown;
  shown.TypeFromDate(1, "no date");
  shown.ReplaceEntries({EntryInCategory(2011, 0), EntryInCategory(2012, 0),
                        EntryInCategory(2013, 0)});
  ASSERT_EQ(shown.ShownYears().size(), 4U);

  shown.Panel().RemoveInvalidRows();

  EXPECT_EQ(shown.ShownYears(), (std::vector<int>{2011, 2012, 2013}));
  EXPECT_EQ(shown.Categories(), (std::vector<int>{0, 0, 0}));
}

TEST(DateTablePanelColumnsTest, TheColumnsFitTheirContentAfterEveryChange) {
  ShownEntries shown;
  auto& table = *shown.Panel().findChild<QTableWidget*>();
  const auto fits = [&table] {
    const int shown_width = table.columnWidth(0);
    table.resizeColumnToContents(0);
    return table.columnWidth(0) == shown_width;
  };
  constexpr int kTooNarrowPx = 20;

  QCoreApplication::processEvents();
  EXPECT_TRUE(fits());

  table.setColumnWidth(0, kTooNarrowPx);
  shown.Panel().ReceiveDateEntries({EntryInJanuary(2011, 0)});
  QCoreApplication::processEvents();
  EXPECT_EQ(table.horizontalHeader()->length(), table.viewport()->width());
  EXPECT_TRUE(fits());
}

// Read back out of its text, 10 January would turn into 1 October.
TEST(DateTablePanelLocaleTest, ANewLocaleSpellsTheSameDatesAnew) {
  LocaleFormatter formatter("de_CH");
  DateTablePanel panel(nullptr, formatter);
  auto& table = *panel.findChild<QTableWidget*>();
  DateEntry entry;
  entry.SetDateInterval(
      DatePeriod(Date::FromYmd(2030, 1, 10), Date::FromYmd(2030, 1, 12)));
  panel.ReceiveDateCategories({DateCategory("Default")});
  panel.ReceiveDateEntries({entry, entry});
  table.item(1, 0)->setText("no date");
  std::vector<DateEntry> reported;
  QObject::connect(&panel, &DateTablePanel::DateEntriesEdited,
                   [&reported](const std::vector<DateEntry>& entries) {
                     reported = entries;
                   });

  formatter.UseLocale("en_US");
  panel.ReceiveLocaleConfig({});

  EXPECT_EQ(table.item(0, 0)->text(), "1/10/2030");
  EXPECT_EQ(table.item(0, 1)->text(), "1/11/2030");
  EXPECT_EQ(table.item(1, 0)->text(), "no date");
  EXPECT_TRUE(table.item(1, 0)->toolTip().contains("12/31/2024"));
  EXPECT_TRUE(reported.empty());

  table.item(0, 1)->setText("1/20/2030");
  ASSERT_EQ(reported.size(), 1U);
  EXPECT_EQ(reported[0].GetDateInterval(),
            DatePeriod(Date::FromYmd(2030, 1, 10), Date::FromYmd(2030, 1, 21)));
}
