#include <gtest/gtest.h>

#include <QtCore/QObject>
#include <cstddef>
#include <glm/vec2.hpp>
#include <optional>
#include <vector>

#include "application/calendar/date_entry_editor.hpp"
#include "application/calendar/timeline_geometry.hpp"
#include "domain/date.hpp"
#include "domain/date_category.hpp"
#include "domain/date_entry.hpp"
#include "domain/date_entry_preview.hpp"
#include "domain/date_entry_store.hpp"
#include "domain/date_period.hpp"
#include "domain/state_topics.hpp"
#include "graphics/pick_id.hpp"

namespace {

using timeline_geometry::BarGrip;

constexpr float kOnTheStrip = 0.0F;
constexpr float kBesideTheStrip = 1.0F;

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
    QObject::connect(&preview_topic_, &domain::DateEntryPreviewTopic::Published,
                     [this](const DateEntryPreview& preview) {
                       previews_.push_back(preview);
                     });
    store_.ReceiveDateCategories({DateCategory("Default")});
    store_.ReceiveDateEntries({EntryOver(January(10), January(14)),
                               EntryOver(January(20), January(20))});
    editor_.SetCalendar(DateEntryEditor::CalendarAccess{
        .pick = [this](glm::vec2 point) { return Pick(point); },
        .day_at = [](glm::vec2 point) -> std::optional<Date> {
          if (point.y != kOnTheStrip) {
            return std::nullopt;
          }
          return DayAt(point);
        },
        .nearest_day = DayAt,
        // The first and the last half day of a bar are its edges.
        .grip_at =
            [this](std::size_t entry, glm::vec2 point, float /*reach*/) {
              const DatePeriod period = Periods()[entry];
              if (point.x - static_cast<float>(period.Begin().Day()) < 0.5F) {
                return BarGrip::kBegin;
              }
              if (static_cast<float>(period.End().Day()) - point.x < 0.5F) {
                return BarGrip::kEnd;
              }
              return BarGrip::kWhole;
            },
        .is_selected =
            [this](std::size_t entry) { return entry != unselected_; },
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

  void Drag(float from, float to) {
    ASSERT_TRUE(editor_.BeginDrag({from, kOnTheStrip}, 0.0F));
    editor_.DragTo({to, kOnTheStrip});
  }

  domain::DateEntriesTopic entries_topic_;
  domain::DateEntryPreviewTopic preview_topic_;
  DateEntryStore store_{entries_topic_};
  DateEntryEditor editor_{store_, preview_topic_};
  std::vector<DateEntryPreview> previews_;
  std::optional<std::size_t> selected_;
  std::optional<std::size_t> unselected_;
};

}  // namespace

TEST_F(DateEntryEditorTest, ADoubleClickOnAFreeDayEntersAndSelectsIt) {
  EXPECT_TRUE(editor_.OnDoubleClick({17.5F, kOnTheStrip}));

  ASSERT_EQ(Periods().size(), 3U);
  EXPECT_EQ(Periods()[1], DatePeriod(January(17), January(18)));
  EXPECT_EQ(selected_, 1U);
}

TEST_F(DateEntryEditorTest, ADoubleClickOnABarEntersNothing) {
  EXPECT_FALSE(editor_.OnDoubleClick({12.5F, kOnTheStrip}));

  EXPECT_EQ(Periods().size(), 2U);
}

TEST_F(DateEntryEditorTest, ADoubleClickBesideTheStripEntersNothing) {
  EXPECT_FALSE(editor_.OnDoubleClick({17.5F, kBesideTheStrip}));

  EXPECT_EQ(Periods().size(), 2U);
}

TEST_F(DateEntryEditorTest, WithoutACalendarItRests) {
  editor_.SetCalendar(std::nullopt);

  EXPECT_FALSE(editor_.OnDoubleClick({17.5F, kOnTheStrip}));
}

TEST_F(DateEntryEditorTest, ADragMovesTheWholeEntry) {
  Drag(12.5F, 15.5F);
  editor_.FinishDrag();

  EXPECT_EQ(Periods()[0], DatePeriod(January(13), January(18)));
}

TEST_F(DateEntryEditorTest, ADragOnAnEdgeMovesThatEndAlone) {
  Drag(10.2F, 8.5F);
  editor_.FinishDrag();
  EXPECT_EQ(Periods()[0], DatePeriod(January(8), January(15)));

  Drag(14.8F, 16.5F);
  editor_.FinishDrag();
  EXPECT_EQ(Periods()[0], DatePeriod(January(8), January(17)));
}

TEST_F(DateEntryEditorTest, AnEdgeStopsWhereOneDayIsLeft) {
  Drag(10.2F, 25.5F);
  editor_.FinishDrag();
  EXPECT_EQ(Periods()[0], DatePeriod(January(14), January(15)));

  Drag(20.8F, 2.5F);
  editor_.FinishDrag();
  EXPECT_EQ(Periods()[1], DatePeriod(January(20), January(21)));
}

TEST_F(DateEntryEditorTest, TheStoreHearsOfADragOnceItEnds) {
  int published = 0;
  QObject::connect(&entries_topic_, &domain::DateEntriesTopic::Published,
                   [&published] { ++published; });

  Drag(12.5F, 13.5F);
  editor_.DragTo({13.9F, kOnTheStrip});
  editor_.DragTo({14.5F, kOnTheStrip});

  EXPECT_EQ(published, 0);
  EXPECT_EQ(previews_,
            (std::vector<DateEntryPreview>{
                {.entry = 0, .period = DatePeriod(January(11), January(16))},
                {.entry = 0, .period = DatePeriod(January(12), January(17))}}));
  editor_.FinishDrag();
  EXPECT_EQ(published, 1);
}

TEST_F(DateEntryEditorTest, TheEntryStaysSelectedWhenItPassesAnother) {
  Drag(12.5F, 25.5F);
  editor_.FinishDrag();

  EXPECT_EQ(Periods()[1], DatePeriod(January(23), January(28)));
  EXPECT_EQ(selected_, 1U);
}

TEST_F(DateEntryEditorTest, ACancelledDragShowsTheEntryWhereItWas) {
  const std::vector<DatePeriod> before = Periods();

  Drag(12.5F, 15.5F);
  editor_.CancelDrag();
  editor_.FinishDrag();

  EXPECT_EQ(Periods(), before);
  EXPECT_EQ(previews_.back(),
            (DateEntryPreview{.entry = 0, .period = before[0]}));
}

TEST_F(DateEntryEditorTest, ReplacedEntriesEndTheDrag) {
  Drag(12.5F, 15.5F);
  editor_.ReceiveDateEntries({});
  editor_.FinishDrag();

  EXPECT_EQ(Periods()[0], DatePeriod(January(10), January(15)));
}

TEST_F(DateEntryEditorTest, NothingToDragBesideTheBars) {
  EXPECT_FALSE(editor_.BeginDrag({17.5F, kOnTheStrip}, 0.0F));
}

TEST_F(DateEntryEditorTest, OnlyASelectedEntryGetsDragged) {
  constexpr glm::vec2 kFirstEdge{10.2F, kOnTheStrip};
  EXPECT_TRUE(editor_.IsOnEdge(kFirstEdge, 0.0F));

  unselected_ = 0;

  EXPECT_FALSE(editor_.IsOnEdge(kFirstEdge, 0.0F));
  EXPECT_FALSE(editor_.BeginDrag(kFirstEdge, 0.0F));
}
