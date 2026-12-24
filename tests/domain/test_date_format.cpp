#include <gtest/gtest.h>

#include <string>

#include "domain/date.hpp"
#include "domain/date_format.hpp"

// All tests pin an explicit locale so they are independent of the machine the
// suite runs on.

TEST(LocaleDateFormatterTest, FormatsWithFourDigitYear) {
  LocaleDateFormatter formatter("de_CH");
  EXPECT_EQ(formatter.Format(Date::FromYmd(2030, 6, 10)), "10.06.2030");
}

TEST(LocaleDateFormatterTest, FormatsInvalidDateAsPlaceholder) {
  LocaleDateFormatter formatter("de_CH");
  EXPECT_EQ(formatter.Format(Date()), "invalid date");
}

TEST(LocaleDateFormatterTest, ParsesFullYear) {
  LocaleDateFormatter formatter("de_CH");
  EXPECT_EQ(formatter.Parse("23.09.1998"), Date::FromYmd(1998, 9, 23));
}

TEST(LocaleDateFormatterTest, ParsesTwoDigitYearViaPivot) {
  LocaleDateFormatter formatter("de_CH");
  // ICU pivots 2-digit years into a window around the current date; "98" must
  // land on 1998 for the foreseeable future.
  EXPECT_EQ(formatter.Parse("23.09.98"), Date::FromYmd(1998, 9, 23));
}

TEST(LocaleDateFormatterTest, ParseRejectsGarbage) {
  LocaleDateFormatter formatter("de_CH");
  EXPECT_FALSE(formatter.Parse("not a date").IsValid());
  EXPECT_FALSE(formatter.Parse("").IsValid());
}

// Regression: only the beginning got read, so a row in another CSV dialect
// silently turned into a single day.
TEST(LocaleDateFormatterTest, ParseRejectsTextBehindTheDate) {
  LocaleDateFormatter formatter("de_CH");
  EXPECT_FALSE(formatter.Parse("23.09.1998;24.11.1998").IsValid());
  EXPECT_FALSE(formatter.Parse("23.09.1998abc").IsValid());
}

// Regression: ICU rolled these over, 1998-09-23 into 18.02.2029.
TEST(LocaleDateFormatterTest, ParseRejectsDaysThatDoNotExist) {
  LocaleDateFormatter formatter("de_CH");
  EXPECT_FALSE(formatter.Parse("1998-09-23").IsValid());
  EXPECT_FALSE(formatter.Parse("31.02.2020").IsValid());
  EXPECT_FALSE(formatter.Parse("29.02.2001").IsValid());
  EXPECT_FALSE(formatter.Parse("23.13.2001").IsValid());
  EXPECT_EQ(formatter.Parse("29.02.2000"), Date::FromYmd(2000, 2, 29));
}

TEST(LocaleDateFormatterTest, ParseAcceptsOtherSpellingsOfTheDate) {
  LocaleDateFormatter formatter("de_CH");
  for (const auto* text : {" 23.09.1998 ", "23.9.1998", "23/09/1998",
                           "23-09-1998", "23 09 1998"}) {
    EXPECT_EQ(formatter.Parse(text), Date::FromYmd(1998, 9, 23)) << text;
  }
}

TEST(LocaleDateFormatterTest, RoundTripsAcrossLocales) {
  for (const auto* locale_name : {"de_CH", "en_US", "ja_JP"}) {
    LocaleDateFormatter formatter(locale_name);
    const Date date = Date::FromYmd(2031, 12, 1);
    EXPECT_EQ(formatter.Parse(formatter.Format(date)), date)
        << "locale: " << locale_name;
  }
}

TEST(LocaleDateFormatterTest, RoundTripsDistantYears) {
  LocaleDateFormatter formatter("de_CH");
  for (const int year : {1492, 1930, 2150}) {
    const Date date = Date::FromYmd(year, 7, 4);
    EXPECT_EQ(formatter.Parse(formatter.Format(date)), date)
        << "year: " << year;
  }
}
