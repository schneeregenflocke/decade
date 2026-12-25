#ifndef DATE_ENTRY_PREVIEW_HPP
#define DATE_ENTRY_PREVIEW_HPP

#include <cstddef>

#include "date_period.hpp"

// The period a running drag would give the entry at `entry`. The entries
// themselves stay as they are, their order included.
struct DateEntryPreview {
  std::size_t entry{0};
  DatePeriod period;

  friend bool operator==(const DateEntryPreview&,
                         const DateEntryPreview&) = default;
};

#endif  // DATE_ENTRY_PREVIEW_HPP
