#ifndef DATE_ENTRY_EDITOR_HPP
#define DATE_ENTRY_EDITOR_HPP

#include <cstddef>
#include <functional>
#include <glm/vec2.hpp>
#include <optional>
#include <vector>

#include "../../domain/date.hpp"
#include "../../domain/date_entry.hpp"
#include "../../domain/date_entry_store.hpp"
#include "../../domain/date_period.hpp"
#include "../../domain/state_topics.hpp"
#include "graphics/pick_id.hpp"
#include "timeline_geometry.hpp"

// Application: editing the date entries straight in the canvas.
//
// A drag moves a whole bar or one of its edges, once the bar is selected. While
// it runs the editor publishes a preview; the store hears of it once, at the
// end. Rescheduling along the way would sort the entries anew and, where the
// years follow the entries, pull the rows away from under the pointer.
class DateEntryEditor {
 public:
  // What the editor has to know about the calendar on the page. The rendering
  // adapter knows it; injected, the editor stays free of it.
  struct CalendarAccess {
    std::function<std::optional<PickId>(glm::vec2)> pick;
    // The day drawn at a point; empty beside the day strip.
    std::function<std::optional<Date>(glm::vec2)> day_at;
    std::function<Date(glm::vec2)> nearest_day;
    // What a point takes hold of on the bar of an entry, given how far an edge
    // reaches into it.
    std::function<timeline_geometry::BarGrip(std::size_t, glm::vec2, float)>
        grip_at;
    std::function<bool(std::size_t)> is_selected;
    std::function<void(std::size_t)> select_entry;
  };

  DateEntryEditor(DateEntryStore& entry_store,
                  domain::DateEntryPreviewTopic& preview_topic);

  // Empty takes the calendar away and leaves the editor at rest.
  void SetCalendar(std::optional<CalendarAccess> calendar);

  // A double click on a free day enters that day. The return value says whether
  // the click is consumed.
  bool OnDoubleClick(glm::vec2 page_point);

  // Whether a drag from here would reschedule one end of a selected entry.
  [[nodiscard]] bool IsOnEdge(glm::vec2 page_point, float edge_reach) const;

  // The return value says whether there is a selected entry to drag.
  bool BeginDrag(glm::vec2 page_point, float edge_reach);

  void DragTo(glm::vec2 page_point);

  // The entry takes the period it was dragged to.
  void FinishDrag();

  // The entry stays as it was.
  void CancelDrag();

  // Whoever replaces the entries during a drag takes its entry away.
  void ReceiveDateEntries(const std::vector<DateEntry>& date_entries);

 private:
  [[nodiscard]] static std::optional<std::size_t> SelectedEntryAt(
      const CalendarAccess& calendar, glm::vec2 page_point);

  struct Drag {
    std::size_t entry{0};
    timeline_geometry::BarGrip grip{timeline_geometry::BarGrip::kWhole};
    Date grabbed_day;
    DatePeriod original;
    DatePeriod current;
  };

  // The dragged period with its grip at `day`. An edge stops where one day is
  // left.
  [[nodiscard]] static DatePeriod PeriodAt(const Drag& drag, const Date& day);

  void Preview(Drag& drag, const DatePeriod& period);

  DateEntryStore& entry_store_;
  domain::DateEntryPreviewTopic& preview_topic_;
  std::optional<CalendarAccess> calendar_;
  std::optional<Drag> drag_;
};

#endif  // DATE_ENTRY_EDITOR_HPP
