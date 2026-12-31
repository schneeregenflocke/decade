#ifndef EVENT_BUS_HPP
#define EVENT_BUS_HPP

#include "../domain/state_topics.hpp"
#include "interaction_topics.hpp"

// The central typed event bus, one topic per domain event. Producers publish
// with `bus.<topic>.Publish(value)`, consumers attach with
// `QObject::connect(&bus.<topic>, &Topic::Published, …)` — collected in
// `app_binder`, so neither side needs to know the other. What travels which
// way: AGENTS.md, "Event flow".
//
// An aggregate rather than a class with accessors: those handed out non-const
// references and thereby guarded nothing. No member function may come back
// either — `misc-non-private-member-variables-in-classes` fires the moment one
// record carries data and user-declared functions at once. Nothing is lost by
// it: QObject members are not copyable, so neither is the bus.
struct EventBus {
  domain::DateEntriesTopic date_entries;
  domain::DateCategoriesTopic date_categories;
  domain::PageSetupTopic page_setup;
  domain::PngExportConfigTopic png_export_config;
  domain::FilePathTopic project_file_path;
  domain::UnsavedChangesTopic unsaved_changes;
  domain::FontConfigTopic font_config;
  domain::TitleConfigTopic title_config;
  domain::LocaleConfigTopic locale_config;
  domain::ShapeConfigSetTopic shape_config_set;
  domain::CalendarConfigTopic calendar_config;
  // The CSV file that got read and is not in the project yet.
  domain::PendingCsvImportTopic pending_csv_import;
  // The sizes the last layout came out at, for the form to show.
  domain::CalendarMetricsTopic calendar_metrics;
  domain::SceneSnapshotTopic scene_snapshot;
  domain::HoveredElementTopic hovered;
  domain::ElementsAtPointerTopic elements_at_pointer;
  domain::NodePathsTopic selected_nodes;
  // A double click on an element: please edit this one.
  application::EditRequestTopic edit_requested;
  // What is to be seen of a running edit; empty means none.
  domain::TextEditTopic text_edit;
  domain::DateEntryPreviewTopic date_entry_preview;
  domain::StateBurstTopic state_burst;
};

#endif  // EVENT_BUS_HPP
