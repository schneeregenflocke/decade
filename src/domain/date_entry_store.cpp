#include "date_entry_store.hpp"

#include <cstddef>
#include <vector>

#include "date_category.hpp"
#include "date_entry.hpp"
#include "date_entry_list.hpp"
#include "date_period.hpp"
#include "detail/reentry_guard.hpp"
#include "state_topics.hpp"

DateEntryStore::DateEntryStore(domain::DateEntriesTopic& topic)
    : topic_(topic) {}

void DateEntryStore::ReceiveDateEntries(
    const std::vector<DateEntry>& incoming_date_entries) {
  if (emitting_) {
    return;
  }
  const domain::detail::ScopedReentryFlag guard(emitting_);
  date_entries_.Assign(incoming_date_entries);
  topic_.Publish(date_entries_.Items());
}

std::size_t DateEntryStore::AddDateEntry(const DateEntry& date_entry) {
  std::vector<DateEntry> date_entries = date_entries_.Items();
  date_entries.push_back(date_entry);
  const std::size_t index =
      IndexOnceSorted(date_entries, date_entries.size() - 1);
  ReceiveDateEntries(date_entries);
  return index;
}

std::size_t DateEntryStore::RescheduleDateEntry(std::size_t index,
                                                const DatePeriod& period) {
  std::vector<DateEntry> date_entries = date_entries_.Items();
  date_entries.at(index).SetDateInterval(period);
  const std::size_t index_afterwards = IndexOnceSorted(date_entries, index);
  ReceiveDateEntries(date_entries);
  return index_afterwards;
}

void DateEntryStore::ReceiveDateCategories(
    const std::vector<DateCategory>& date_categories) {
  const DateCategories previous = date_categories_;
  date_categories_.Assign(date_categories);

  std::vector<DateEntry> date_entries = date_entries_.Items();
  for (DateEntry& date_entry : date_entries) {
    date_entry.SetCategory(
        previous.NumberAfterEdit(date_entry.GetCategory(), date_categories_));
  }
  date_entries_.AssignDateCategories(date_categories);
  ReceiveDateEntries(date_entries);
}

const DateEntryList& DateEntryStore::Get() const { return date_entries_; }
