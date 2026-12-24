#include <gtest/gtest.h>

#include "application/calendar/bar_sections.hpp"
#include "graphics/rect.hpp"

namespace {

const RectF kCalendarArea(0.0F, 366.0F, 0.0F, 100.0F);
constexpr float kTextWidth = 20.0F;

RectF BarUpTo(float right) { return {0.0F, right, 10.0F, 15.0F}; }

}  // namespace

TEST(CoverageLabelAreaTest, StandsRightOfTheBar) {
  const RectF label = calendar_sections::CoverageLabelArea(
      BarUpTo(100.0F), kTextWidth, kCalendarArea);

  EXPECT_FLOAT_EQ(label.Left(), 105.0F);
  EXPECT_FLOAT_EQ(label.Width(), kTextWidth);
  EXPECT_FLOAT_EQ(label.Center().y, 12.5F);
}

// #111: the label of a full year stood off the page.
TEST(CoverageLabelAreaTest, MovesInsideTheBarAtTheEndOfTheCalendar) {
  const RectF label = calendar_sections::CoverageLabelArea(
      BarUpTo(366.0F), kTextWidth, kCalendarArea);

  EXPECT_FLOAT_EQ(label.Right(), 361.0F);
  EXPECT_FLOAT_EQ(label.Width(), kTextWidth);
}
