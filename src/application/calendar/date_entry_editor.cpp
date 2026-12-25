#include "date_entry_editor.hpp"

#include <glm/ext/vector_float2.hpp>
#include <optional>
#include <utility>

#include "../../domain/date.hpp"
#include "../../domain/date_entry.hpp"
#include "../../domain/date_entry_store.hpp"
#include "../../domain/date_period.hpp"

DateEntryEditor::DateEntryEditor(DateEntryStore& entry_store)
    : entry_store_(entry_store) {}

void DateEntryEditor::SetCalendar(std::optional<CalendarAccess> calendar) {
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
