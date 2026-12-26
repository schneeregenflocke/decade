#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "domain/date.hpp"
#include "domain/date_period.hpp"
#include "domain/locale_format.hpp"

// All tests pin an explicit locale so they are independent of the machine the
// suite runs on.

TEST(LocaleFormatterTest, FormatsWithFourDigitYear) {
  LocaleFormatter formatter("de_CH");
  EXPECT_EQ(formatter.Format(Date::FromYmd(2030, 6, 10)), "10.06.2030");
}

TEST(LocaleFormatterTest, FormatsInvalidDateAsPlaceholder) {
  LocaleFormatter formatter("de_CH");
  EXPECT_EQ(formatter.Format(Date()), "invalid date");
}

TEST(LocaleFormatterTest, ParsesFullYear) {
  LocaleFormatter formatter("de_CH");
  EXPECT_EQ(formatter.Parse("23.09.1998"), Date::FromYmd(1998, 9, 23));
}

TEST(LocaleFormatterTest, ParsesTwoDigitYearViaPivot) {
  LocaleFormatter formatter("de_CH");
  // ICU pivots 2-digit years into a window around the current date; "98" must
  // land on 1998 for the foreseeable future.
  EXPECT_EQ(formatter.Parse("23.09.98"), Date::FromYmd(1998, 9, 23));
}

TEST(LocaleFormatterTest, ParseRejectsGarbage) {
  LocaleFormatter formatter("de_CH");
  EXPECT_FALSE(formatter.Parse("not a date").IsValid());
  EXPECT_FALSE(formatter.Parse("").IsValid());
}

// Regression: only the beginning got read, so a row in another CSV dialect
// silently turned into a single day.
TEST(LocaleFormatterTest, ParseRejectsTextBehindTheDate) {
  LocaleFormatter formatter("de_CH");
  EXPECT_FALSE(formatter.Parse("23.09.1998;24.11.1998").IsValid());
  EXPECT_FALSE(formatter.Parse("23.09.1998abc").IsValid());
}

// Regression: ICU rolled these over, 1998-09-23 into 18.02.2029.
TEST(LocaleFormatterTest, ParseRejectsDaysThatDoNotExist) {
  LocaleFormatter formatter("de_CH");
  EXPECT_FALSE(formatter.Parse("1998-09-23").IsValid());
  EXPECT_FALSE(formatter.Parse("31.02.2020").IsValid());
  EXPECT_FALSE(formatter.Parse("29.02.2001").IsValid());
  EXPECT_FALSE(formatter.Parse("23.13.2001").IsValid());
  EXPECT_EQ(formatter.Parse("29.02.2000"), Date::FromYmd(2000, 2, 29));
}

TEST(LocaleFormatterTest, ParseAcceptsOtherSpellingsOfTheDate) {
  LocaleFormatter formatter("de_CH");
  for (const auto* text : {" 23.09.1998 ", "23.9.1998", "23/09/1998",
                           "23-09-1998", "23 09 1998"}) {
    EXPECT_EQ(formatter.Parse(text), Date::FromYmd(1998, 9, 23)) << text;
  }
}

TEST(LocaleFormatterTest, RoundTripsAcrossLocales) {
  for (const auto* locale_name : {"de_CH", "en_US", "ja_JP"}) {
    LocaleFormatter formatter(locale_name);
    const Date date = Date::FromYmd(2031, 12, 1);
    EXPECT_EQ(formatter.Parse(formatter.Format(date)), date)
        << "locale: " << locale_name;
  }
}

TEST(LocaleFormatterTest, RoundTripsDistantYears) {
  LocaleFormatter formatter("de_CH");
  for (const int year : {1492, 1930, 2150}) {
    const Date date = Date::FromYmd(year, 7, 4);
    EXPECT_EQ(formatter.Parse(formatter.Format(date)), date)
        << "year: " << year;
  }
}

TEST(LocaleFormatterTest, NamesTheMonthsInTheLocale) {
  const LocaleFormatter german("de_CH");
  ASSERT_EQ(german.MonthNames().size(), 12U);
  EXPECT_EQ(german.MonthNames().front(), "Jan");
  EXPECT_EQ(german.MonthNames().at(2), "Mär");
  EXPECT_EQ(german.MonthNames().back(), "Dez");

  EXPECT_EQ(LocaleFormatter("fr_CH").MonthNames().at(1), "févr.");
  EXPECT_EQ(LocaleFormatter("ja_JP").MonthNames().front(), "1月");
}

