#ifndef DATE_ENTRY_HPP
#define DATE_ENTRY_HPP

#include "date_period.hpp"

class DateEntry {
 public:
  DateEntry() = default;  // both periods invalid until set

  [[nodiscard]] const DatePeriod& GetDateInterval() const;
  void SetDateInterval(const DatePeriod& value);

  // The days between this entry and the next one that no entry occupies: empty
  // where they touch or overlap, null for the last entry.
  [[nodiscard]] const DatePeriod& GetDateInterInterval() const;
  void SetDateInterInterval(const DatePeriod& value);

  [[nodiscard]] int GetNumber() const;
  void SetNumber(int number);

  [[nodiscard]] int GetCategory() const;
  void SetCategory(int category);

  friend bool operator==(const DateEntry&, const DateEntry&) = default;

 private:
  DatePeriod date_interval_;
  DatePeriod date_inter_interval_;
  int number_{0};
  int category_{0};
};
#endif  // DATE_ENTRY_HPP
