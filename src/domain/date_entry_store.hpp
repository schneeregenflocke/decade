#ifndef DATE_ENTRY_STORE_HPP
#define DATE_ENTRY_STORE_HPP

#include <cstddef>
#include <vector>

#include "date_category.hpp"
#include "date_entry.hpp"
#include "date_entry_list.hpp"
#include "date_period.hpp"
#include "state_topics.hpp"

// Owns the entries of a project and publishes every change on the injected
// topic. It has identity -> not copyable.
class DateEntryStore {
 public:
  explicit DateEntryStore(domain::DateEntriesTopic& topic);
  ~DateEntryStore() = default;
  DateEntryStore(const DateEntryStore&) = delete;
  DateEntryStore& operator=(const DateEntryStore&) = delete;
  DateEntryStore(DateEntryStore&&) = delete;
  DateEntryStore& operator=(DateEntryStore&&) = delete;

  void ReceiveDateEntries(const std::vector<DateEntry>& incoming_date_entries);

  // The return value is the index of the new entry among the sorted ones.
  std::size_t AddDateEntry(const DateEntry& date_entry);

  // The entry at `index` takes another period and keeps its category. The
  // return value is its index afterwards. Precondition: the period is not null.
  std::size_t RescheduleDateEntry(std::size_t index, const DatePeriod& period);

  // Every entry stays with its category, whatever number that carries now; the
  // entries of a deleted one fall to the default category.
  void ReceiveDateCategories(const std::vector<DateCategory>& date_categories);

  [[nodiscard]] const DateEntryList& Get() const;

 private:
  DateEntryList date_entries_;
  DateCategories date_categories_;
  domain::DateEntriesTopic& topic_;
  bool emitting_{false};
};
#endif  // DATE_ENTRY_STORE_HPP
