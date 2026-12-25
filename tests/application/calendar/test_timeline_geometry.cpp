#include <gtest/gtest.h>

#include <glm/vec2.hpp>
#include <optional>

#include "application/calendar/calendar_layout.hpp"
#include "application/calendar/timeline_geometry.hpp"
#include "domain/band_part.hpp"
#include "domain/calendar_config.hpp"
#include "domain/calendar_view.hpp"
#include "domain/date.hpp"
#include "domain/date_period.hpp"
#include "domain/timeline_projection.hpp"
#include "graphics/rect.hpp"

namespace {

using timeline_geometry::BarGrip;

CalendarConfig ConfigFor(CalendarView view) {
  CalendarConfig config;
  config.SetYears({.first_year = 2023, .last_year = 2025});
  config.SetView(view);
  return config;
}

// 2024 is a leap year between two common ones.
struct Calendar {
  explicit Calendar(CalendarView view)
      : layout(RectF::FromDimension({.width = 400.0F, .height = 300.0F}),
               RectF(10.0F, 10.0F, 10.0F, 10.0F), 15.0F, ConfigFor(view)),
        projection(ConfigFor(view)) {}

  [[nodiscard]] glm::vec2 CenterOf(const Date& day, BandPart part) const {
    return timeline_geometry::PeriodArea(layout, projection,
                                         DatePeriod(day, day.AddDays(1)), part)
        .Center();
  }

  [[nodiscard]] std::optional<Date> DayAt(glm::vec2 point) const {
    return timeline_geometry::DayAt(layout, projection, point);
  }

  [[nodiscard]] Date NearestDay(glm::vec2 point) const {
    return timeline_geometry::NearestDay(layout, projection, point);
  }

  [[nodiscard]] BarGrip GripOn(const DatePeriod& period, const Date& day,
                               float share_of_day) const {
    const RectF area = timeline_geometry::PeriodArea(
        layout, projection, DatePeriod(day, day.AddDays(1)),
        BandPart::kDayStrip);
    const glm::vec2 point(area.Left() + (area.Width() * share_of_day),
                          area.Center().y);
    return timeline_geometry::GripAt(layout, projection, period, point,
                                     layout.DayWidth());
  }

  CalendarLayout layout;
  TimelineProjection projection;
};

class TimelineGeometryTest : public testing::TestWithParam<CalendarView> {
 protected:
  Calendar calendar_{GetParam()};
};

}  // namespace

TEST_P(TimelineGeometryTest, EveryDayIsFoundWhereItIsDrawn) {
  for (Date day = Date::FromYmd(2023, 1, 1); day < Date::FromYmd(2026, 1, 1);
       day = day.AddDays(1)) {
    ASSERT_EQ(calendar_.DayAt(calendar_.CenterOf(day, BandPart::kDayStrip)),
              day)
        << day.Year() << '-' << day.Month() << '-' << day.Day();
  }
}

TEST_P(TimelineGeometryTest, BesideTheDayStripIsNoDay) {
  const Date day = Date::FromYmd(2024, 6, 1);

  EXPECT_FALSE(
      calendar_.DayAt(calendar_.CenterOf(day, BandPart::kEntryLabels)));
  EXPECT_FALSE(calendar_.DayAt(calendar_.CenterOf(day, BandPart::kCoverage)));
  EXPECT_FALSE(calendar_.DayAt({-1.0F, 100.0F}));
}

INSTANTIATE_TEST_SUITE_P(Views, TimelineGeometryTest,
                         testing::Values(CalendarView::kYearPerRow,
                                         CalendarView::kAllYearsInOneRow));

TEST(DayAtTest, ACommonYearEndsADayShortOfItsRow) {
  const Calendar calendar(CalendarView::kYearPerRow);
  glm::vec2 point =
      calendar.CenterOf(Date::FromYmd(2023, 12, 31), BandPart::kDayStrip);
  point.x += calendar.layout.DayWidth();

  EXPECT_FALSE(calendar.DayAt(point));
}

TEST(NearestDayTest, FollowsThePointerOffTheDayStrip) {
  const Calendar calendar(CalendarView::kYearPerRow);
  const Date day = Date::FromYmd(2024, 6, 1);

  EXPECT_EQ(calendar.NearestDay(calendar.CenterOf(day, BandPart::kCoverage)),
            day);
  const float height = calendar.CenterOf(day, BandPart::kDayStrip).y;
  EXPECT_EQ(calendar.NearestDay({-1000.0F, height}), Date::FromYmd(2024, 1, 1));
  EXPECT_EQ(calendar.NearestDay({1000.0F, height}),
            Date::FromYmd(2024, 12, 31));
}

TEST(NearestDayTest, TakesTheOutermostRowBeyondTheCalendar) {
  const Calendar calendar(CalendarView::kYearPerRow);
  const float below =
      calendar.CenterOf(Date::FromYmd(2023, 1, 1), BandPart::kDayStrip).y;
  const float above =
      calendar.CenterOf(Date::FromYmd(2025, 1, 1), BandPart::kDayStrip).y;
  const float outward = above > below ? 1000.0F : -1000.0F;

  EXPECT_EQ(calendar.NearestDay({-1000.0F, above + outward}).Year(), 2025);
  EXPECT_EQ(calendar.NearestDay({-1000.0F, below - outward}).Year(), 2023);
}

TEST(GripAtTest, TheOuterEndsAreEdgesAndTheCutAtTheYearIsNot) {
  const Calendar calendar(CalendarView::kYearPerRow);
  const DatePeriod period(Date::FromYmd(2023, 12, 1),
                          Date::FromYmd(2024, 2, 1));

  EXPECT_EQ(calendar.GripOn(period, Date::FromYmd(2023, 12, 1), 0.5F),
            BarGrip::kBegin);
  EXPECT_EQ(calendar.GripOn(period, Date::FromYmd(2023, 12, 31), 0.5F),
            BarGrip::kWhole);
  EXPECT_EQ(calendar.GripOn(period, Date::FromYmd(2024, 1, 1), 0.5F),
            BarGrip::kWhole);
  EXPECT_EQ(calendar.GripOn(period, Date::FromYmd(2024, 1, 31), 0.5F),
            BarGrip::kEnd);
}

TEST(GripAtTest, ASingleDayKeepsAMiddleToMoveItBy) {
  const Calendar calendar(CalendarView::kYearPerRow);
  const Date day = Date::FromYmd(2024, 6, 1);
  const DatePeriod period(day, day.AddDays(1));

  EXPECT_EQ(calendar.GripOn(period, day, 0.1F), BarGrip::kBegin);
  EXPECT_EQ(calendar.GripOn(period, day, 0.5F), BarGrip::kWhole);
  EXPECT_EQ(calendar.GripOn(period, day, 0.9F), BarGrip::kEnd);
}
