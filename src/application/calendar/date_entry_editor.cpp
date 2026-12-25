#include "date_entry_editor.hpp"

#include <algorithm>
#include <cstddef>
#include <glm/ext/vector_float2.hpp>
#include <optional>
#include <utility>
#include <vector>

#include "../../domain/date.hpp"
#include "../../domain/date_entry.hpp"
#include "../../domain/date_entry_store.hpp"
#include "../../domain/date_period.hpp"
#include "../../domain/state_topics.hpp"
#include "graphics/pick_id.hpp"
#include "timeline_geometry.hpp"

using timeline_geometry::BarGrip;

DateEntryEditor::DateEntryEditor(DateEntryStore& entry_store,
                                 domain::DateEntryPreviewTopic& preview_topic)
    : entry_store_(entry_store), preview_topic_(preview_topic) {}

void DateEntryEditor::SetCalendar(std::optional<CalendarAccess> calendar) {
  drag_.reset();
  calendar_ = std::move(calendar);
}

bool DateEntryEditor::OnDoubleClick(glm::vec2 page_point) {
  if (!calendar_ || calendar_->pick(page_point).has_value()) {
    return false;
  }
  const std::optional<Date> day = calendar_->day_at(page_point);
  if (!day) {
    return false;
  }
  DateEntry entry;
  entry.SetDateInterval(PeriodFromInclusiveDates(*day, std::nullopt));
  calendar_->select_entry(entry_store_.AddDateEntry(entry));
  return true;
}

bool DateEntryEditor::IsOnEdge(glm::vec2 page_point, float edge_reach) const {
  if (!calendar_) {
    return false;
  }
  const std::optional<std::size_t> entry =
      SelectedEntryAt(*calendar_, page_point);
  return entry.has_value() &&
         calendar_->grip_at(*entry, page_point, edge_reach) != BarGrip::kWhole;
}

bool DateEntryEditor::BeginDrag(glm::vec2 page_point, float edge_reach) {
  if (!calendar_) {
    return false;
  }
  const std::optional<std::size_t> entry =
      SelectedEntryAt(*calendar_, page_point);
  if (!entry) {
    return false;
  }
  const DatePeriod& period =
      entry_store_.Get().Items().at(*entry).GetDateInterval();
  drag_ = Drag{
      .entry = *entry,
      .grip = calendar_->grip_at(*entry, page_point, edge_reach),
      .grabbed_day = calendar_->nearest_day(page_point),
      .original = period,
      .current = period,
  };
  return true;
}

void DateEntryEditor::DragTo(glm::vec2 page_point) {
  if (!drag_ || !calendar_) {
    return;
  }
  const DatePeriod period =
      PeriodAt(*drag_, calendar_->nearest_day(page_point));
  // Null beyond the years the calendar supports.
  if (!period.IsNull()) {
    Preview(*drag_, period);
  }
}

void DateEntryEditor::FinishDrag() {
  const std::optional<Drag> drag = std::exchange(drag_, std::nullopt);
  if (!drag || !calendar_ || drag->current == drag->original) {
    return;
  }
  calendar_->select_entry(
      entry_store_.RescheduleDateEntry(drag->entry, drag->current));
}

void DateEntryEditor::CancelDrag() {
  if (drag_) {
    Preview(*drag_, drag_->original);
    drag_.reset();
  }
}

void DateEntryEditor::ReceiveDateEntries(
    const std::vector<DateEntry>& /*date_entries*/) {
  drag_.reset();
}

std::optional<std::size_t> DateEntryEditor::SelectedEntryAt(
    const CalendarAccess& calendar, glm::vec2 page_point) {
  const std::optional<PickId> hit = calendar.pick(page_point);
  if (!hit.has_value() || hit->kind != PickId::Kind::kBar ||
      !calendar.is_selected(hit->index)) {
    return std::nullopt;
  }
  return hit->index;
}

DatePeriod DateEntryEditor::PeriodAt(const Drag& drag, const Date& day) {
  const int days = static_cast<int>(Date::DaysBetween(drag.grabbed_day, day));
  const Date begin = drag.original.Begin().AddDays(days);
  const Date end = drag.original.End().AddDays(days);
  switch (drag.grip) {
    case BarGrip::kBegin:
      return {std::min(begin, drag.original.Last()), drag.original.End()};
    case BarGrip::kWhole:
      return {begin, end};
    case BarGrip::kEnd:
      return {drag.original.Begin(),
              std::max(end, drag.original.Begin().AddDays(1))};
  }
  return drag.original;
}

void DateEntryEditor::Preview(Drag& drag, const DatePeriod& period) {
  if (period == drag.current) {
    return;
  }
  drag.current = period;
  preview_topic_.Publish({.entry = drag.entry, .period = period});
}
