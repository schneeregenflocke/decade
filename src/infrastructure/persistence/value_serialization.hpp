#ifndef VALUE_SERIALIZATION_HPP
#define VALUE_SERIALIZATION_HPP

// The JSON shape of the domain values, over their public API alone: the domain
// knows no file format, and this component owns the one on disk.
//
// FromJson overwrites the fields the object carries and leaves the others as
// the value holds them. Handing in a default value therefore reads a file from
// another version, and unknown fields go unnoticed.

#include <QtCore/qstringfwd.h>

#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>
#include <string>
#include <utility>
#include <vector>

#include "../../domain/calendar_config.hpp"
#include "../../domain/calendar_sizing.hpp"
#include "../../domain/calendar_view.hpp"
#include "../../domain/date_category.hpp"
#include "../../domain/date_entry.hpp"
#include "../../domain/font_config.hpp"
#include "../../domain/locale_config.hpp"
#include "../../domain/page_setup_config.hpp"
#include "../../domain/png_export_config.hpp"
#include "../../domain/shape_configuration.hpp"
#include "../../domain/title_config.hpp"
#include "json_fields.hpp"

namespace persistence {

namespace serialization_detail {

// A number no view carries — a file from a later version — falls back to a
// year per row rather than into an enumerator nobody handles.
CalendarView CalendarViewFromNumber(int number);

}  // namespace serialization_detail

[[nodiscard]] QJsonObject ToJson(const DateCategory& category);
void FromJson(const QJsonObject& object, DateCategory& category);

// Only the primary state is persisted: the half-open interval (interval_end
// is exclusive) and the category. DateEntryStore::ReceiveDateEntries derives
// the rest.
[[nodiscard]] QJsonObject ToJson(const DateEntry& entry);
void FromJson(const QJsonObject& object, DateEntry& entry);

[[nodiscard]] QJsonObject ToJson(const PageSetupConfig& config);
void FromJson(const QJsonObject& object, PageSetupConfig& config);

[[nodiscard]] QJsonObject ToJson(const PngExportConfig& config);
void FromJson(const QJsonObject& object, PngExportConfig& config);

[[nodiscard]] QJsonObject ToJson(const FontConfig& config);
void FromJson(const QJsonObject& object, FontConfig& config);

[[nodiscard]] QJsonObject ToJson(const LocaleConfig& config);
void FromJson(const QJsonObject& object, LocaleConfig& config);

[[nodiscard]] QJsonObject ToJson(const TitleConfig& config);
void FromJson(const QJsonObject& object, TitleConfig& config);

[[nodiscard]] QJsonObject ToJson(const ShapeConfiguration& config);
void FromJson(const QJsonObject& object, ShapeConfiguration& config);

[[nodiscard]] QJsonObject ToJson(const ShapeConfigSet& set);
void FromJson(const QJsonObject& object, ShapeConfigSet& set);

[[nodiscard]] QJsonObject ToJson(const CalendarSizing& sizing);
void FromJson(const QJsonObject& object, CalendarSizing& sizing);

[[nodiscard]] QJsonObject ToJson(const CalendarConfig& config);
void FromJson(const QJsonObject& object, CalendarConfig& config);

template <typename Value>
[[nodiscard]] QJsonArray ToJson(const std::vector<Value>& values) {
  QJsonArray array;
  for (const Value& value : values) {
    array.append(ToJson(value));
  }
  return array;
}

template <typename Value>
[[nodiscard]] std::vector<Value> ReadValues(const QJsonObject& object,
                                            QLatin1StringView key) {
  std::vector<Value> values;
  for (const QJsonObject& item : json_fields::ReadObjects(object, key)) {
    Value value;
    json_fields::ReadAt(json_fields::ItemPlace(key, values.size()),
                        [&] { FromJson(item, value); });
    values.push_back(std::move(value));
  }
  return values;
}

}  // namespace persistence

#endif  // VALUE_SERIALIZATION_HPP
