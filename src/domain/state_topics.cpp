#include "state_topics.hpp"

#include <QtCore/qtmetamacros.h>

#include <optional>
#include <string>
#include <vector>

#include "calendar_config.hpp"
#include "calendar_metrics.hpp"
#include "csv_import.hpp"
#include "date_category.hpp"
#include "date_entry.hpp"
#include "date_entry_preview.hpp"
#include "font_config.hpp"
#include "hovered_element.hpp"
#include "locale_config.hpp"
#include "page_setup_config.hpp"
#include "png_export_config.hpp"
#include "scene_snapshot.hpp"
#include "shape_configuration.hpp"
#include "text_edit_view.hpp"
#include "title_config.hpp"

namespace domain {

void DateEntriesTopic::Publish(const std::vector<DateEntry>& date_entries) {
  emit Published(date_entries);
}

void DateCategoriesTopic::Publish(
    const std::vector<DateCategory>& date_categories) {
  emit Published(date_categories);
}

void PageSetupTopic::Publish(const PageSetupConfig& page_setup) {
  emit Published(page_setup);
}

void PngExportConfigTopic::Publish(const PngExportConfig& png_export_config) {
  emit Published(png_export_config);
}

void FontConfigTopic::Publish(const FontConfig& font_config) {
  emit Published(font_config);
}

void LocaleConfigTopic::Publish(const LocaleConfig& locale_config) {
  emit Published(locale_config);
}

void PendingCsvImportTopic::Publish(
    const std::optional<PendingCsvImport>& pending) {
  emit Published(pending);
}

void TitleConfigTopic::Publish(const TitleConfig& title_config) {
  emit Published(title_config);
}

void ShapeConfigSetTopic::Publish(const ShapeConfigSet& shape_config_set) {
  emit Published(shape_config_set);
}

void CalendarConfigTopic::Publish(const CalendarConfig& calendar_config) {
  emit Published(calendar_config);
}

void CalendarMetricsTopic::Publish(const CalendarMetrics& calendar_metrics) {
  emit Published(calendar_metrics);
}

void SceneSnapshotTopic::Publish(const SceneNodeSnapshot& scene_snapshot) {
  emit Published(scene_snapshot);
}

void FilePathTopic::Publish(const std::string& file_path) {
  emit Published(file_path);
}

void UnsavedChangesTopic::Publish(bool unsaved_changes) {
  emit Published(unsaved_changes);
}

void HoveredElementTopic::Publish(
    const std::optional<HoveredElement>& hovered) {
  emit Published(hovered);
}

void ElementsAtPointerTopic::Publish(
    const std::vector<HoveredElement>& elements) {
  emit Published(elements);
}

void NodePathsTopic::Publish(const std::vector<std::string>& node_paths) {
  emit Published(node_paths);
}

void DateEntryPreviewTopic::Publish(const DateEntryPreview& preview) {
  emit Published(preview);
}

void TextEditTopic::Publish(const std::optional<TextEditView>& text_edit) {
  emit Published(text_edit);
}

void StateBurstTopic::Publish(bool open) { emit Published(open); }

}  // namespace domain
