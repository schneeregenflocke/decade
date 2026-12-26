#include "project_io.hpp"

#include <QtCore/qlatin1stringview.h>
#include <QtCore/qstringfwd.h>

#include <QtCore/QByteArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonParseError>
#include <QtCore/QString>
#include <algorithm>
#include <cstddef>
#include <exception>
#include <expected>
#include <optional>
#include <string>
#include <vector>

#include "../../domain/date_category.hpp"
#include "../../domain/date_entry.hpp"
#include "../../domain/font_config.hpp"
#include "../../domain/project_content.hpp"
#include "file_access.hpp"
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

// The entries name a category by its place in the list, so a number telling
// another place would move them to another category.
std::vector<DateCategory> ReadDateCategories(const QJsonObject& project) {
  std::vector<DateCategory> categories;
  for (const QJsonObject& item :
       json_fields::ReadObjects(project, "date_categories"_L1)) {
    const std::size_t index = categories.size();
    const int place = static_cast<int>(index);
    DateCategory category;
    category.SetNumber(place);
    json_fields::ReadAt(
        json_fields::ItemPlace("date_categories"_L1, index), [&] {
          FromJson(item, category);
          json_fields::Require(
              category.GetNumber() == place, "number"_L1,
              std::to_string(place) + ", its place in the list counted from 0");
        });
    categories.push_back(category);
  }
  return categories;
}

// Without a single category every entry belongs to the first one to come.
void RequireKnownCategories(const ProjectContent& content) {
  const auto last_category = static_cast<int>(
      std::max<std::size_t>(content.date_categories.size(), 1) - 1);
  for (std::size_t index = 0; index < content.date_entries.size(); ++index) {
    const int category = content.date_entries[index].GetCategory();
    json_fields::ReadAt(json_fields::ItemPlace("date_entries"_L1, index), [&] {
      json_fields::Require(
          category >= 0 && category <= last_category, "category"_L1,
          "a category of the file, 0 to " + std::to_string(last_category));
    });
  }
}

// A surplus one gets cut off at the end, wherever the category is missing.
void RequireNoSurplusShapes(const ProjectContent& content) {
  const std::size_t categories = content.date_categories.size();
  json_fields::ReadAt("shapes", [&] {
    json_fields::Require(
        content.shapes.CategoryConfigurations().size() <= categories,
        "categories"_L1,
        "a list of at most " + std::to_string(categories) +
            " items, one per category");
  });
}

template <typename Value>
void ReadSection(const QJsonObject& project, QLatin1StringView key,
                 Value& value) {
  json_fields::ReadAt(QString(key).toStdString(), [&] {
    FromJson(json_fields::ReadObject(project, key), value);
  });
}

}  // namespace

std::expected<ProjectContent, std::string> ReadProject(
    const std::string& file_path, const FontConfig& default_font) {
  const auto file = ReadFile(file_path);
  if (!file) {
    return std::unexpected(file.error());
  }

  try {
    const QJsonObject project = ParseProject(*file);
    ProjectContent content;
    content.font = default_font;
    content.date_categories = ReadDateCategories(project);
    content.date_entries = ReadValues<DateEntry>(project, "date_entries"_L1);
    ReadSection(project, "locale"_L1, content.locale);
    ReadSection(project, "page_setup"_L1, content.page_setup);
    ReadSection(project, "font"_L1, content.font);
    ReadSection(project, "title"_L1, content.title);
    ReadSection(project, "shapes"_L1, content.shapes);
    ReadSection(project, "calendar"_L1, content.calendar);
    ReadSection(project, "png_export"_L1, content.png_export);
    RequireKnownCategories(content);
    RequireNoSurplusShapes(content);
    return content;
  } catch (const std::exception& read_error) {
    return std::unexpected("Loading the project file failed: " +
                           std::string(read_error.what()));
  }
}

std::optional<std::string> WriteProject(const std::string& file_path,
                                        const ProjectContent& content) {
  const QJsonObject project{
      {"format_version"_L1, kFormatVersion},
      {"locale"_L1, ToJson(content.locale)},
      {"date_categories"_L1, ToJson(content.date_categories)},
      {"date_entries"_L1, ToJson(content.date_entries)},
      {"page_setup"_L1, ToJson(content.page_setup)},
      {"font"_L1, ToJson(content.font)},
      {"title"_L1, ToJson(content.title)},
      {"shapes"_L1, ToJson(content.shapes)},
      {"calendar"_L1, ToJson(content.calendar)},
      {"png_export"_L1, ToJson(content.png_export)},
  };
  return ReplaceFile(file_path, QJsonDocument(project).toJson());
}

}  // namespace persistence
