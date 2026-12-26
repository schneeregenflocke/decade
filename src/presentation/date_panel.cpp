#include "date_panel.hpp"

#include <QtCore/qtmetamacros.h>

#include <QtCore/QAbstractItemModel>
#include <QtCore/QHashFunctions>
#include <QtCore/QItemSelection>
#include <QtCore/QItemSelectionModel>
#include <QtCore/QObject>
#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtCore/QTimer>
#include <QtCore/QVariant>
#include <QtCore/Qt>
#include <QtGui/QColor>
#include <QtWidgets/QAbstractItemView>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QStyle>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QTableWidgetItem>
#include <QtWidgets/QWidget>
#include <algorithm>
#include <cstddef>
#include <map>
#include <optional>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

#include "../domain/date.hpp"
#include "../domain/date_category.hpp"
#include "../domain/date_entry.hpp"
#include "../domain/date_entry_list.hpp"
#include "../domain/date_entry_preview.hpp"
#include "../domain/date_period.hpp"
#include "../domain/detail/reentry_guard.hpp"
#include "../domain/locale_config.hpp"
#include "../domain/locale_format.hpp"
#include "make_owned.hpp"
#include "table_panel_base.hpp"

namespace {

// The entry a row holds, as its index among the entries.
std::optional<std::size_t> EntryInRow(const std::vector<int>& valid_rows,
                                      int row) {
  const auto found = std::ranges::lower_bound(valid_rows, row);
  if (found == valid_rows.end() || *found != row) {
    return std::nullopt;
  }
  return static_cast<std::size_t>(found - valid_rows.begin());
}

// Where each of the periods stands among the entries, nothing for one that is
// gone. An entry carries no identity, but the store sorts stably, so of equal
// periods the n-th stays the n-th.
std::vector<std::optional<std::size_t>> FindAgain(
    const std::vector<DatePeriod>& periods,
    const std::vector<DateEntry>& entries) {
  std::multimap<DatePeriod, std::size_t> unclaimed;
  for (std::size_t index = 0; index < entries.size(); ++index) {
    unclaimed.emplace(entries[index].GetDateInterval(), index);
  }
  std::vector<std::optional<std::size_t>> found_again;
  found_again.reserve(periods.size());
  for (const DatePeriod& period : periods) {
    const auto first = unclaimed.lower_bound(period);
    if (first == unclaimed.end() || first->first != period) {
      found_again.emplace_back();
      continue;
    }
    found_again.emplace_back(first->second);
    unclaimed.erase(first);
  }
  return found_again;
}

}  // namespace

DateTablePanel::DateTablePanel(QWidget* parent,
                               LocaleFormatter& locale_formatter)
    : TablePanelBase(parent, QAbstractItemView::ExtendedSelection),
      locale_formatter_(locale_formatter) {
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

  auto valid_rows_list = BuildValidRowsList();
  const FollowedEntries followed = Follow(valid_rows_list, date_entries);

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

    ShowPeriod(row, entry.GetDateInterval());
    SetCellText(row, ColumnIndex(Columns::number),
                std::to_string(entry.GetNumber() + 1));
    ShowCategory(row, entry.GetCategory());
  }
  ShowDurationsToNext(valid_rows_list, date_entries);
  SelectAgain(followed, valid_rows_list);
  // The entries carry new indices, so the calendar learns them.
  SendSelectedEntries();
}

DateTablePanel::FollowedEntries DateTablePanel::Follow(
    const std::vector<int>& valid_rows,
    const std::vector<DateEntry>& date_entries) {
  std::vector<DatePeriod> periods;
  periods.reserve(valid_rows.size());
  for (const int row : valid_rows) {
    periods.push_back(PeriodInRow(row));
  }
  const auto found_again = FindAgain(periods, date_entries);

  FollowedEntries followed;
  for (const int row : SelectedRows()) {
    const auto entry = EntryInRow(valid_rows, row);
    if (!entry) {
      continue;
    }
    if (const auto& again = found_again[*entry]) {
      followed.selected.push_back(*again);
    }
  }
  const int current_row = next_current_row_.value_or(table()->currentRow());
  if (const auto entry = EntryInRow(valid_rows, current_row)) {
    followed.current = found_again[*entry];
  }
  return followed;
}

void DateTablePanel::SelectAgain(const FollowedEntries& followed,
                                 const std::vector<int>& valid_rows) {
  // A half-typed row is no entry and stayed where it was.
  std::vector<int> rows = SelectedRows();
  std::erase_if(rows, [&valid_rows](int row) {
    return EntryInRow(valid_rows, row).has_value();
  });
  for (const std::size_t entry : followed.selected) {
    rows.push_back(valid_rows[entry]);
  }
  SelectRows(rows);
  if (followed.current) {
    MoveCurrentCell(valid_rows[*followed.current]);
  }
}

