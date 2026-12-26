#ifndef DATE_PANEL_HPP
#define DATE_PANEL_HPP

#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtCore/Qt>
#include <QtWidgets/QAbstractItemView>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QTableWidgetItem>
#include <QtWidgets/QWidget>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "../domain/date.hpp"
#include "../domain/date_category.hpp"
#include "../domain/date_entry.hpp"
#include "../domain/date_entry_preview.hpp"
#include "../domain/date_period.hpp"
#include "../domain/locale_config.hpp"
#include "../domain/locale_format.hpp"
#include "table_panel_base.hpp"

// The panel is the user-facing boundary for date intervals: the "To Date"
// column shows and accepts the *inclusive* end date, while every DateEntry
// sent or received carries the internal half-open period [begin, end). The
// conversion happens exactly here (PeriodFromInclusiveDates on input, Last()
// on display) and nowhere else. A to-date left blank means a single day, and
// the cell then shows that day.
class DateTablePanel : public TablePanelBase {
  Q_OBJECT

 public:
  // `locale_formatter` belongs to the composition root, so the whole
  // application shares one locale configuration.
  DateTablePanel(QWidget* parent, LocaleFormatter& locale_formatter);

  // The selection and the current cell stay with their entries, wherever those
  // now stand; an entry that is gone drops out.
  void ReceiveDateEntries(const std::vector<DateEntry>& date_entries);

  // Shows a dragged entry where it stands for now. The rows keep their order
  // until the entries arrive anew.
  void ReceiveDateEntryPreview(const DateEntryPreview& preview);

  // Clears away the rows that are no entry. Whoever replaces the entries calls
  // it: to the panel alone, replaced entries look like edited ones, and those
  // have to spare a row still being typed.
  void RemoveInvalidRows();

  void ReceiveDateCategories(const std::vector<DateCategory>& date_categories);

  // The calendar's selection, as the date entries in it. The rows follow while
  // the sync box is ticked, without reporting back.
  void ReceiveSelectedEntries(const std::vector<std::size_t>& entries);

  // Spells the dates anew. A text nobody could read stays as typed.
  void ReceiveLocaleConfig(const LocaleConfig& locale_config);

  void ScrollToEntry(std::size_t entry);

 signals:
  void DateEntriesEdited(const std::vector<DateEntry>& date_entries);

  // The date entries of the selected rows, while the sync box is ticked; a
  // half-typed row is no entry and drops out.
  void SelectedEntriesChanged(const std::vector<std::size_t>& entries);

 private:
  enum class Columns : std::uint8_t {
    first_date,
    second_date,
    number,
    category,
    duration,
    duration_to_next,
  };

  struct CellIndex {
    int row{0};
    Columns column{Columns::first_date};
  };

  static constexpr int kCategoryNumberRole = Qt::UserRole;
  static constexpr int kDateRole = Qt::UserRole;

  static constexpr int ColumnIndex(Columns column) {
    return static_cast<int>(column);
  }

  void SendDateEntries();

  // The two dates and the duration.
  void ShowPeriod(int row, const DatePeriod& period);

  // The free days up to the next entry; `rows` show `entries`, in their order.
  void ShowDurationsToNext(const std::vector<int>& rows,
                           const std::vector<DateEntry>& entries);

  void UpdateDeleteButton();

  // Null where the row is no entry: half-typed, or with a date nobody can read.
  [[nodiscard]] DatePeriod PeriodInRow(int row) const;

  // The rows holding a usable period, in ascending order: the row of entry i
  // is the i-th of them.
  [[nodiscard]] std::vector<int> ValidRows() const;

  // ValidRows, and a row that holds no period keeps its two date cells and
  // loses its derived columns.
  std::vector<int> BuildValidRowsList();

  // The entries to select and to work on once new ones fill the rows, as
  // indices among the new ones.
  struct FollowedEntries {
    std::vector<std::size_t> selected;
    std::optional<std::size_t> current;
  };

  [[nodiscard]] FollowedEntries Follow(
      const std::vector<int>& valid_rows,
      const std::vector<DateEntry>& date_entries);

  void SelectAgain(const FollowedEntries& followed,
                   const std::vector<int>& valid_rows);

  // Not at once: a cell whose edit reorders the rows is still being committed,
  // and leaving its row would close the editor under Qt's hands.
  void MoveCurrentCell(int row);

  [[nodiscard]] std::vector<int> SelectedRows() const;

  [[nodiscard]] bool SyncsSelection() const;

  void SendSelectedEntries();

  void SelectRows(const std::vector<int>& rows);

  void InsertRow(int row);

  void RemoveRow(int row);

  // A date nobody can read, or a period running backwards, takes the row out of
  // the calendar; the cell at fault says so. A row without any date has just
  // been added and is no error.
  void MarkDatesAtFault(int row);

  // An empty `fault` takes the mark away.
  void MarkCell(CellIndex cell, const QString& fault);

  // The cell keeps the date beside its text, so nobody reads the text a second
  // time: by then the locale may spell dates another way.
  void ShowDate(CellIndex cell, const Date& date);

  void KeepDate(CellIndex cell, const Date& date);

  // Nothing where the cell is empty, an invalid date where nobody could read
  // the text.
  [[nodiscard]] std::optional<Date> DateInCell(CellIndex cell) const;

  // The cell shows the category's name and holds its number beside it: a name
  // may change or occur twice. A number without a category shows the default
  // one, until the categories it belongs to arrive.
  void ShowCategory(int row, int number);

  void KeepCategory(int row, int number);

  [[nodiscard]] int CategoryNumber(int row) const;

  void OnItemChanged(const QTableWidgetItem* item);

  void OnAdd();

  void OnDelete();

  void OnCategoryChosen(int category_number);

  QPointer<QComboBox> select_category_control_;
  QPointer<QCheckBox> sync_selection_control_;

  LocaleFormatter& locale_formatter_;
  DateCategories date_categories_;

  std::optional<int> next_current_row_;
  bool filling_{false};
  // The selection this panel sends comes straight back over the bus; it is
  // its own, and by then the scene may not yet know the entries it names.
  bool sending_selection_{false};
};
#endif  // DATE_PANEL_HPP
