#ifndef CALENDAR_CONFIG_HPP
#define CALENDAR_CONFIG_HPP

#include <array>
#include <cstddef>

#include "band_part.hpp"
#include "calendar_sizing.hpp"
#include "calendar_view.hpp"
#include "date_period.hpp"

// Pure domain value: the year span of the calendar, stored as the half-open
// period [Jan 1 first_year, Jan 1 last_year + 1). There is no serialization or
// signal here -> copyable. Persistence lives non-intrusively in the
// infrastructure layer.
class CalendarSpan {
 public:
  struct YearSpan {
    int first_year;
    int last_year;
  };

  CalendarSpan();

  void SetYears(YearSpan years);

  [[nodiscard]] std::size_t YearCount() const;

  [[nodiscard]] int FirstYear() const;

  [[nodiscard]] int LastYear() const;

  [[nodiscard]] const DatePeriod& Period() const;

  [[nodiscard]] bool ShowsYear(int year) const;

  friend bool operator==(const CalendarSpan&, const CalendarSpan&) = default;

 private:
  static constexpr int kDefaultStartYear = 2000;
  static constexpr int kDefaultEndYear = 2010;

  DatePeriod span_;
};

// Pure domain value: the full calendar configuration. Rule of Zero (no signal,
// no hand-written copy/move) -> freely and correctly copyable.
class CalendarConfig : public CalendarSpan {
 public:
  [[nodiscard]] CalendarView View() const;
  void SetView(CalendarView view);

  [[nodiscard]] bool IsFitYearsToEntries() const;
  void SetFitYearsToEntries(bool fit);

  [[nodiscard]] bool ShowsAnnualCoverage() const;
  void SetShowsAnnualCoverage(bool shows);

  [[nodiscard]] const BandProportions& GetBandProportions() const;
  void SetBandProportions(const BandProportions& proportions);

  // What the layout divides a band by: the fixed millimetres while the height
  // is fixed, the proportions otherwise. A hidden annual coverage gives its
  // part back, while the stored values keep it for later.
  [[nodiscard]] std::array<float, kBandPartCount> LaidOutBandParts() const;

  [[nodiscard]] const CalendarSizing& Sizing() const;
  void SetSizing(const CalendarSizing& sizing);

  friend bool operator==(const CalendarConfig&,
                         const CalendarConfig&) = default;

 private:
  static constexpr float kProportionSmall = 25.0F;
  static constexpr float kProportionMedium = 50.0F;
  static constexpr float kProportionLarge = 100.0F;

  CalendarView view_{CalendarView::kYearPerRow};
  bool fit_years_to_entries_{true};
  bool shows_annual_coverage_{true};
  BandProportions band_proportions_{
      kProportionSmall,  kProportionLarge, kProportionMedium, kProportionLarge,
      kProportionMedium, kProportionLarge, kProportionSmall,
  };
  CalendarSizing sizing_;
};
#endif  // CALENDAR_CONFIG_HPP
