#include <gtest/gtest.h>

#include <QtCore/QObject>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "domain/date.hpp"
#include "domain/date_category.hpp"
#include "domain/date_category_store.hpp"
#include "domain/date_entry.hpp"
#include "domain/date_entry_bars.hpp"
#include "domain/date_entry_store.hpp"
#include "domain/date_period.hpp"
#include "domain/state_topics.hpp"

namespace {

DateEntry MakeEntry(int year, int month_begin, int day_begin, int month_end,
                    int day_end) {
  DateEntry entry;
  entry.SetDateInterval(DatePeriod(Date::FromYmd(year, month_begin, day_begin),
                                   Date::FromYmd(year, month_end, day_end)));
  return entry;
}

// In production the wiring guarantees a `Default` category is delivered before
// any entry; seeding it here mirrors that setup so the holder sees the same
// initial state it does at runtime. Serves both the store and the bar read
// model.
template <typename Holder>
void SeedDefaultCategory(Holder& holder) {
  std::vector<DateCategory> categories;
  categories.emplace_back("Default");
  holder.ReceiveDateCategories(categories);
}

DateEntry EntryInCategory(int year, int category) {
  DateEntry entry = MakeEntry(year, 1, 1, 1, 10);
  entry.SetCategory(category);
  return entry;
}

std::vector<int> CategoriesOf(const std::vector<DateEntry>& entries) {
  std::vector<int> categories;
  for (const DateEntry& entry : entries) {
    categories.push_back(entry.GetCategory());
  }
  return categories;
}

}  // namespace

TEST(DateEntryStoreTest, ReceiveSortsByBeginDate) {
  domain::DateEntriesTopic topic;
  DateEntryStore store(topic);
  SeedDefaultCategory(store);
  std::vector<DateEntry> input;
  input.push_back(MakeEntry(2030, 6, 1, 6, 10));
  input.push_back(MakeEntry(2030, 1, 1, 1, 10));
  input.push_back(MakeEntry(2030, 3, 1, 3, 10));

  store.ReceiveDateEntries(input);

  const auto& stored = store.Get().Items();
  ASSERT_EQ(stored.size(), 3U);
  EXPECT_EQ(stored[0].GetDateInterval().Begin().Month(), 1);
  EXPECT_EQ(stored[1].GetDateInterval().Begin().Month(), 3);
  EXPECT_EQ(stored[2].GetDateInterval().Begin().Month(), 6);
}

TEST(DateEntryStoreTest, ReceiveAssignsSequentialNumbers) {
  domain::DateEntriesTopic topic;
  DateEntryStore store(topic);
  SeedDefaultCategory(store);
  std::vector<DateEntry> input;
  input.push_back(MakeEntry(2030, 1, 1, 1, 10));
  input.push_back(MakeEntry(2030, 2, 1, 2, 10));
  input.push_back(MakeEntry(2030, 3, 1, 3, 10));

  store.ReceiveDateEntries(input);

  const auto& stored = store.Get().Items();
  ASSERT_EQ(stored.size(), 3U);
  EXPECT_EQ(stored[0].GetNumber(), 0);
  EXPECT_EQ(stored[1].GetNumber(), 1);
  EXPECT_EQ(stored[2].GetNumber(), 2);
}

TEST(DateEntryStoreTest, SpanReflectsFirstAndLastYear) {
  domain::DateEntriesTopic topic;
  DateEntryStore store(topic);
  SeedDefaultCategory(store);
  std::vector<DateEntry> input;
  input.push_back(MakeEntry(2030, 1, 1, 1, 10));
  input.push_back(MakeEntry(2034, 1, 1, 1, 10));
  store.ReceiveDateEntries(input);

  EXPECT_EQ(store.Get().FirstYear(), 2030);
  EXPECT_EQ(store.Get().LastYear(), 2034);
  EXPECT_EQ(store.Get().YearSpan(), 5U);
}

