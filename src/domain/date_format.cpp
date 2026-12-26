#include "date_format.hpp"

#include <unicode/datefmt.h>
#include <unicode/dtfmtsym.h>
#include <unicode/dtitvfmt.h>
#include <unicode/fieldpos.h>
#include <unicode/gregocal.h>
#include <unicode/locid.h>
#include <unicode/parsepos.h>
#include <unicode/smpdtfmt.h>
#include <unicode/stringpiece.h>
#include <unicode/timezone.h>
#include <unicode/ucal.h>
#include <unicode/umachine.h>
#include <unicode/unistr.h>
#include <unicode/utypes.h>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "date.hpp"
#include "date_period.hpp"

namespace {

std::unique_ptr<icu::GregorianCalendar> ProlepticCalendar(UErrorCode& status) {
  auto calendar = std::make_unique<icu::GregorianCalendar>(
      *icu::TimeZone::getGMT(), status);
  calendar->setGregorianChange(std::numeric_limits<UDate>::lowest(), status);
  return calendar;
}

std::vector<std::string> AbbreviatedMonthNames(const icu::Locale& locale,
                                               UErrorCode& status) {
  const icu::DateFormatSymbols symbols(locale, status);
  int32_t count = 0;
  const icu::UnicodeString* months =
      symbols.getMonths(count, icu::DateFormatSymbols::STANDALONE,
                        icu::DateFormatSymbols::ABBREVIATED);
  std::vector<std::string> names;
  for (const icu::UnicodeString& month :
       std::span(months, static_cast<std::size_t>(count))) {
    month.toUTF8String(names.emplace_back());
  }
  return names;
}

}  // namespace

LocaleDateFormatter::LocaleDateFormatter()
    : LocaleDateFormatter(std::string()) {}

LocaleDateFormatter::LocaleDateFormatter(const std::string& locale_name) {
  const icu::Locale locale = locale_name.empty()
                                 ? icu::Locale::getDefault()
                                 : icu::Locale(locale_name.c_str());
  UErrorCode status = U_ZERO_ERROR;

  // The locale's short date pattern is the parse pattern; the format
  // pattern additionally gets the year widened to 4 digits.
  icu::UnicodeString pattern("yyyy-MM-dd");  // fallback
  const std::unique_ptr<icu::DateFormat> locale_format(
      icu::DateFormat::createDateInstance(icu::DateFormat::kShort, locale));
  if (const auto* simple =
          dynamic_cast<icu::SimpleDateFormat*>(locale_format.get())) {
    simple->toPattern(pattern);
  }

  parse_formatter_ =
      std::make_unique<icu::SimpleDateFormat>(pattern, locale, status);
  format_formatter_ = std::make_unique<icu::SimpleDateFormat>(
      WidenYearPattern(pattern), locale, status);
  // Same conventions as detail/icu_date_backend.hpp: fixed GMT (exact day
  // arithmetic) and proleptic Gregorian for the whole supported year range.
  calendar_ = ProlepticCalendar(status);
  if (U_FAILURE(status) != 0) {
    throw std::runtime_error("ICU date formatter construction failed");
  }

  // A lenient calendar rolls a day that does not exist over: 31.02. turns into
  // 02.03., and an ISO date in a day-first locale into a date decades away.
  calendar_->setLenient(static_cast<UBool>(false));
  for (auto* formatter : {parse_formatter_.get(), format_formatter_.get()}) {
    formatter->setTimeZone(*icu::TimeZone::getGMT());
    formatter->setLenient(static_cast<UBool>(true));
    formatter->adoptCalendar(ProlepticCalendar(status).release());
  }

  // Some locales count in a calendar of their own, Thai in the Buddhist one,
  // while the page lays out Gregorian months and years.
  icu::Locale gregorian_locale(locale);
  gregorian_locale.setKeywordValue("calendar", "gregorian", status);
  month_names_ = AbbreviatedMonthNames(gregorian_locale, status);
  years_formatter_.reset(icu::DateIntervalFormat::createInstance(
      icu::UnicodeString("y"), gregorian_locale, status));
  if (U_FAILURE(status) != 0) {
    throw std::runtime_error("ICU date formatter setup failed");
  }
}

std::string LocaleDateFormatter::Format(const Date& date) {
  if (!date.IsValid()) {
    return "invalid date";
  }
  UErrorCode status = U_ZERO_ERROR;
  calendar_->clear();
  calendar_->set(date.Year(), date.Month() - 1, date.Day());
  const UDate millis = calendar_->getTime(status);
  if (U_FAILURE(status) != 0) {
    return "invalid date";
  }
  icu::UnicodeString target;
  icu::FieldPosition ignore(icu::FieldPosition::DONT_CARE);
  format_formatter_->format(millis, target, ignore);
  std::string result;
  target.toUTF8String(result);
  return result;
}

Date LocaleDateFormatter::Parse(const std::string& text) {
  icu::UnicodeString source =
      icu::UnicodeString::fromUTF8(icu::StringPiece(text));
  source.trim();
  icu::ParsePosition position(0);
  calendar_->clear();
  parse_formatter_->parse(source, *calendar_, position);
  if (position.getIndex() == 0 || position.getIndex() != source.length()) {
    return {};
  }
  UErrorCode status = U_ZERO_ERROR;
  const int year = calendar_->get(UCAL_YEAR, status);
  const int month = calendar_->get(UCAL_MONTH, status) + 1;
  const int day = calendar_->get(UCAL_DATE, status);
  if (U_FAILURE(status) != 0) {
    return {};
  }
  return Date::FromYmd(year, month, day);
}

const std::vector<std::string>& LocaleDateFormatter::MonthNames() const {
  return month_names_;
}

std::string LocaleDateFormatter::FormatYears(const DatePeriod& period) const {
  UErrorCode status = U_ZERO_ERROR;
  const auto calendar_at = [&status](const Date& date) {
    auto calendar = ProlepticCalendar(status);
    calendar->clear();
    calendar->set(date.Year(), date.Month() - 1, date.Day());
    return calendar;
  };
  const auto first = calendar_at(period.Begin());
  const auto last = calendar_at(period.Last());
  icu::UnicodeString target;
  icu::FieldPosition ignore(icu::FieldPosition::DONT_CARE);
  years_formatter_->format(*first, *last, target, ignore, status);
  if (U_FAILURE(status) != 0) {
    return "invalid period";
  }
  std::string result;
  target.toUTF8String(result);
  return result;
}

icu::UnicodeString LocaleDateFormatter::WidenYearPattern(
    const icu::UnicodeString& pattern) {
  const int32_t start = pattern.indexOf(u'y');
  if (start < 0) {
    return pattern;
  }
  int32_t end = start;
  while (end < pattern.length() && pattern.charAt(end) == u'y') {
    ++end;
  }
  if (end - start != 2) {
    return pattern;
  }
  icu::UnicodeString widened(pattern);
  widened.insert(start, icu::UnicodeString("yy"));
  return widened;
}
