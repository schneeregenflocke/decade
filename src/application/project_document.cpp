#include "project_document.hpp"

#include <QtCore/QObject>
#include <algorithm>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "../domain/calendar_config.hpp"
#include "../domain/calendar_config_store.hpp"
#include "../domain/csv_import_options.hpp"
#include "../domain/date_category.hpp"
#include "../domain/date_category_store.hpp"
#include "../domain/date_entry.hpp"
#include "../domain/date_entry_store.hpp"
#include "../domain/font_config.hpp"
#include "../domain/font_config_store.hpp"
#include "../domain/locale_config_store.hpp"
#include "../domain/locale_format.hpp"
#include "../domain/page_setup_store.hpp"
#include "../domain/png_export_config_store.hpp"
#include "../domain/project_content.hpp"
#include "../domain/random_date_entries.hpp"
#include "../domain/shape_configuration_store.hpp"
#include "../domain/state_topics.hpp"
#include "../domain/title_config.hpp"
#include "../domain/title_config_store.hpp"
#include "../infrastructure/persistence/csv_io.hpp"
#include "../infrastructure/persistence/project_io.hpp"
#include "event_bus.hpp"
#include "state_burst.hpp"

namespace application {

namespace {

std::string RejectedRowsNotice(const std::vector<int>& rows) {
  constexpr std::size_t kListedRows = 10;
  std::string notice = "Rows without a valid period were left out: ";
  for (std::size_t index = 0; index < std::min(rows.size(), kListedRows);
       ++index) {
    notice += (index == 0 ? "" : ", ") + std::to_string(rows[index]);
  }
  if (rows.size() > kListedRows) {
    notice += " and " + std::to_string(rows.size() - kListedRows) + " more";
  }
  return notice;
}

}  // namespace

ProjectDocument::ProjectDocument(EventBus& bus,
                                 LocaleFormatter& locale_formatter,
                                 FontConfig default_font,
                                 const CalendarConfig& new_calendar)
    : locale_formatter_(locale_formatter),
      file_path_topic_(bus.project_file_path),
      state_burst_topic_(bus.state_burst),
      unsaved_changes_topic_(bus.unsaved_changes),
      default_font_(std::move(default_font)),
      locale_config_store_(bus.locale_config, locale_formatter),
      date_categories_store_(bus.date_categories),
      date_entry_store_(bus.date_entries),
      page_setup_store_(bus.page_setup),
      font_config_store_(bus.font_config, default_font_),
      title_config_store_(bus.title_config),
      shape_configuration_store_(bus.shape_config_set),
      calendar_configuration_store_(bus.calendar_config, new_calendar),
      png_export_config_store_(bus.png_export_config) {
  ConnectStores(bus);
  FollowChanges(bus);
  MarkAsSaved();
}

std::optional<std::string> ProjectDocument::LoadProject(std::string file_path) {
  // The stores get filled one after another and every one of them publishes.
  // The bracket makes that one change for whoever rebuilds on it (#36).
  const StateBurst burst(state_burst_topic_);
  const auto content = persistence::ReadProject(file_path, default_font_);
  if (!content) {
    return content.error();
  }
  Adopt(*content);
  // From the stores rather than from the file: an older file lacks fields, and
  // the years follow the entries.
  MarkAsSaved();
  SetFilePath(std::move(file_path));
  return std::nullopt;
}

std::optional<std::string> ProjectDocument::SaveProject(std::string file_path) {
  if (auto error = persistence::WriteProject(file_path, Content())) {
    return error;
  }
  MarkAsSaved();
  SetFilePath(std::move(file_path));
  return std::nullopt;
}

std::expected<std::optional<std::string>, std::string>
ProjectDocument::ImportCsv(const std::string& file_path) {
  const auto read =
      persistence::ReadDateEntriesFromCsv(file_path, locale_formatter_);
  if (!read) {
    return std::unexpected(read.error());
  }
  if (read->entries.empty()) {
    return std::unexpected("No row holds a valid period: " + file_path);
  }

  const StateBurst burst(state_burst_topic_);
  date_entry_store_.ReceiveDateEntries(read->entries);

  if (csv_import_options_.TitleFromFileName()) {
    TitleConfig title_config = title_config_store_.Get();
    title_config.SetTitleText(std::filesystem::path(file_path).stem().string());
    title_config_store_.ReceiveTitleConfig(title_config);
  }
  if (read->rejected_rows.empty()) {
    return std::nullopt;
  }
  return RejectedRowsNotice(read->rejected_rows);
}

void ProjectDocument::CreateRandomEntries(const RandomEntriesRequest& request) {
  std::random_device seed;
  std::mt19937 engine(seed());
  std::vector<DateEntry> entries;
  if (!request.replaces_entries) {
    entries = date_entry_store_.Get().Items();
  }
  // Behind the present ones, so those keep their order among equal dates.
  entries.append_range(DrawDateEntries(request, engine));
  date_entry_store_.ReceiveDateEntries(entries);
}

void ProjectDocument::ReceiveCsvImportOptions(const CsvImportOptions& options) {
  csv_import_options_ = options;
}

std::optional<std::string> ProjectDocument::ExportCsv(
    const std::string& file_path) const {
  return persistence::WriteDateEntriesToCsv(
      file_path, date_entry_store_.Get().Items(), locale_formatter_);
}

bool ProjectDocument::HasUnsavedChanges() const {
  return Content() != saved_content_;
}

void ProjectDocument::MarkAsSaved() {
  saved_content_ = Content();
  PublishUnsavedChanges();
}

bool ProjectDocument::HasFilePath() const { return !file_path_.empty(); }

const std::string& ProjectDocument::FilePath() const { return file_path_; }

LocaleConfigStore& ProjectDocument::LocaleConfiguration() {
  return locale_config_store_;
}

DateCategoryStore& ProjectDocument::DateCategories() {
  return date_categories_store_;
}

DateEntryStore& ProjectDocument::DateEntries() { return date_entry_store_; }

PageSetupStore& ProjectDocument::PageSetup() { return page_setup_store_; }

FontConfigStore& ProjectDocument::FontConfiguration() {
  return font_config_store_;
}

TitleConfigStore& ProjectDocument::TitleConfiguration() {
  return title_config_store_;
}

ShapeConfigurationStore& ProjectDocument::ShapeConfiguration() {
  return shape_configuration_store_;
}

CalendarConfigStore& ProjectDocument::CalendarConfiguration() {
  return calendar_configuration_store_;
}

PngExportConfigStore& ProjectDocument::PngExportConfiguration() {
  return png_export_config_store_;
}

ProjectContent ProjectDocument::Content() const {
  return {
      .locale = locale_config_store_.Get(),
      .date_categories = date_categories_store_.Get().Items(),
      .date_entries = date_entry_store_.Get().Items(),
      .page_setup = page_setup_store_.Get(),
      .font = font_config_store_.Get(),
      .title = title_config_store_.Get(),
      .shapes = shape_configuration_store_.Get(),
      .calendar = calendar_configuration_store_.Get(),
      .png_export = png_export_config_store_.Get(),
  };
}

void ProjectDocument::Adopt(const ProjectContent& content) {
  locale_config_store_.ReceiveLocaleConfig(content.locale);
  // The order counts: categories before entries, because the entry store
  // derives category-dependent state on receipt.
  date_categories_store_.ReceiveDateCategories(content.date_categories);
  date_entry_store_.ReceiveDateEntries(content.date_entries);
  page_setup_store_.ReceivePageSetup(content.page_setup);
  font_config_store_.ReceiveFontConfig(content.font);
  title_config_store_.ReceiveTitleConfig(content.title);
  shape_configuration_store_.ReceiveShapeConfigSet(content.shapes);
  calendar_configuration_store_.ReceiveCalendarConfig(content.calendar);
  png_export_config_store_.ReceivePngExportConfig(content.png_export);
}

void ProjectDocument::ConnectStores(EventBus& bus) {
  QObject::connect(
      &bus.date_categories, &domain::DateCategoriesTopic::Published,
      &connection_scope_,
      [this](const std::vector<DateCategory>& date_categories) {
        date_entry_store_.ReceiveDateCategories(date_categories);
        shape_configuration_store_.ReceiveDateCategories(date_categories);
      });
  QObject::connect(
      &bus.date_entries, &domain::DateEntriesTopic::Published,
      &connection_scope_, [this](const std::vector<DateEntry>& date_entries) {
        calendar_configuration_store_.ReceiveDateEntries(date_entries);
      });
}

void ProjectDocument::FollowChanges(EventBus& bus) {
  const auto follow = [this] {
    if (!in_burst_) {
      PublishUnsavedChanges();
    }
  };
  QObject::connect(&bus.date_categories,
                   &domain::DateCategoriesTopic::Published, &connection_scope_,
                   follow);
  QObject::connect(&bus.date_entries, &domain::DateEntriesTopic::Published,
                   &connection_scope_, follow);
  QObject::connect(&bus.page_setup, &domain::PageSetupTopic::Published,
                   &connection_scope_, follow);
  QObject::connect(&bus.font_config, &domain::FontConfigTopic::Published,
                   &connection_scope_, follow);
  QObject::connect(&bus.title_config, &domain::TitleConfigTopic::Published,
                   &connection_scope_, follow);
  QObject::connect(&bus.locale_config, &domain::LocaleConfigTopic::Published,
                   &connection_scope_, follow);
  QObject::connect(&bus.shape_config_set,
                   &domain::ShapeConfigSetTopic::Published, &connection_scope_,
                   follow);
  QObject::connect(&bus.calendar_config,
                   &domain::CalendarConfigTopic::Published, &connection_scope_,
                   follow);
  QObject::connect(&bus.png_export_config,
                   &domain::PngExportConfigTopic::Published, &connection_scope_,
                   follow);
  // The states within a burst are halfway ones.
  QObject::connect(&bus.state_burst, &domain::StateBurstTopic::Published,
                   &connection_scope_, [this](bool open) {
                     in_burst_ = open;
                     if (!open) {
                       PublishUnsavedChanges();
                     }
                   });
}

void ProjectDocument::PublishUnsavedChanges() {
  const bool unsaved_changes = HasUnsavedChanges();
  if (unsaved_changes != published_unsaved_changes_) {
    published_unsaved_changes_ = unsaved_changes;
    unsaved_changes_topic_.Publish(unsaved_changes);
  }
}

void ProjectDocument::SetFilePath(std::string file_path) {
  file_path_ = std::move(file_path);
  file_path_topic_.Publish(file_path_);
}

}  // namespace application
