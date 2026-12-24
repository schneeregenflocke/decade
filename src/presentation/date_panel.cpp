#include "date_panel.hpp"

#include <QtCore/qtmetamacros.h>

#include <QtCore/QAbstractItemModel>
#include <QtCore/QHashFunctions>
#include <QtCore/QItemSelection>
#include <QtCore/QItemSelectionModel>
#include <QtCore/QObject>
#include <QtCore/QPointer>
#include <QtCore/Qt>
#include <QtWidgets/QAbstractItemView>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QTableWidgetItem>
#include <QtWidgets/QWidget>
#include <algorithm>
#include <cstddef>
#include <ranges>
#include <string>
#include <vector>

#include "../domain/date.hpp"
#include "../domain/date_category.hpp"
#include "../domain/date_entry.hpp"
#include "../domain/date_format.hpp"
#include "../domain/date_period.hpp"
#include "../domain/detail/reentry_guard.hpp"
#include "make_owned.hpp"
#include "table_panel_base.hpp"

DateTablePanel::DateTablePanel(QWidget* parent,
                               LocaleDateFormatter& date_format)
    : TablePanelBase(parent, QAbstractItemView::ExtendedSelection),
      date_format_(date_format) {
  InitColumns({
      {.label = "From Date", .editable = true},
      {.label = "To Date", .editable = true},
      {.label = "Number", .editable = false},
      {.label = "Category", .editable = false},
      {.label = "Duration", .editable = false},
      {.label = "Duration to next", .editable = false},
  });

  auto* select_category_control = MakeOwned<QComboBox>(this);
  select_category_control_ = select_category_control;
  select_category_control->setToolTip(
      "Moves every selected row into the chosen category.");
  auto* select_category_label = MakeOwned<QLabel>("Assign category:", this);
  select_category_label->setBuddy(select_category_control);

  auto* sync_selection_control =
      MakeOwned<QCheckBox>("Sync with calendar", this);
  sync_selection_control_ = sync_selection_control;
  sync_selection_control->setChecked(true);
  sync_selection_control->setToolTip(
      "Selects the bars of the selected rows in the calendar, and the rows of "
      "the bars selected there.");

  BuildTableLayout(
      {select_category_label, select_category_control, sync_selection_control});

  connect(table(), &QTableWidget::itemChanged, this,
          [this](QTableWidgetItem* item) { OnItemChanged(item); });
  connect(table(), &QTableWidget::itemSelectionChanged, this, [this] {
    UpdateDeleteButton();
    if (!filling_) {
      SendSelectedEntries();
    }
  });
  connect(sync_selection_control, &QCheckBox::toggled, this,
          [this] { SendSelectedEntries(); });
  connect(add_button(), &QPushButton::clicked, this, [this] { OnAdd(); });
  connect(delete_button(), &QPushButton::clicked, this, [this] { OnDelete(); });
  connect(select_category_control, &QComboBox::activated, this,
          [this](int index) { OnCategoryChosen(index); });
}

void DateTablePanel::ReceiveDateEntries(
    const std::vector<DateEntry>& date_entries) {
  const domain::detail::ScopedReentryFlag guard(filling_);
  const bool was_empty = table()->rowCount() == 0;

  auto valid_rows_list = BuildValidRowsList();

  const auto change_row_number = static_cast<int>(date_entries.size()) -
                                 static_cast<int>(valid_rows_list.size());

  for (int index = 0; index < change_row_number; ++index) {
    const int append_index = table()->rowCount();
    InsertRow(append_index);
    valid_rows_list.push_back(append_index);
  }

  for (int index = change_row_number; index < 0; ++index) {
    RemoveRow(valid_rows_list.back());
    valid_rows_list.pop_back();
  }

  for (std::size_t index = 0; index < valid_rows_list.size(); ++index) {
    const int row = valid_rows_list[index];
    const DateEntry& entry = date_entries[index];

    SetCellText(row, ColumnIndex(Columns::first_date),
                date_format_.Format(entry.GetDateInterval().Begin()));

    // The to-column shows the inclusive last day; a single-day period
    // (length 1) shows an empty to-date.
    std::string second_date;
    if (entry.GetDateInterval().LengthDays() > 1) {
      second_date = date_format_.Format(entry.GetDateInterval().Last());
    }
    SetCellText(row, ColumnIndex(Columns::second_date), second_date);

    SetCellText(row, ColumnIndex(Columns::number),
                std::to_string(entry.GetNumber() + 1));

    ShowCategory(row, entry.GetCategory());

    SetCellText(row, ColumnIndex(Columns::duration),
                std::to_string(entry.GetDateInterval().LengthDays()));

    // The inter-interval (end_i, begin_{i+1}) is half-open as well, so its
    // length is exactly the number of free days between the two entries.
    const bool has_next = (index + 1) < date_entries.size();
    SetCellText(row, ColumnIndex(Columns::duration_to_next),
                has_next
                    ? std::to_string(entry.GetDateInterInterval().LengthDays())
                    : std::string{});
  }
  FitColumnsOnFirstFill(was_empty);
  // The entries moved under the rows, so the calendar learns the new ones.
  SendSelectedEntries();
}

