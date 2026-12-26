#ifndef LOCALE_FORMAT_HPP
#define LOCALE_FORMAT_HPP

// Locale-aware date text conversion for the GUI, the page and CSV I/O, built on
// ICU's DateFormat. Replaces the previous hand-rolled locale detection that
// formatted a probe date with std::put_time("%x") and re-parsed it to guess
// the field order.
//
// Output always carries a 4-digit year (the locale's short pattern is widened
// from "yy" to "yyyy"), so round-trips are unambiguous for any year. Parsing
// uses the locale's original short pattern: ICU accepts other separators and
// both 2-digit years (pivoted around the current date, e.g. "98" -> 1998) and
// full years ("1998" -> 1998).
//
// Like detail/icu_date_backend.hpp this component is deliberately ICU-coupled;
// it is the second (and last) replacement point when switching date libraries.

#include <unicode/datefmt.h>
#include <unicode/dtitvfmt.h>
#include <unicode/gregocal.h>
#include <unicode/numfmt.h>
#include <unicode/smpdtfmt.h>
#include <unicode/unistr.h>

#include <memory>
#include <string>
#include <vector>

#include "date.hpp"
#include "date_period.hpp"

class LocaleFormatter {
 public:
  // Speaks `default_locale`, e.g. "de_CH", until told otherwise.
  explicit LocaleFormatter(std::string default_locale);

  // An empty name goes back to the default locale.
  void UseLocale(const std::string& locale_name);

  [[nodiscard]] const std::string& DefaultLocaleName() const;

  // The locale in force, by its ICU name.
  [[nodiscard]] const std::string& LocaleName() const;

  [[nodiscard]] std::string Format(const Date& date) const;

  // Spells the month, abbreviated, so no reader takes it for the day: "Jun 10,
  // 2030".
  [[nodiscard]] std::string FormatWithMonthName(const Date& date) const;

  // Returns an invalid Date unless the whole text is one existing date in this
  // locale.
  [[nodiscard]] Date Parse(const std::string& text);

  // January to December, abbreviated as they stand on their own.
  [[nodiscard]] const std::vector<std::string>& MonthNames() const;

  // The years a period touches: one alone, or the first and the last as a
  // range. Precondition: `period` is not null.
  [[nodiscard]] std::string FormatYears(const DatePeriod& period) const;

  // The quarter `date` lies in and its year: "Q1 2030".
  [[nodiscard]] std::string FormatQuarter(const Date& date) const;

  // The months a period touches, from the first to the last: "Jan – Jun 2030".
  // Precondition: `period` is not null.
  [[nodiscard]] std::string FormatMonths(const DatePeriod& period) const;

  // With one decimal: 0.419 as "41.9%".
  [[nodiscard]] std::string FormatPercent(double ratio) const;

 private:
  [[nodiscard]] std::string FormatWith(const icu::DateFormat& formatter,
                                       const Date& date) const;

  [[nodiscard]] static std::string FormatPeriodWith(
      const icu::DateIntervalFormat& formatter, const DatePeriod& period);

  // "dd.MM.yy" -> "dd.MM.yyyy"; patterns already carrying a 1- or 4-letter
  // year field ("y" formats the full year) pass through unchanged.
  [[nodiscard]] static icu::UnicodeString WidenYearPattern(
      const icu::UnicodeString& pattern);

  std::string default_locale_name_;
  std::string locale_name_;
  std::unique_ptr<icu::SimpleDateFormat> parse_formatter_;
  std::unique_ptr<icu::SimpleDateFormat> format_formatter_;
  std::unique_ptr<icu::DateFormat> month_name_formatter_;
  std::unique_ptr<icu::DateFormat> quarter_formatter_;
  std::unique_ptr<icu::GregorianCalendar> calendar_;
  std::unique_ptr<icu::DateIntervalFormat> years_formatter_;
  std::unique_ptr<icu::DateIntervalFormat> months_formatter_;
  std::unique_ptr<icu::NumberFormat> percent_formatter_;
  std::vector<std::string> month_names_;
};

struct LocaleChoice {
  std::string name;
  std::string label;
};

// Every locale ICU carries, sorted by its English label.
[[nodiscard]] std::vector<LocaleChoice> AvailableLocales();

[[nodiscard]] bool IsAvailableLocale(const std::string& locale_name);

// The English name of a locale: "German (Switzerland)".
[[nodiscard]] std::string LocaleLabel(const std::string& locale_name);

#endif  // LOCALE_FORMAT_HPP
