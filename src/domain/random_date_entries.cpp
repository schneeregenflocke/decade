#include "random_date_entries.hpp"

#include <algorithm>
#include <random>
#include <vector>

#include "date.hpp"
#include "date_entry.hpp"
#include "date_period.hpp"

std::vector<DateEntry> DrawDateEntries(const RandomEntriesRequest& request,
                                       std::mt19937& engine) {
  // The standard counts the failures before the first success.
  std::geometric_distribution<int> failures(
      std::clamp(request.probability, RandomEntriesRequest::kMinProbability,
                 RandomEntriesRequest::kMaxProbability));
  const auto draw_days = [&] { return failures(engine) + 1; };

  const DatePeriod& window = request.window;
  std::vector<DateEntry> entries;
  if (window.IsNull()) {
    return entries;
  }
  // Without the day a gap lasts at least, so an entry may begin the window.
  Date begin = window.Begin().AddDays(draw_days() - 1);
  // A date past the supported years is invalid.
  while (begin.IsValid() && begin < window.End()) {
    const Date drawn_end = begin.AddDays(draw_days());
    const Date end =
        drawn_end.IsValid() ? std::min(drawn_end, window.End()) : window.End();
    DateEntry entry;
    entry.SetDateInterval(DatePeriod(begin, end));
    entries.push_back(entry);
    begin = end.AddDays(draw_days());
  }
  return entries;
}
