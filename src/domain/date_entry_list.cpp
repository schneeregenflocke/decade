#include "date_entry_list.hpp"

#include <algorithm>
#include <cstddef>
#include <span>
#include <vector>

#include "date.hpp"
#include "date_category.hpp"
#include "date_entry.hpp"
#include "date_period.hpp"

namespace {

const Date& BeginOf(const DateEntry& entry) {
  return entry.GetDateInterval().Begin();
}

}  // namespace

std::size_t IndexOnceSorted(std::span<const DateEntry> entries,
                            std::size_t index) {
  const Date& begin = BeginOf(entries[index]);
  const auto before = std::ranges::count_if(
      entries.first(index),
      [&](const DateEntry& entry) { return BeginOf(entry) <= begin; });
  const auto after = std::ranges::count_if(
      entries.subspan(index + 1),
      [&](const DateEntry& entry) { return BeginOf(entry) < begin; });
  return static_cast<std::size_t>(before + after);
}

void DateEntryList::Assign(
    const std::vector<DateEntry>& incoming_date_entries) {
  date_entries_.clear();
  date_entries_.reserve(incoming_date_entries.size());

  // Null periods carry no day and are dropped; everything stored is a
  // well-formed half-open interval.
  for (const auto& date_entry : incoming_date_entries) {
    if (!date_entry.GetDateInterval().IsNull()) {
      date_entries_.push_back(date_entry);
    }
  }

  date_entries_.shrink_to_fit();

  Sort();
  ClampCategoriesToKnownRange();
  AssignNumbers();
  AssignInterIntervals();
}

void DateEntryList::AssignDateCategories(
    const std::vector<DateCategory>& incoming_date_categories) {
  date_categories_.Assign(incoming_date_categories);
  ClampCategoriesToKnownRange();
}

const std::vector<DateEntry>& DateEntryList::Items() const {
  return date_entries_;
}

bool DateEntryList::IsEmpty() const { return date_entries_.empty(); }

std::size_t DateEntryList::YearSpan() const {
  if (date_entries_.empty()) {
    return 0;
  }
  const int year_span = LastYear() - FirstYear() + 1;
  return static_cast<std::size_t>(year_span);
}

int DateEntryList::FirstYear() const {
  if (date_entries_.empty()) {
    return 0;
  }
  return date_entries_.front().GetDateInterval().Begin().Year();
}

int DateEntryList::LastYear() const {
  if (date_entries_.empty()) {
    return 0;
  }
  // The sort is by Begin(); the latest End() can sit on an earlier-beginning,
  // multi-year entry — so maximise across every entry.
  const auto& latest = std::ranges::max(
      date_entries_, {},
      [](const DateEntry& entry) { return entry.GetDateInterval().Last(); });
  return latest.GetDateInterval().Last().Year();
}

void DateEntryList::Sort() {
  std::ranges::stable_sort(date_entries_, {}, BeginOf);
}

void DateEntryList::AssignNumbers() {
  int current_number = 0;
  for (auto& date_entry : date_entries_) {
    date_entry.SetNumber(current_number);
    ++current_number;
  }
}

void DateEntryList::AssignInterIntervals() {
  // A long entry may outlast the ones that begin after it.
  Date occupied_until;
  for (std::size_t index = 0; index < date_entries_.size(); ++index) {
    DateEntry& entry = date_entries_[index];
    if (index + 1 == date_entries_.size()) {
      entry.SetDateInterInterval(DatePeriod());
      break;
    }
    occupied_until = std::max(occupied_until, entry.GetDateInterval().End());
    const Date& next_begin = BeginOf(date_entries_[index + 1]);
    entry.SetDateInterInterval(
        DatePeriod(std::min(occupied_until, next_begin), next_begin));
  }
}

void DateEntryList::ClampCategoriesToKnownRange() {
  const int category_max = date_categories_.GetCategoryMax();
  for (auto& date_entry : date_entries_) {
    if (date_entry.GetCategory() < 0 ||
        date_entry.GetCategory() > category_max) {
      date_entry.SetCategory(0);
    }
  }
}
