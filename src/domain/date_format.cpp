#include "date_format.hpp"

#include <unicode/datefmt.h>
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

#include <cstdint>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>

#include "date.hpp"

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
  calendar_ = std::make_unique<icu::GregorianCalendar>(*icu::TimeZone::getGMT(),
                                                       status);
  if (U_FAILURE(status) != 0) {
    throw std::runtime_error("ICU date formatter construction failed");
  }

  // Same conventions as detail/icu_date_backend.hpp: fixed GMT (exact day
  // arithmetic) and proleptic Gregorian for the whole supported year range.
  calendar_->setGregorianChange(std::numeric_limits<UDate>::lowest(), status);
  // A lenient calendar rolls a day that does not exist over: 31.02. turns into
  // 02.03., and an ISO date in a day-first locale into a date decades away.
  calendar_->setLenient(static_cast<UBool>(false));
  for (auto* formatter : {parse_formatter_.get(), format_formatter_.get()}) {
    formatter->setTimeZone(*icu::TimeZone::getGMT());
    formatter->setLenient(static_cast<UBool>(true));
    auto proleptic = std::make_unique<icu::GregorianCalendar>(
        *icu::TimeZone::getGMT(), status);
    proleptic->setGregorianChange(std::numeric_limits<UDate>::lowest(), status);
    formatter->adoptCalendar(proleptic.release());
  }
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
