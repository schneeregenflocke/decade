#include <gtest/gtest.h>

#include <cstddef>
#include <random>
#include <vector>

#include "domain/date.hpp"
#include "domain/date_entry.hpp"
#include "domain/date_period.hpp"
#include "domain/random_date_entries.hpp"

namespace {

std::vector<DateEntry> Draw(const DatePeriod& window, double probability) {
  std::mt19937 engine(1);
  return DrawDateEntries({.window = window, .probability = probability},
                         engine);
}

DatePeriod Years(int first_year, int last_year) {
  return {Date::FromYmd(first_year, 1, 1), Date::FromYmd(last_year + 1, 1, 1)};
}

}  // namespace

TEST(RandomDateEntriesTest, TheEntriesStayInTheWindowWithDaysBetweenThem) {
  const DatePeriod window = Years(2020, 2029);
  const std::vector<DateEntry> entries = Draw(window, 0.2);

  ASSERT_GT(entries.size(), 1U);
  EXPECT_GE(entries.front().GetDateInterval().Begin(), window.Begin());
  EXPECT_LE(entries.back().GetDateInterval().End(), window.End());
  for (std::size_t index = 0; index < entries.size(); ++index) {
    EXPECT_FALSE(entries[index].GetDateInterval().IsNull());
    if (index > 0) {
      EXPECT_LT(entries[index - 1].GetDateInterval().End(),
                entries[index].GetDateInterval().Begin());
    }
  }
}

TEST(RandomDateEntriesTest, DurationsAndGapsAverageTheInverseProbability) {
  const std::vector<DateEntry> entries = Draw(Years(2000, 2999), 0.1);

  double duration_days = 0.0;
  double gap_days = 0.0;
  for (std::size_t index = 1; index < entries.size(); ++index) {
    const DatePeriod& previous = entries[index - 1].GetDateInterval();
    duration_days += static_cast<double>(previous.LengthDays());
    gap_days += static_cast<double>(Date::DaysBetween(
        previous.End(), entries[index].GetDateInterval().Begin()));
  }
  const auto pairs = static_cast<double>(entries.size() - 1);
  EXPECT_NEAR(duration_days / pairs, 10.0, 0.5);
  EXPECT_NEAR(gap_days / pairs, 10.0, 0.5);
}

TEST(RandomDateEntriesTest, TheLastSupportedYearCutsTheLastEntry) {
  const DatePeriod window = Years(Date::kMaxYear, Date::kMaxYear);

  for (const DateEntry& entry : Draw(window, 0.01)) {
    EXPECT_FALSE(entry.GetDateInterval().IsNull());
    EXPECT_LE(entry.GetDateInterval().End(), window.End());
  }
}

TEST(RandomDateEntriesTest, ANullWindowHoldsNoEntry) {
  EXPECT_TRUE(Draw(DatePeriod(), 0.5).empty());
}