TEST(DateEntryStoreTest, EmitsSignalOnReceive) {
  domain::DateEntriesTopic topic;
  DateEntryStore store(topic);
  SeedDefaultCategory(store);
  int emissions = 0;
  QObject::connect(&topic, &domain::DateEntriesTopic::Published,
                   [&](const std::vector<DateEntry>&) { ++emissions; });

  std::vector<DateEntry> input;
  input.push_back(MakeEntry(2030, 1, 1, 1, 10));
  store.ReceiveDateEntries(input);

  EXPECT_EQ(emissions, 1);
}

TEST(DateEntryStoreTest, ReentryGuardBlocksRecursiveReceive) {
  domain::DateEntriesTopic topic;
  DateEntryStore store(topic);
  SeedDefaultCategory(store);
  std::vector<DateEntry> recursive_input;
  recursive_input.push_back(MakeEntry(2099, 1, 1, 1, 10));

  int emissions = 0;
  QObject::connect(&topic, &domain::DateEntriesTopic::Published,
                   [&](const std::vector<DateEntry>&) {
                     ++emissions;
                     if (emissions == 1) {
                       store.ReceiveDateEntries(recursive_input);
                     }
                   });

  std::vector<DateEntry> input;
  input.push_back(MakeEntry(2030, 1, 1, 1, 10));
  store.ReceiveDateEntries(input);

  EXPECT_EQ(emissions, 1);
  ASSERT_EQ(store.Get().Items().size(), 1U);
  EXPECT_EQ(store.Get().Items()[0].GetDateInterval().Begin().Year(), 2030);
}

TEST(DateEntryStoreTest, EntriesStayWithTheirCategory) {
  domain::DateCategoriesTopic categories_topic;
  DateCategoryStore categories(categories_topic);
  domain::DateEntriesTopic entries_topic;
  DateEntryStore store(entries_topic);
  QObject::connect(&categories_topic, &domain::DateCategoriesTopic::Published,
                   [&](const std::vector<DateCategory>& published) {
                     store.ReceiveDateCategories(published);
                   });
  std::vector<int> published_numbers;
  QObject::connect(&entries_topic, &domain::DateEntriesTopic::Published,
                   [&](const std::vector<DateEntry>& entries) {
                     published_numbers = CategoriesOf(entries);
                   });
  categories.ReceiveDateCategories(
      {DateCategory("Default"), DateCategory("Work"), DateCategory("Home")});
  store.ReceiveDateEntries({EntryInCategory(2001, 0), EntryInCategory(2002, 1),
                            EntryInCategory(2003, 2)});

  std::vector<DateCategory> edited = categories.Get().Items();
  edited.insert(edited.begin() + 1, DateCategory("New"));
  categories.ReceiveDateCategories(edited);
  EXPECT_EQ(published_numbers, (std::vector<int>{0, 2, 3}));

  edited = categories.Get().Items();
  edited.erase(edited.begin() + 2);
  categories.ReceiveDateCategories(edited);
  EXPECT_EQ(published_numbers, (std::vector<int>{0, 0, 2}));
}

// The page gets categories and entries one after the other; the bars must not
// tell which came first.
TEST(DateEntryBarsTest, CategoriesMayArriveAfterTheirEntries) {
  const std::vector<DateEntry> entries{EntryInCategory(2001, 0),
                                       EntryInCategory(2002, 2)};
  DateEntryBars bars;
  SeedDefaultCategory(bars);

  bars.ReceiveDateEntries(entries);
  EXPECT_EQ(bars.GetBar(1).GetCategory(), 0);
  bars.ReceiveDateCategories(
      {DateCategory("Default"), DateCategory("Work"), DateCategory("Home")});

  EXPECT_EQ(bars.GetBar(1).GetCategory(), 2);
}

