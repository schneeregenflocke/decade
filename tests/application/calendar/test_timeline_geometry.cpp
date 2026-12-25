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
    ASSERT_EQ(calendar_.DayAt(calendar_.CenterOf(day, BandPart::kDays)), day)
        << day.Year() << '-' << day.Month() << '-' << day.Day();
  }
}

TEST_P(TimelineGeometryTest, BesideTheDaysIsNoDay) {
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
      calendar.CenterOf(Date::FromYmd(2023, 12, 31), BandPart::kDays);
  point.x += calendar.layout.DayWidth();

  EXPECT_FALSE(calendar.DayAt(point));
}