void DateTablePanel::MoveCurrentCell(int row) {
  const int previous_row = table()->currentRow();
  if (next_current_row_) {
    next_current_row_ = row;
    return;
  }
  if (row == previous_row) {
    return;
  }
  next_current_row_ = row;
  QTimer::singleShot(0, this, [this, previous_row] {
    const int next_row =
        std::exchange(next_current_row_, std::nullopt).value_or(previous_row);
    const QModelIndex current = table()->currentIndex();
    const QModelIndex next = current.siblingAtRow(next_row);
    if (current.row() != previous_row || !next.isValid()) {
      return;
    }
    // Tab went on to the next cell and edits it, still in the previous row.
    const bool is_editing =
        table()->viewport()->isAncestorOf(QApplication::focusWidget());
    if (!is_editing) {
      table()->selectionModel()->setCurrentIndex(next,
                                                 QItemSelectionModel::NoUpdate);
      return;
    }
    table()->selectionModel()->setCurrentIndex(
        next, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    table()->edit(next);
  });
}

void DateTablePanel::ReceiveDateEntryPreview(const DateEntryPreview& preview) {
  const std::vector<int> valid_rows = ValidRows();
  if (preview.entry >= valid_rows.size()) {
    return;
  }
  const domain::detail::ScopedReentryFlag guard(filling_);
  ShowPeriod(valid_rows[preview.entry], preview.period);

  // The dragged entry may have passed others, while its row stays in place.
  std::vector<std::pair<DatePeriod, int>> rows_by_begin;
  rows_by_begin.reserve(valid_rows.size());
  for (const int row : valid_rows) {
    rows_by_begin.emplace_back(PeriodInRow(row), row);
  }
  std::ranges::stable_sort(rows_by_begin, {}, [](const auto& period_and_row) {
    return period_and_row.first.Begin();
  });
  std::vector<int> rows;
  std::vector<DateEntry> entries;
  for (const auto& [period, row] : rows_by_begin) {
    rows.push_back(row);
    entries.emplace_back().SetDateInterval(period);
  }
  DateEntryList previewed;
  previewed.Assign(entries);
  ShowDurationsToNext(rows, previewed.Items());
}

void DateTablePanel::RemoveInvalidRows() {
  const domain::detail::ScopedReentryFlag guard(filling_);
  for (int row = table()->rowCount() - 1; row >= 0; --row) {
    if (PeriodInRow(row).IsNull()) {
      RemoveRow(row);
    }
  }
}

void DateTablePanel::ReceiveDateCategories(
    const std::vector<DateCategory>& date_categories) {
  const DateCategories previous = date_categories_;
  date_categories_.Assign(date_categories);
  {
    const domain::detail::ScopedReentryFlag guard(filling_);
    for (int row = 0; row < table()->rowCount(); ++row) {
      if (!PeriodInRow(row).IsNull()) {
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
  if (!rows.empty()) {
    table()->scrollTo(table()->model()->index(rows.front(), 0));
  }
  UpdateDeleteButton();
}

void DateTablePanel::ReceiveLocaleConfig(
    const LocaleConfig& /*locale_config*/) {
  const domain::detail::ScopedReentryFlag guard(filling_);
  for (int row = 0; row < table()->rowCount(); ++row) {
    for (const Columns column : {Columns::first_date, Columns::second_date}) {
      const CellIndex cell{.row = row, .column = column};
      if (const auto date = DateInCell(cell); date && date->IsValid()) {
        ShowDate(cell, *date);
      }
    }
    MarkDatesAtFault(row);
  }
}

void DateTablePanel::ScrollToEntry(std::size_t entry) {
  const std::vector<int> valid_rows = ValidRows();
  if (entry < valid_rows.size()) {
    table()->scrollTo(table()->model()->index(valid_rows[entry], 0));
  }
}

void DateTablePanel::SendDateEntries() {
  std::vector<DateEntry> date_entries;

  for (const int row : BuildValidRowsList()) {
    DateEntry date_entry;
    date_entry.SetDateInterval(PeriodInRow(row));
    date_entry.SetCategory(CategoryNumber(row));
    date_entries.push_back(date_entry);
  }

  emit DateEntriesEdited(date_entries);
}

void DateTablePanel::ShowPeriod(int row, const DatePeriod& period) {
  ShowDate({.row = row, .column = Columns::first_date}, period.Begin());
  ShowDate({.row = row, .column = Columns::second_date}, period.Last());
  SetCellText(row, ColumnIndex(Columns::duration),
              std::to_string(period.LengthDays()));
}

void DateTablePanel::ShowDurationsToNext(
    const std::vector<int>& rows, const std::vector<DateEntry>& entries) {
  for (std::size_t index = 0; index < rows.size(); ++index) {
    const bool is_last = index + 1 == rows.size();
    SetCellText(rows[index], ColumnIndex(Columns::duration_to_next),
                is_last
                    ? ""
                    : std::to_string(
                          entries[index].GetDateInterInterval().LengthDays()));
  }
}

void DateTablePanel::UpdateDeleteButton() {
  delete_button()->setEnabled(!SelectedRows().empty());
}

DatePeriod DateTablePanel::PeriodInRow(int row) const {
  return PeriodFromInclusiveDates(
      DateInCell({.row = row, .column = Columns::first_date}).value_or(Date()),
      DateInCell({.row = row, .column = Columns::second_date}));
}

std::vector<int> DateTablePanel::ValidRows() const {
  std::vector<int> valid_rows;
  for (int row = 0; row < table()->rowCount(); ++row) {
    if (!PeriodInRow(row).IsNull()) {
      valid_rows.push_back(row);
    }
  }
  return valid_rows;
}

std::vector<int> DateTablePanel::BuildValidRowsList() {
  std::vector<int> valid_rows_list;

  for (int row = 0; row < table()->rowCount(); ++row) {
    if (!PeriodInRow(row).IsNull()) {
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
    if (const auto entry = EntryInRow(valid_rows, row)) {
      entries.push_back(*entry);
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

void DateTablePanel::MarkDatesAtFault(int row) {
  const CellIndex from_cell{.row = row, .column = Columns::first_date};
  const CellIndex to_cell{.row = row, .column = Columns::second_date};
  const std::optional<Date> from = DateInCell(from_cell);
  const std::optional<Date> to = DateInCell(to_cell);
  const auto unreadable = [](const std::optional<Date>& date) {
    return date.has_value() && !date->IsValid();
  };
  const QString not_a_date = "This is not a date. Write it like " +
                             QString::fromStdString(locale_formatter_.Format(
                                 Date::FromYmd(2024, 12, 31))) +
                             ".";

  QString from_fault;
  if (unreadable(from)) {
    from_fault = not_a_date;
  } else if (!from && to) {
    from_fault = "The first day is missing.";
  }
  QString to_fault;
  if (unreadable(to)) {
    to_fault = not_a_date;
  } else if (from_fault.isEmpty() && from && to && *to < *from) {
    to_fault = "The entry ends before it begins.";
  }
  MarkCell(from_cell, from_fault);
  MarkCell(to_cell, to_fault);
}

void DateTablePanel::MarkCell(CellIndex cell, const QString& fault) {
  constexpr QColor kFaultColor(220, 50, 47, 70);
  QTableWidgetItem* item = table()->item(cell.row, ColumnIndex(cell.column));
  if (fault.isEmpty()) {
    item->setBackground({});
    item->setIcon({});
    item->setToolTip({});
    return;
  }
  item->setBackground(kFaultColor);
  // The selection covers the background, and the row just edited is selected.
  item->setIcon(style()->standardIcon(QStyle::SP_MessageBoxWarning));
  item->setToolTip(fault + " The calendar leaves this row out.");
}

void DateTablePanel::ShowDate(CellIndex cell, const Date& date) {
  SetCellText(cell.row, ColumnIndex(cell.column),
              locale_formatter_.Format(date));
  KeepDate(cell, date);
}

void DateTablePanel::KeepDate(CellIndex cell, const Date& date) {
  table()
      ->item(cell.row, ColumnIndex(cell.column))
      ->setData(kDateRole, QVariant::fromValue(date));
}

std::optional<Date> DateTablePanel::DateInCell(CellIndex cell) const {
  const QTableWidgetItem* item =
      table()->item(cell.row, ColumnIndex(cell.column));
  if (item->text().trimmed().isEmpty()) {
    return std::nullopt;
  }
  return item->data(kDateRole).value<Date>();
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
  const CellIndex cell{
      .row = item->row(),
      .column = static_cast<Columns>(column),
  };
  const Date edited_date = locale_formatter_.Parse(item->text().toStdString());
  {
    const domain::detail::ScopedReentryFlag guard(filling_);
    if (edited_date.IsValid()) {
      ShowDate(cell, edited_date);
    } else {
      KeepDate(cell, edited_date);
    }
    MarkDatesAtFault(item->row());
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