TEST(DateEntryBarsTest, ProducesOneBarPerIntervalWithinYear) {
  DateEntryBars bars;
  SeedDefaultCategory(bars);
  std::vector<DateEntry> input;
  input.push_back(MakeEntry(2030, 1, 1, 1, 10));
  input.push_back(MakeEntry(2030, 2, 1, 2, 10));

  bars.ReceiveDateEntries(input);

  EXPECT_EQ(bars.GetNumberBars(), 2U);
}

// A bar keeps its entry whole; each year's coverage counts only its own part.
TEST(DateEntryBarsTest, CountsEachYearsPartOfAYearSpanningInterval) {
  DateEntryBars bars;
  SeedDefaultCategory(bars);
  DateEntry entry;
  entry.SetDateInterval(
      DatePeriod(Date::FromYmd(2030, 12, 20), Date::FromYmd(2031, 1, 10)));
  std::vector<DateEntry> input;
  input.push_back(entry);

  bars.ReceiveDateEntries(input);

  ASSERT_EQ(bars.GetNumberBars(), 1U);
  EXPECT_EQ(bars.GetBar(0).Period(), entry.GetDateInterval());
  ASSERT_EQ(bars.GetSpan(), 2U);
  EXPECT_EQ(bars.GetCoveredDays(0), 12);
  EXPECT_EQ(bars.GetCoveredDays(1), 9);
}

// A single day on January 1st is the half-open period [Jan 1, Jan 2): one
// bar of length 1, entirely inside its year. (Under the old inclusive-end
// model this input was the null period (d, d) whose Last() fell into the
// previous year and broke the split loop.)
TEST(DateEntryBarsTest, SingleDayOnJanuaryFirstProducesOneBar) {
  DateEntryBars bars;
  SeedDefaultCategory(bars);
  DateEntry entry;
  entry.SetDateInterval(
      DatePeriod(Date::FromYmd(2030, 1, 1), Date::FromYmd(2030, 1, 2)));
  std::vector<DateEntry> input;
  input.push_back(entry);

  bars.ReceiveDateEntries(input);

  ASSERT_EQ(bars.GetNumberBars(), 1U);
  EXPECT_EQ(bars.GetBar(0).Period().Begin().Year(), 2030);
  EXPECT_EQ(bars.GetBar(0).Period().LengthDays(), 1);
  EXPECT_EQ(bars.GetCoveredDays(0), 1);
}

// Regression: the entry with the latest Begin() does not necessarily have the
// latest End(). GetLastYear() and GetSpan() must maximise across every entry,
// or ProcessCoveredDays writes past the end of covered_days_ for the yearly
// bars of the multi-year entry.
TEST(DateEntryBarsTest, LastYearComesFromLatestEndNotLatestBegin) {
  DateEntryBars bars;
  SeedDefaultCategory(bars);
  DateEntry long_entry;
  long_entry.SetDateInterval(
      DatePeriod(Date::FromYmd(2000, 1, 1), Date::FromYmd(2010, 1, 1)));
  std::vector<DateEntry> input;
  input.push_back(long_entry);
  input.push_back(MakeEntry(2001, 6, 1, 6, 10));

  bars.ReceiveDateEntries(input);

  EXPECT_EQ(bars.GetFirstYear(), 2000);
  EXPECT_EQ(bars.GetLastYear(), 2009);
  ASSERT_EQ(bars.GetSpan(), 10U);

  std::int64_t total = 0;
  for (size_t index = 0; index < bars.GetSpan(); ++index) {
    total += bars.GetCoveredDays(index);
  }
  // The second entry lies within the first one and adds no day.
  EXPECT_EQ(total, long_entry.GetDateInterval().LengthDays());
}

