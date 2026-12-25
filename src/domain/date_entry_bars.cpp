#include "date_entry_bars.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "bar.hpp"
#include "date.hpp"
#include "date_category.hpp"
#include "date_entry.hpp"
#include "date_entry_preview.hpp"
#include "date_period.hpp"
#include "timeline_projection.hpp"

void DateEntryBars::ReceiveDateEntries(
    const std::vector<DateEntry>& incoming_date_entries) {
  received_date_entries_ = incoming_date_entries;
  Process();
}

void DateEntryBars::ReceiveDateCategories(
    const std::vector<DateCategory>& date_categories) {
  date_entries_.AssignDateCategories(date_categories);
  Process();
}

void DateEntryBars::ReceiveDateEntryPreview(const DateEntryPreview& preview) {
  if (preview.entry < bars_.size()) {
    bars_[preview.entry].SetPeriod(preview.period);
  }
}

bool DateEntryBars::is_empty() const { return date_entries_.IsEmpty(); }

std::size_t DateEntryBars::GetSpan() const { return date_entries_.YearSpan(); }

int DateEntryBars::GetFirstYear() const { return date_entries_.FirstYear(); }

int DateEntryBars::GetLastYear() const { return date_entries_.LastYear(); }

size_t DateEntryBars::GetNumberBars() const { return bars_.size(); }

const Bar& DateEntryBars::GetBar(size_t index) const { return bars_[index]; }

std::int64_t DateEntryBars::GetCoveredDays(size_t year_index) const {
  return covered_days_[year_index];
}

void DateEntryBars::Process() {
  date_entries_.Assign(received_date_entries_);
  ProcessBars();
  ProcessCoveredDays();
}

void DateEntryBars::ProcessBars() {
  bars_.clear();

  for (const auto& entry : date_entries_.Items()) {
    Bar bar(entry.GetDateInterval());
    bar.SetText(std::to_string(entry.GetNumber() + 1));
    bar.SetCategory(entry.GetCategory());
    bars_.push_back(bar);
  }
}

void DateEntryBars::ProcessCoveredDays() {
  covered_days_.clear();
  covered_days_.resize(GetSpan());

  // The entries come sorted by begin, so what earlier ones covered ends at one
  // date, and only the days from there on are new.
  Date covered_until;
  for (const auto& bar : bars_) {
    const DatePeriod uncovered(std::max(bar.Period().Begin(), covered_until),
                               bar.Period().End());
    if (uncovered.IsNull()) {
      continue;
    }
    covered_until = uncovered.End();
    for (const auto& year_part : SplitAtYearBoundaries(uncovered)) {
      const auto covered_days_index =
          static_cast<size_t>(year_part.Begin().Year() - GetFirstYear());
      covered_days_[covered_days_index] += year_part.LengthDays();
    }
  }
}
