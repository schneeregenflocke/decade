#ifndef RANDOM_DATE_ENTRIES_HPP
#define RANDOM_DATE_ENTRIES_HPP

#include <random>
#include <vector>

#include "date_entry.hpp"
#include "date_period.hpp"

// Entries drawn at random within a window. Every duration and every gap
// between two entries is geometrically distributed: the number of days up to
// and including the first success, each day succeeding with `probability`. So
// both last at least one day and 1 / probability days on average.
struct RandomEntriesRequest {
  // Beyond these a geometric distribution is not defined or gets out of hand.
  static constexpr double kMinProbability = 0.001;
  static constexpr double kMaxProbability = 0.999;
  static constexpr double kDefaultProbability = 0.1;

  DatePeriod window;
  double probability{kDefaultProbability};
  bool replaces_entries{false};
};

// The entries follow one another without overlap, and the end of the window
// cuts the last one off. A null window holds none.
[[nodiscard]] std::vector<DateEntry> DrawDateEntries(
    const RandomEntriesRequest& request, std::mt19937& engine);

#endif  // RANDOM_DATE_ENTRIES_HPP
