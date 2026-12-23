#include "project_io.hpp"

#include <QtCore/qlatin1stringview.h>
#include <QtCore/qstringfwd.h>

#include <QtCore/QByteArray>
#include <QtCore/QFile>
#include <QtCore/QIODevice>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonParseError>
#include <QtCore/QSaveFile>
#include <QtCore/QString>
#include <exception>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "../../domain/calendar_config.hpp"
#include "../../domain/calendar_config_store.hpp"
#include "../../domain/date_category.hpp"
#include "../../domain/date_category_store.hpp"
#include "../../domain/date_entry.hpp"
#include "../../domain/date_entry_store.hpp"
#include "../../domain/page_setup_config.hpp"
#include "../../domain/page_setup_store.hpp"
#include "../../domain/png_export_config.hpp"
#include "../../domain/png_export_config_store.hpp"
#include "../../domain/shape_configuration.hpp"
#include "../../domain/shape_configuration_store.hpp"
#include "../../domain/title_config.hpp"
#include "../../domain/title_config_store.hpp"
#include "json_fields.hpp"
#include "value_serialization.hpp"

using Qt::StringLiterals::operator""_L1;

namespace persistence {
namespace {

// Rises when an existing field changes its name or its meaning. A field that
// merely joins leaves it alone: the readers skip what they do not know and
// default what they miss.
constexpr int kFormatVersion = 1;

QJsonObject ParseProject(const QByteArray& content) {
  QJsonParseError parse_error;
  const QJsonDocument document = QJsonDocument::fromJson(content, &parse_error);
  if (parse_error.error != QJsonParseError::NoError) {
    throw json_fields::FormatError(parse_error.errorString().toStdString() +
                                   " at offset " +
                                   std::to_string(parse_error.offset));
  }
  const QJsonObject project = document.object();
  json_fields::RequireField(project, "format_version"_L1);
  const int version = json_fields::ReadInt(project, "format_version"_L1, 0);
  if (version != kFormatVersion) {
    throw json_fields::FormatError("format version " + std::to_string(version) +
                                   " is not supported");
  }
  return project;
}

template <typename Value>
void ReadSection(const QJsonObject& project, QLatin1StringView key,
                 Value& value) {
  FromJson(json_fields::ReadObject(project, key), value);
}

}  // namespace

std::optional<std::string> LoadProject(
    const std::string& file_path, DateCategoryStore& date_categories_store,
    DateEntryStore& date_entry_store, PageSetupStore& page_setup_store,
    TitleConfigStore& title_config_store,
    ShapeConfigurationStore& shape_configuration_store,
    CalendarConfigStore& calendar_configuration_store,
    PngExportConfigStore& png_export_config_store) {
  QFile file(std::filesystem::path{file_path});
  if (!file.open(QIODevice::ReadOnly)) {
    return "Cannot open project file: " + file_path;
  }

  // Read the whole file into local values first: that way a read error leaves
  // the project state untouched instead of half-overwriting the stores.
  std::vector<DateCategory> date_categories;
  std::vector<DateEntry> date_entries;
  PageSetupConfig page_setup_config{};
  TitleConfig title_config;
  ShapeConfigSet shape_config_set;
  CalendarConfig calendar_config;
  PngExportConfig png_export_config;
  try {
    const QJsonObject project = ParseProject(file.readAll());
    date_categories = ReadValues<DateCategory>(project, "date_categories"_L1);
    date_entries = ReadValues<DateEntry>(project, "date_entries"_L1);
    ReadSection(project, "page_setup"_L1, page_setup_config);
    ReadSection(project, "title"_L1, title_config);
    ReadSection(project, "shapes"_L1, shape_config_set);
    ReadSection(project, "calendar"_L1, calendar_config);
    ReadSection(project, "png_export"_L1, png_export_config);
  } catch (const std::exception& read_error) {
    return "Loading the project file failed: " + std::string(read_error.what());
  }

  // Push the values into the stores through the Receive* inputs, so the change
  // signals fire exactly as on user input. The order counts: categories before
  // entries, because the entry store derives category-dependent state on
  // receipt.
  date_categories_store.ReceiveDateCategories(date_categories);
  date_entry_store.ReceiveDateEntries(date_entries);
  page_setup_store.ReceivePageSetup(page_setup_config);
  title_config_store.ReceiveTitleConfig(title_config);
  shape_configuration_store.ReceiveShapeConfigSet(shape_config_set);
  calendar_configuration_store.ReceiveCalendarConfig(calendar_config);
  png_export_config_store.ReceivePngExportConfig(png_export_config);
  return std::nullopt;
}

std::optional<std::string> SaveProject(
    const std::string& file_path,
    const DateCategoryStore& date_categories_store,
    const DateEntryStore& date_entry_store,
    const PageSetupStore& page_setup_store,
    const TitleConfigStore& title_config_store,
    const ShapeConfigurationStore& shape_configuration_store,
    const CalendarConfigStore& calendar_configuration_store,
    const PngExportConfigStore& png_export_config_store) {
  const QJsonObject project{
      {"format_version"_L1, kFormatVersion},
      {"date_categories"_L1, ToJson(date_categories_store.Get().Items())},
      {"date_entries"_L1, ToJson(date_entry_store.Get().Items())},
      {"page_setup"_L1, ToJson(page_setup_store.Get())},
      {"title"_L1, ToJson(title_config_store.Get())},
      {"shapes"_L1, ToJson(shape_configuration_store.Get())},
      {"calendar"_L1, ToJson(calendar_configuration_store.Get())},
      {"png_export"_L1, ToJson(png_export_config_store.Get())},
  };
  const QByteArray content = QJsonDocument(project).toJson();

  // Writes beside the target and replaces it on commit, so a failed save leaves
  // the previous file as it was.
  QSaveFile file(QString::fromStdString(file_path));
  if (!file.open(QIODevice::WriteOnly)) {
    return "Cannot open file for writing: " + file_path;
  }
  if (file.write(content) != content.size() || !file.commit()) {
    return "Writing to " + file_path + " failed.";
  }
  return std::nullopt;
}

}  // namespace persistence
