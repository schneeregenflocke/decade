#ifndef PROJECT_DOCUMENT_HPP
#define PROJECT_DOCUMENT_HPP

#include <QtCore/QObject>
#include <expected>
#include <optional>
#include <string>

#include "../domain/calendar_config.hpp"
#include "../domain/calendar_config_store.hpp"
#include "../domain/csv_import_options.hpp"
#include "../domain/date_category_store.hpp"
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
#include "../domain/title_config_store.hpp"
#include "event_bus.hpp"

namespace application {

// The open project — every store plus the file path in one object (AGENTS.md,
// "Layers"). The stores get their bus topic injected on construction and
// publish themselves. What one store derives from another gets wired here,
// because it holds for a project without a window too.
class ProjectDocument {
 public:
  // `default_font` is the font of a new project, and of a file that names none.
  // `new_calendar` is the calendar of a new project alone.
  ProjectDocument(EventBus& bus, LocaleFormatter& locale_formatter,
                  FontConfig default_font = {},
                  const CalendarConfig& new_calendar = {});

  ~ProjectDocument() = default;
  ProjectDocument(const ProjectDocument&) = delete;
  ProjectDocument& operator=(const ProjectDocument&) = delete;
  ProjectDocument(ProjectDocument&&) = delete;
  ProjectDocument& operator=(ProjectDocument&&) = delete;

  // The path gets taken over on success alone, so a failed load does not
  // misplace the target of the next save.
  [[nodiscard]] std::optional<std::string> LoadProject(std::string file_path);

  [[nodiscard]] std::optional<std::string> SaveProject(std::string file_path);

  // Replaces the entries. The error: why the file was not imported, and the
  // document stays as it was — also for a file without a single entry, because
  // clearing the calendar is nothing an import gets asked for. The value: a
  // notice about rows that were left out, if there were any. Both are
  // display-ready.
  [[nodiscard]] std::expected<std::optional<std::string>, std::string>
  ImportCsv(const std::string& file_path);

  // Draws entries at random and puts them beside the present ones or in their
  // place.
  void CreateRandomEntries(const RandomEntriesRequest& request);

  void ReceiveCsvImportOptions(const CsvImportOptions& options);

  [[nodiscard]] std::optional<std::string> ExportCsv(
      const std::string& file_path) const;

  // Whether anything would get lost with the document: it compares with the
  // state of the last load or save, so a value typed back is no change. An
  // imported CSV file counts as one, because no project file holds it yet.
  [[nodiscard]] bool HasUnsavedChanges() const;

  // Takes the document as it stands for the state to compare with. Loading and
  // saving do so by themselves; a new project calls it once it holds its
  // initial values.
  void MarkAsSaved();

  [[nodiscard]] bool HasFilePath() const;
  [[nodiscard]] const std::string& FilePath() const;

  // Access for the composition root, which builds the wiring out of it.
  [[nodiscard]] LocaleConfigStore& LocaleConfiguration();
  [[nodiscard]] DateCategoryStore& DateCategories();
  [[nodiscard]] DateEntryStore& DateEntries();
  [[nodiscard]] PageSetupStore& PageSetup();
  [[nodiscard]] FontConfigStore& FontConfiguration();
  [[nodiscard]] TitleConfigStore& TitleConfiguration();
  [[nodiscard]] ShapeConfigurationStore& ShapeConfiguration();
  [[nodiscard]] CalendarConfigStore& CalendarConfiguration();
  [[nodiscard]] PngExportConfigStore& PngExportConfiguration();

 private:
  [[nodiscard]] ProjectContent Content() const;

  // Fills the stores through their Receive inputs, so every change gets
  // published exactly as on user input.
  void Adopt(const ProjectContent& content);

  void ConnectStores(EventBus& bus);

  void FollowChanges(EventBus& bus);

  void PublishUnsavedChanges();

  // The path changes with loading and saving alone; the display learns it over
  // the bus like any other state.
  void SetFilePath(std::string file_path);

  LocaleFormatter& locale_formatter_;
  domain::FilePathTopic& file_path_topic_;
  domain::StateBurstTopic& state_burst_topic_;
  domain::UnsavedChangesTopic& unsaved_changes_topic_;
  std::string file_path_;
  ProjectContent saved_content_;
  bool published_unsaved_changes_{false};
  bool in_burst_{false};
  CsvImportOptions csv_import_options_;
  FontConfig default_font_;

  LocaleConfigStore locale_config_store_;
  DateCategoryStore date_categories_store_;
  DateEntryStore date_entry_store_;
  PageSetupStore page_setup_store_;
  FontConfigStore font_config_store_;
  TitleConfigStore title_config_store_;
  ShapeConfigurationStore shape_configuration_store_;
  CalendarConfigStore calendar_configuration_store_;
  PngExportConfigStore png_export_config_store_;

  // Declared last, so the connections go before the stores they reach.
  QObject connection_scope_;
};

}  // namespace application

#endif  // PROJECT_DOCUMENT_HPP
