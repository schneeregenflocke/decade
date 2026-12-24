#include <gtest/gtest.h>

#include "domain/date.hpp"
#include "infrastructure/persistence/iso_date.hpp"

TEST(IsoDateTest, DatesRoundTrip) {
  const Date date = Date::FromYmd(1998, 9, 23);
  EXPECT_EQ(persistence::DateToIsoString(date), "1998-09-23");
  EXPECT_EQ(persistence::DateFromIsoString("1998-09-23"), date);
}

TEST(IsoDateTest, InvalidDateIsEmptyString) {
  EXPECT_EQ(persistence::DateToIsoString(Date()), "");
  EXPECT_FALSE(persistence::DateFromIsoString("").IsValid());
  EXPECT_FALSE(persistence::DateFromIsoString("garbage").IsValid());
  EXPECT_FALSE(persistence::DateFromIsoString("1998/09/23").IsValid());
  EXPECT_FALSE(persistence::DateFromIsoString("1998-1a-23").IsValid());
}