void DateTablePanel::ReceiveDateCategories(
    const std::vector<DateCategory>& date_categories) {
  const DateCategories previous = date_categories_;
  date_categories_.Assign(date_categories);
  {
    const domain::detail::ScopedReentryFlag guard(filling_);
    for (int row = 0; row < table()->rowCount(); ++row) {
      if (RowHoldsPeriod(row)) {
        // The store renumbers its entries and sends them, before or after this.
        ShowCategory(row, CategoryNumber(row));
      } else {
        KeepCategory(row, previous.NumberAfterEdit(CategoryNumber(row),
                                                   date_categories_));
      }
    }
  }

  const QSignalBlocker blocker(select_category_control_);
  select_category_control_->clear();
  for (const std::string& name : date_categories_.GetDateCategoryNames()) {
    select_category_control_->addItem(QString::fromStdString(name));
  }
  select_category_control_->setCurrentIndex(0);
}

void DateTablePanel::ReceiveSelectedEntries(
    const std::vector<std::size_t>& entries) {
  if (!SyncsSelection() || sending_selection_) {
    return;
  }
  const std::vector<int> valid_rows = ValidRows();
  std::vector<int> rows;
  for (const std::size_t entry : entries) {
    if (entry < valid_rows.size()) {
      rows.push_back(valid_rows[entry]);
    }
  }
  {
    const domain::detail::ScopedReentryFlag guard(filling_);
    SelectRows(rows);
  }
  UpdateDeleteButton();
}

void DateTablePanel::SendDateEntries() {
  std::vector<DateEntry> date_entries;

  for (const int row : BuildValidRowsList()) {
    const auto begin_date =
        GetDateByCell({.row = row, .column = Columns::first_date});
    const auto last_date =
        GetDateByCell({.row = row, .column = Columns::second_date});

    const DatePeriod date_interval =
        PeriodFromInclusiveDates(begin_date, last_date);
    if (date_interval.IsNull()) {
      continue;
    }

    DateEntry date_entry;
    date_entry.SetDateInterval(date_interval);
    date_entry.SetCategory(CategoryNumber(row));
    date_entries.push_back(date_entry);
  }

  emit DateEntriesEdited(date_entries);
}

void DateTablePanel::UpdateDeleteButton() {
  delete_button()->setEnabled(!SelectedRows().empty());
}

bool DateTablePanel::RowHoldsPeriod(int row) {
  const auto begin_date =
      GetDateByCell({.row = row, .column = Columns::first_date});
  const auto last_date =
      GetDateByCell({.row = row, .column = Columns::second_date});
  return !PeriodFromInclusiveDates(begin_date, last_date).IsNull();
}

std::vector<int> DateTablePanel::ValidRows() {
  std::vector<int> valid_rows;
  for (int row = 0; row < table()->rowCount(); ++row) {
    if (RowHoldsPeriod(row)) {
      valid_rows.push_back(row);
    }
  }
  return valid_rows;
}

std::vector<int> DateTablePanel::BuildValidRowsList() {
  std::vector<int> valid_rows_list;

  for (int row = 0; row < table()->rowCount(); ++row) {
    if (RowHoldsPeriod(row)) {
      valid_rows_list.push_back(row);
      continue;
    }

    SetCellText(row, ColumnIndex(Columns::number), "");
    SetCellText(row, ColumnIndex(Columns::category), "");
    SetCellText(row, ColumnIndex(Columns::duration), "");
    SetCellText(row, ColumnIndex(Columns::duration_to_next), "");
  }

  return valid_rows_list;
}

std::vector<int> DateTablePanel::SelectedRows() const {
  std::vector<int> rows;
  for (const auto& index : table()->selectionModel()->selectedRows()) {
    rows.push_back(index.row());
  }
  std::ranges::sort(rows);
  return rows;
}

