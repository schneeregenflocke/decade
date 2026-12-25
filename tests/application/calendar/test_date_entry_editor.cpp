#include <gtest/gtest.h>

#include <cstddef>
#include <glm/vec2.hpp>
#include <optional>
#include <vector>

#include "application/calendar/date_entry_editor.hpp"
#include "domain/date.hpp"
#include "domain/date_category.hpp"
#include "domain/date_entry.hpp"
#include "domain/date_entry_store.hpp"
#include "domain/date_period.hpp"
#include "domain/state_topics.hpp"
#include "graphics/pick_id.hpp"

namespace {

constexpr float kOnTheDays = 0.0F;
constexpr float kBesideTheDays = 1.0F;

Date January(int day) { return Date::FromYmd(2024, 1, day); }

DateEntry EntryOver(const Date& begin, const Date& last) {
  DateEntry entry;
  entry.SetDateInterval(PeriodFromInclusiveDates(begin, last));
  return entry;
}

// A calendar of one row: the x axis counts the days of January 2024.
class DateEntryEditorTest : public testing::Test {
 protected:
  DateEntryEditorTest() {
    store_.ReceiveDateCategories({DateCategory("Default")});
    store_.ReceiveDateEntries({EntryOver(January(10), January(14)),
                               EntryOver(January(20), January(20))});
    editor_.SetCalendar(DateEntryEditor::CalendarAccess{
        .pick = [this](glm::vec2 point) { return Pick(point); },
        .day_at = [](glm::vec2 point) -> std::optional<Date> {
          if (point.y != kOnTheDays) {
            return std::nullopt;
          }
          return DayAt(point);
        },
        .select_entry = [this](std::size_t entry) { selected_ = entry; },
    });
  }

  static Date DayAt(glm::vec2 point) {
    return January(static_cast<int>(point.x));
  }

  [[nodiscard]] std::vector<DatePeriod> Periods() const {
    std::vector<DatePeriod> periods;
    for (const DateEntry& entry : store_.Get().Items()) {
      periods.push_back(entry.GetDateInterval());
    }
    return periods;
  }

  [[nodiscard]] std::optional<PickId> Pick(glm::vec2 point) const {
    const std::vector<DatePeriod> periods = Periods();
    for (std::size_t entry = 0; entry < periods.size(); ++entry) {
      if (DayAt(point) >= periods[entry].Begin() &&
          DayAt(point) < periods[entry].End()) {
        return PickId{.kind = PickId::Kind::kBar, .index = entry};
      }
    }
    return std::nullopt;
  }

  domain::DateEntriesTopic entries_topic_;
  DateEntryStore store_{entries_topic_};
  DateEntryEditor editor_{store_};
  std::optional<std::size_t> selected_;
};

}  // namespace

TEST_F(DateEntryEditorTest, ADoubleClickOnAFreeDayEntersAndSelectsIt) {
  EXPECT_TRUE(editor_.OnDoubleClick({17.5F, kOnTheDays}));

  ASSERT_EQ(Periods().size(), 3U);
  EXPECT_EQ(Periods()[1], DatePeriod(January(17), January(18)));
  EXPECT_EQ(selected_, 1U);
}

TEST_F(DateEntryEditorTest, ADoubleClickOnABarEntersNothing) {
  EXPECT_FALSE(editor_.OnDoubleClick({12.5F, kOnTheDays}));

  EXPECT_EQ(Periods().size(), 2U);
}

TEST_F(DateEntryEditorTest, ADoubleClickBesideTheDaysEntersNothing) {
  EXPECT_FALSE(editor_.OnDoubleClick({17.5F, kBesideTheDays}));

  EXPECT_EQ(Periods().size(), 2U);
}

TEST_F(DateEntryEditorTest, WithoutACalendarItRests) {
  editor_.SetCalendar(std::nullopt);

  EXPECT_FALSE(editor_.OnDoubleClick({17.5F, kOnTheDays}));
}
