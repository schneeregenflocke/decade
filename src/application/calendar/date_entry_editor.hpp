#ifndef DATE_ENTRY_EDITOR_HPP
#define DATE_ENTRY_EDITOR_HPP

#include <cstddef>
#include <functional>
#include <glm/vec2.hpp>
#include <optional>

#include "../../domain/date.hpp"
#include "../../domain/date_entry_store.hpp"
#include "graphics/pick_id.hpp"

// Application: editing the date entries straight in the canvas.
class DateEntryEditor {
 public:
  // What the editor has to know about the calendar on the page. The rendering
  // adapter knows it; injected, the editor stays free of it.
  struct CalendarAccess {
    std::function<std::optional<PickId>(glm::vec2)> pick;
    // The day drawn at a point; empty beside the days.
    std::function<std::optional<Date>(glm::vec2)> day_at;
    std::function<void(std::size_t)> select_entry;
  };

  explicit DateEntryEditor(DateEntryStore& entry_store);

  // Empty takes the calendar away and leaves the editor at rest.
  void SetCalendar(std::optional<CalendarAccess> calendar);

  // A double click on a free day enters that day. The return value says whether
  // the click is consumed.
  bool OnDoubleClick(glm::vec2 page_point);

 private:
  DateEntryStore& entry_store_;
  std::optional<CalendarAccess> calendar_;
};

#endif  // DATE_ENTRY_EDITOR_HPP