bool DateTablePanel::SyncsSelection() const {
  return sync_selection_control_ != nullptr &&
         sync_selection_control_->isChecked();
}

void DateTablePanel::SendSelectedEntries() {
  if (!SyncsSelection()) {
    return;
  }
  const std::vector<int> valid_rows = ValidRows();
  std::vector<std::size_t> entries;
  for (const int row : SelectedRows()) {
    if (const auto found = std::ranges::lower_bound(valid_rows, row);
        found != valid_rows.end() && *found == row) {
      entries.push_back(static_cast<std::size_t>(found - valid_rows.begin()));
    }
  }
  const domain::detail::ScopedReentryFlag guard(sending_selection_);
  emit SelectedEntriesChanged(entries);
}

void DateTablePanel::SelectRows(const std::vector<int>& rows) {
  QItemSelection selection;
  const int last_column = table()->columnCount() - 1;
  for (const int row : rows) {
    selection.select(table()->model()->index(row, 0),
                     table()->model()->index(row, last_column));
  }
  table()->selectionModel()->select(selection,
                                    QItemSelectionModel::ClearAndSelect);
  if (!rows.empty()) {
    table()->scrollTo(table()->model()->index(rows.front(), 0));
  }
}

void DateTablePanel::InsertRow(int row) {
  table()->insertRow(row);
  FillEmptyRow(row);
  ShowCategory(row, 0);
}

void DateTablePanel::RemoveRow(int row) {
  // Guard against an out-of-range row instead of throwing: this runs inside a
  // Qt event handler, where an escaping exception would tear down the app.
  if (row < 0 || row >= table()->rowCount()) {
    return;
  }
  table()->removeRow(row);
}

Date DateTablePanel::GetDateByCell(CellIndex cell) {
  return date_format_.Parse(CellText(cell.row, ColumnIndex(cell.column)));
}

void DateTablePanel::ShowCategory(int row, int number) {
  const bool known = number >= 0 && number <= date_categories_.GetCategoryMax();
  SetCellText(row, ColumnIndex(Columns::category),
              date_categories_.GetName(known ? number : 0));
  KeepCategory(row, number);
}

void DateTablePanel::KeepCategory(int row, int number) {
  table()
      ->item(row, ColumnIndex(Columns::category))
      ->setData(kCategoryNumberRole, number);
}

int DateTablePanel::CategoryNumber(int row) const {
  return table()
      ->item(row, ColumnIndex(Columns::category))
      ->data(kCategoryNumberRole)
      .toInt();
}

void DateTablePanel::OnItemChanged(const QTableWidgetItem* item) {
  if (filling_ || item == nullptr) {
    return;
  }
  const int column = item->column();
  if (column != ColumnIndex(Columns::first_date) &&
      column != ColumnIndex(Columns::second_date)) {
    return;
  }

  // A parseable date gets written back in the canonical spelling; anything
  // else stays as typed, so the user sees what they wrote.
  const std::string edited_string = item->text().toStdString();
  const Date edited_date = date_format_.Parse(edited_string);
  if (edited_date.IsValid()) {
    const domain::detail::ScopedReentryFlag guard(filling_);
    SetCellText(item->row(), column, date_format_.Format(edited_date));
  }

  SendDateEntries();
}

void DateTablePanel::OnAdd() {
  const std::vector<int> selections = SelectedRows();
  const int insert_row =
      selections.empty() ? table()->rowCount() : selections.back() + 1;

  {
    const domain::detail::ScopedReentryFlag guard(filling_);
    InsertRow(insert_row);
  }
  table()->selectRow(insert_row);
  table()->scrollToItem(
      table()->item(insert_row, ColumnIndex(Columns::first_date)));
  UpdateDeleteButton();
}

void DateTablePanel::OnDelete() {
  const std::vector<int> selections = SelectedRows();
  if (selections.empty()) {
    return;
  }
  const int post_remove_select = selections.front();

  {
    const domain::detail::ScopedReentryFlag guard(filling_);
    for (const int row : std::views::reverse(selections)) {
      RemoveRow(row);
    }
  }

  if (table()->rowCount() > 0) {
    table()->selectRow(post_remove_select < table()->rowCount()
                           ? post_remove_select
                           : post_remove_select - 1);
  }

  UpdateDeleteButton();
  SendDateEntries();
}

void DateTablePanel::OnCategoryChosen(int category_number) {
  {
    const domain::detail::ScopedReentryFlag guard(filling_);
    for (const int row : SelectedRows()) {
      ShowCategory(row, category_number);
    }
  }
  SendDateEntries();
}