TEST(DateEntryBarsTest, ADayCountsOnceHoweverManyEntriesOverlap) {
  DateEntryBars bars;
  SeedDefaultCategory(bars);
  DateEntry over_new_year;
  over_new_year.SetDateInterval(
      DatePeriod(Date::FromYmd(2030, 12, 30), Date::FromYmd(2031, 1, 3)));

  bars.ReceiveDateEntries({
      MakeEntry(2030, 1, 1, 1, 11),   // 10 days
      MakeEntry(2030, 1, 6, 1, 16),   // 5 of them new
      MakeEntry(2030, 1, 7, 1, 8),    // none
      MakeEntry(2030, 1, 16, 1, 17),  // touches, 1 day
      over_new_year,                  // 2 days, then 2 days
      MakeEntry(2031, 1, 1, 1, 5),    // 2 of them new
  });

  ASSERT_EQ(bars.GetSpan(), 2U);
  EXPECT_EQ(bars.GetCoveredDays(0), 18);
  EXPECT_EQ(bars.GetCoveredDays(1), 4);
}

// Null periods (no contained day) carry no data and are filtered out.
TEST(DateEntryStoreTest, DropsNullPeriodEntries) {
  domain::DateEntriesTopic topic;
  DateEntryStore store(topic);
  SeedDefaultCategory(store);
  DateEntry null_entry;
  null_entry.SetDateInterval(
      DatePeriod(Date::FromYmd(2030, 1, 1), Date::FromYmd(2030, 1, 1)));
  std::vector<DateEntry> input;
  input.push_back(null_entry);
  input.push_back(MakeEntry(2030, 2, 1, 2, 10));

  store.ReceiveDateEntries(input);

  EXPECT_EQ(store.Get().Items().size(), 1U);
}

TEST(DateEntryStoreTest, AddTellsWhereTheEntryWent) {
  domain::DateEntriesTopic topic;
  DateEntryStore store(topic);
  SeedDefaultCategory(store);

  EXPECT_EQ(store.AddDateEntry(MakeEntry(2030, 6, 1, 6, 10)), 0U);
  EXPECT_EQ(store.AddDateEntry(MakeEntry(2030, 1, 1, 1, 10)), 0U);
  // Equal begins keep the order they came in.
  EXPECT_EQ(store.AddDateEntry(MakeEntry(2030, 1, 1, 1, 20)), 1U);
  EXPECT_EQ(store.Get().Items().size(), 3U);
}

TEST(DateEntryStoreTest, RescheduleTellsWhereTheEntryWentAndKeepsItsCategory) {
  domain::DateEntriesTopic topic;
  DateEntryStore store(topic);
  store.ReceiveDateCategories({DateCategory("Default"), DateCategory("Red")});
  store.ReceiveDateEntries({EntryInCategory(2001, 1), EntryInCategory(2002, 0),
                            EntryInCategory(2003, 0)});
  const DatePeriod period(Date::FromYmd(2002, 6, 1), Date::FromYmd(2002, 6, 5));

  EXPECT_EQ(store.RescheduleDateEntry(0, period), 1U);

  EXPECT_EQ(store.Get().Items()[1].GetDateInterval(), period);
  EXPECT_EQ(CategoriesOf(store.Get().Items()), (std::vector<int>{0, 1, 0}));
}

TEST(DateEntryBarsTest, APreviewMovesOneBarUntilTheEntriesArriveAnew) {
  DateEntryBars bars;
  SeedDefaultCategory(bars);
  const std::vector<DateEntry> entries{MakeEntry(2030, 1, 1, 1, 10),
                                       MakeEntry(2030, 6, 1, 6, 10)};
  bars.ReceiveDateEntries(entries);
  const DatePeriod period(Date::FromYmd(2030, 8, 1), Date::FromYmd(2030, 8, 5));

  bars.ReceiveDateEntryPreview({.entry = 0, .period = period});
  EXPECT_EQ(bars.GetBar(0).Period(), period);
  EXPECT_EQ(bars.GetBar(1).Period(), entries[1].GetDateInterval());

  bars.ReceiveDateEntries(entries);
  EXPECT_EQ(bars.GetBar(0).Period(), entries[0].GetDateInterval());
}
