#include <gtest/gtest.h>

#include <string>

#include "domain/date.hpp"
#include "domain/date_format.hpp"
#include "domain/date_period.hpp"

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

TEST(LocaleDateFormatterTest, NamesTheMonthsInTheLocale) {
  const LocaleDateFormatter german("de_CH");
  ASSERT_EQ(german.MonthNames().size(), 12U);
  EXPECT_EQ(german.MonthNames().front(), "Jan");
  EXPECT_EQ(german.MonthNames().at(2), "Mär");
  EXPECT_EQ(german.MonthNames().back(), "Dez");

  EXPECT_EQ(LocaleDateFormatter("fr_CH").MonthNames().at(1), "févr.");
  EXPECT_EQ(LocaleDateFormatter("ja_JP").MonthNames().front(), "1月");
}

TEST(LocaleDateFormatterTest, FormatsYearsInTheLocale) {
  const DatePeriod one(Date::FromYmd(2024, 1, 1), Date::FromYmd(2025, 1, 1));
  const DatePeriod several(Date::FromYmd(2020, 1, 1),
                           Date::FromYmd(2025, 1, 1));

  const LocaleDateFormatter german("de_CH");
  EXPECT_EQ(german.FormatYears(one), "2024");
  EXPECT_EQ(german.FormatYears(several), "2020–2024");

  const LocaleDateFormatter japanese("ja_JP");
  EXPECT_EQ(japanese.FormatYears(one), "2024年");
}

// The page lays out Gregorian months and years, whatever calendar the locale
// prefers: Thai counts Buddhist years, Persian months begin in March.
TEST(LocaleDateFormatterTest, MonthsAndYearsStayGregorian) {
  const DatePeriod year(Date::FromYmd(2024, 1, 1), Date::FromYmd(2025, 1, 1));

  EXPECT_EQ(LocaleDateFormatter("th_TH").FormatYears(year), "2024");
  EXPECT_EQ(LocaleDateFormatter("fa_IR").MonthNames().front(), "ژانویه");
}

TEST(LocaleDateFormatterTest, YearsBeforeTheGregorianReformKeepTheirNumber) {
  const LocaleDateFormatter formatter("de_CH");
  EXPECT_EQ(formatter.FormatYears(DatePeriod(Date::FromYmd(1400, 1, 1),
                                             Date::FromYmd(1401, 1, 1))),
            "1400");
}
