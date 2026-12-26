#ifndef DATE_ENTRY_BARS_HPP
#define DATE_ENTRY_BARS_HPP

#include <cstddef>
#include <cstdint>
#include <vector>

#include "bar.hpp"
#include "date_category.hpp"
#include "date_entry.hpp"
#include "date_entry_list.hpp"
#include "date_entry_preview.hpp"
#include "date_period.hpp"

// A read model for the drawing: it holds the same prepared entry list and
// derives from it the bars plus the days they cover. It publishes
// nothing — the calendar reads it directly, so it needs neither a topic nor a
// re-entry guard. Entries and categories arrive one after the other, so it
// keeps the entries as received: which of the two comes first does not matter.
class DateEntryBars {
 public:
  void ReceiveDateEntries(const std::vector<DateEntry>& incoming_date_entries);

  void ReceiveDateCategories(const std::vector<DateCategory>& date_categories);

  // Shows one bar over another period until the entries arrive anew. What gets
  // derived from the entries, the covered days among it, stays.
  void ReceiveDateEntryPreview(const DateEntryPreview& preview);

  [[nodiscard]] bool is_empty() const;

  [[nodiscard]] size_t GetNumberBars() const;

  [[nodiscard]] const Bar& GetBar(size_t index) const;

  // The marked days within `period`: what a coverage bar draws and its
  // percentage divides. A day counts once, however many entries overlap on it,
  // so no period is ever covered beyond its length.
  [[nodiscard]] std::int64_t CoveredDaysIn(const DatePeriod& period) const;

 private:
  void Process();

  void ProcessBars();

  void ProcessCoveredPeriods();

  std::vector<DateEntry> received_date_entries_;
  DateEntryList date_entries_;
  std::vector<Bar> bars_;
  // What the entries cover together, ascending and without an overlap.
  std::vector<DatePeriod> covered_periods_;
};
#endif  // DATE_ENTRY_BARS_HPP