TEST(LocaleFormatterTest, FormatsYearsInTheLocale) {
  const DatePeriod one(Date::FromYmd(2024, 1, 1), Date::FromYmd(2025, 1, 1));
  const DatePeriod several(Date::FromYmd(2020, 1, 1),
                           Date::FromYmd(2025, 1, 1));

  const LocaleFormatter german("de_CH");
  EXPECT_EQ(german.FormatYears(one), "2024");
  EXPECT_EQ(german.FormatYears(several), "2020–2024");

  const LocaleFormatter japanese("ja_JP");
  EXPECT_EQ(japanese.FormatYears(one), "2024年");
}

TEST(LocaleFormatterTest, FormatsAQuarterInTheLocale) {
  const Date may = Date::FromYmd(2030, 5, 1);
  EXPECT_EQ(LocaleFormatter("de_CH").FormatQuarter(may), "Q2 2030");
  EXPECT_EQ(LocaleFormatter("fr_CH").FormatQuarter(may), "T2 2030");
}

TEST(LocaleFormatterTest, FormatsMonthsFromTheFirstToTheLast) {
  const DatePeriod half(Date::FromYmd(2030, 1, 1), Date::FromYmd(2030, 7, 1));
  EXPECT_EQ(LocaleFormatter("de_CH").FormatMonths(half), "Jan.–Juni 2030");
}

// The page lays out Gregorian months and years, whatever calendar the locale
// prefers: Thai counts Buddhist years, Persian months begin in March.
TEST(LocaleFormatterTest, MonthsAndYearsStayGregorian) {
  const DatePeriod year(Date::FromYmd(2024, 1, 1), Date::FromYmd(2025, 1, 1));

  EXPECT_EQ(LocaleFormatter("th_TH").FormatYears(year), "2024");
  EXPECT_EQ(LocaleFormatter("fa_IR").MonthNames().front(), "ژانویه");
}

TEST(LocaleFormatterTest, YearsBeforeTheGregorianReformKeepTheirNumber) {
  const LocaleFormatter formatter("de_CH");
  EXPECT_EQ(formatter.FormatYears(DatePeriod(Date::FromYmd(1400, 1, 1),
                                             Date::FromYmd(1401, 1, 1))),
            "1400");
}

TEST(LocaleFormatterTest, SwitchesTheLocaleAndGoesBackToTheDefault) {
  LocaleFormatter formatter("de_CH");
  const Date date = Date::FromYmd(2030, 6, 10);

  formatter.UseLocale("en_US");
  EXPECT_EQ(formatter.LocaleName(), "en_US");
  EXPECT_EQ(formatter.Format(date), "6/10/2030");
  EXPECT_EQ(formatter.Parse("6/10/2030"), date);
  EXPECT_EQ(formatter.MonthNames().back(), "Dec");

  formatter.UseLocale("");
  EXPECT_EQ(formatter.LocaleName(), "de_CH");
  EXPECT_EQ(formatter.Format(date), "10.06.2030");
}

TEST(LocaleFormatterTest, FormatsPercentagesWithOneDecimal) {
  EXPECT_EQ(LocaleFormatter("de_CH").FormatPercent(0.4186), "41.9%");
  EXPECT_EQ(LocaleFormatter("en_US").FormatPercent(1.0), "100.0%");
  EXPECT_EQ(LocaleFormatter("de_DE").FormatPercent(0.5), "50,0\u00A0%");
}

// A locale that threw would end the program from inside a slot.
TEST(LocaleFormatterTest, EveryAvailableLocaleWorks) {
  const std::vector<LocaleChoice> choices = AvailableLocales();
  ASSERT_FALSE(choices.empty());
  LocaleFormatter formatter("de_CH");
  const Date date = Date::FromYmd(2031, 12, 1);
  for (const LocaleChoice& choice : choices) {
    ASSERT_NO_THROW(formatter.UseLocale(choice.name)) << choice.name;
    EXPECT_TRUE(IsAvailableLocale(choice.name)) << choice.name;
    EXPECT_FALSE(choice.label.empty()) << choice.name;
    EXPECT_GE(formatter.MonthNames().size(), 12U) << choice.name;
    EXPECT_EQ(formatter.Parse(formatter.Format(date)), date) << choice.name;
  }
  EXPECT_FALSE(IsAvailableLocale("nowhere"));
}
