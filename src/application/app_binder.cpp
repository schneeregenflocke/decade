#include "app_binder.hpp"

#include <QtCore/QObject>
#include <QtCore/QPoint>
#include <cstddef>
#include <glm/ext/vector_float2.hpp>
#include <optional>
#include <string>
#include <vector>

#include "../domain/calendar_config_store.hpp"
#include "../domain/date_category_store.hpp"
#include "../domain/date_entry_preview.hpp"
#include "../domain/date_entry_store.hpp"
#include "../domain/font_config_store.hpp"
#include "../domain/locale_config_store.hpp"
#include "../domain/page_setup_store.hpp"
#include "../domain/png_export_config_store.hpp"
#include "../domain/shape_configuration_store.hpp"
#include "../domain/state_topics.hpp"
#include "../domain/text_edit_buffer.hpp"
#include "../domain/title_config_store.hpp"
#include "../presentation/calendar_panel.hpp"
#include "../presentation/categories_panel.hpp"
#include "../presentation/csv_panel.hpp"
#include "../presentation/date_panel.hpp"
#include "../presentation/document_panel.hpp"
#include "../presentation/font_panel.hpp"
#include "../presentation/gl_canvas.hpp"
#include "../presentation/locale_panel.hpp"
#include "../presentation/main_window.hpp"
#include "../presentation/page_panel.hpp"
#include "../presentation/png_export_panel.hpp"
#include "../presentation/random_panel.hpp"
#include "../presentation/scene_tree_panel.hpp"
#include "../presentation/selection_panel.hpp"
#include "../presentation/shape_panel.hpp"
#include "../presentation/title_panel.hpp"
#include "calendar/calendar_page.hpp"
#include "calendar/date_entry_editor.hpp"
#include "calendar/interaction_controller.hpp"
#include "calendar/text_input_event.hpp"
#include "calendar/title_text_editor.hpp"
#include "csv_exchange.hpp"
#include "event_bus.hpp"
#include "interaction_topics.hpp"
#include "project_document.hpp"
#include "state_burst.hpp"

namespace app_binder {
namespace {

// Hangs a consumer method onto a producer's signal for the wiring's lifetime.
//
// Most consumers are no QObjects — the stores, the rendering adapter, the text
// editor — so the connection cannot carry the receiver as its context. It
// carries the scope object instead: Qt releases every connection when that
// dies, and the receiver has to outlive it, which the composition root's member
// order settles. Signal and slot keep their own parameter types, so a topic
// publishing `const T&` also reaches a slot taking `T`.
template <typename Sender, typename SentValue, typename Receiver,
          typename ReceivedValue>
void Connect(QObject& scope, Sender& sender, void (Sender::*signal)(SentValue),
             Receiver& receiver, void (Receiver::*slot)(ReceivedValue)) {
  QObject::connect(&sender, signal, &scope, [&receiver, slot](SentValue value) {
    (receiver.*slot)(value);
  });
}

void BindDateEntries(QObject& scope, EventBus& bus,
                     const AppComponents& components) {
  // Panel -> store (user input)
  Connect(scope, components.data_table_panel,
          &DateTablePanel::DateEntriesEdited, components.date_entry_store,
          &DateEntryStore::ReceiveDateEntries);

  // Topic -> consumers. The store publishes itself.
  Connect(scope, bus.date_entries, &domain::DateEntriesTopic::Published,
          components.data_table_panel, &DateTablePanel::ReceiveDateEntries);
  Connect(scope, bus.date_entries, &domain::DateEntriesTopic::Published,
          components.calendar_page, &CalendarPage::ReceiveDateEntries);
}

void BindDateCategories(QObject& scope, EventBus& bus,
                        const AppComponents& components) {
  Connect(scope, components.date_categories_table_panel,
          &DateCategoriesTablePanel::DateCategoriesEdited,
          components.date_categories_store,
          &DateCategoryStore::ReceiveDateCategories);

  Connect(scope, bus.date_categories, &domain::DateCategoriesTopic::Published,
          components.date_categories_table_panel,
          &DateCategoriesTablePanel::ReceiveDateCategories);
  Connect(scope, bus.date_categories, &domain::DateCategoriesTopic::Published,
          components.data_table_panel, &DateTablePanel::ReceiveDateCategories);
  Connect(scope, bus.date_categories, &domain::DateCategoriesTopic::Published,
          components.calendar_page, &CalendarPage::ReceiveDateCategories);
  Connect(scope, bus.date_categories, &domain::DateCategoriesTopic::Published,
          components.shape_setup_panel,
          &ShapeSetupPanel::ReceiveDateCategories);
}

void BindPageSetup(QObject& scope, EventBus& bus,
                   const AppComponents& components) {
  Connect(scope, components.page_setup_panel, &PageSetupPanel::PageSetupEdited,
          components.page_setup_store, &PageSetupStore::ReceivePageSetup);

  Connect(scope, bus.page_setup, &domain::PageSetupTopic::Published,
          components.page_setup_panel, &PageSetupPanel::ReceivePageSetup);
  Connect(scope, bus.page_setup, &domain::PageSetupTopic::Published,
          components.calendar_page, &CalendarPage::ReceivePageSetup);
}

// The file path and the unsaved changes come from the document, not from a
// store. The displays are pure consumers.
void BindProjectState(QObject& scope, EventBus& bus,
                      const AppComponents& components) {
  Connect(scope, bus.project_file_path, &domain::FilePathTopic::Published,
          components.document_setup_panel,
          &DocumentSetupPanel::ReceiveProjectFilePath);
  Connect(scope, bus.project_file_path, &domain::FilePathTopic::Published,
          components.main_window, &MainWindow::ReceiveProjectFilePath);
  Connect(scope, bus.unsaved_changes, &domain::UnsavedChangesTopic::Published,
          components.main_window, &MainWindow::ReceiveUnsavedChanges);
}

void BindFont(QObject& scope, EventBus& bus, const AppComponents& components) {
  Connect(scope, components.font_panel, &FontPanel::FontConfigEdited,
          components.font_config_store, &FontConfigStore::ReceiveFontConfig);

  Connect(scope, bus.font_config, &domain::FontConfigTopic::Published,
          components.font_panel, &FontPanel::ReceiveFontConfig);
  Connect(scope, bus.font_config, &domain::FontConfigTopic::Published,
          components.calendar_page, &CalendarPage::ReceiveFont);
}

void BindTitleConfig(QObject& scope, EventBus& bus,
                     const AppComponents& components) {
  Connect(scope, components.title_setup_panel,
          &TitleSetupPanel::TitleConfigEdited, components.title_config_store,
          &TitleConfigStore::ReceiveTitleConfig);

  Connect(scope, bus.title_config, &domain::TitleConfigTopic::Published,
          components.title_setup_panel, &TitleSetupPanel::ReceiveTitleConfig);
  Connect(scope, bus.title_config, &domain::TitleConfigTopic::Published,
          components.calendar_page, &CalendarPage::ReceiveTitleConfig);
}

void BindLocaleConfig(QObject& scope, EventBus& bus,
                      const AppComponents& components) {
  Connect(scope, components.locale_setup_panel,
          &LocaleSetupPanel::LocaleConfigEdited, components.locale_config_store,
          &LocaleConfigStore::ReceiveLocaleConfig);

  Connect(scope, bus.locale_config, &domain::LocaleConfigTopic::Published,
          components.locale_setup_panel,
          &LocaleSetupPanel::ReceiveLocaleConfig);
  Connect(scope, bus.locale_config, &domain::LocaleConfigTopic::Published,
          components.main_window, &MainWindow::ReceiveLocaleConfig);
  Connect(scope, bus.locale_config, &domain::LocaleConfigTopic::Published,
          components.data_table_panel, &DateTablePanel::ReceiveLocaleConfig);
  Connect(scope, bus.locale_config, &domain::LocaleConfigTopic::Published,
          components.calendar_page, &CalendarPage::ReceiveLocaleConfig);
}

// The bracket around a burst of changes. The rendering adapter is its only
// consumer: it holds its rebuild while the bracket stands (#36).
void BindStateBurst(QObject& scope, EventBus& bus,
                    const AppComponents& components) {
  Connect(scope, bus.state_burst, &domain::StateBurstTopic::Published,
          components.calendar_page, &CalendarPage::ReceiveStateBurst);
}

void BindShapeConfiguration(QObject& scope, EventBus& bus,
                            const AppComponents& components) {
  Connect(scope, components.shape_setup_panel,
          &ShapeSetupPanel::ShapeConfigSetEdited,
          components.shape_configuration_store,
          &ShapeConfigurationStore::ReceiveShapeConfigSet);
  // A category's colour gets picked in the Categories table as well.
  Connect(scope, components.date_categories_table_panel,
          &DateCategoriesTablePanel::ShapeConfigSetEdited,
          components.shape_configuration_store,
          &ShapeConfigurationStore::ReceiveShapeConfigSet);

  Connect(scope, bus.shape_config_set, &domain::ShapeConfigSetTopic::Published,
          components.shape_setup_panel,
          &ShapeSetupPanel::ReceiveShapeConfigSet);
  Connect(scope, bus.shape_config_set, &domain::ShapeConfigSetTopic::Published,
          components.date_categories_table_panel,
          &DateCategoriesTablePanel::ReceiveShapeConfigSet);
  Connect(scope, bus.shape_config_set, &domain::ShapeConfigSetTopic::Published,
          components.calendar_page, &CalendarPage::ReceiveShapeConfigSet);
  Connect(scope, bus.shape_config_set, &domain::ShapeConfigSetTopic::Published,
          components.scene_tree_panel, &SceneTreePanel::ReceiveShapeConfigSet);
}

void BindCalendarConfig(QObject& scope, EventBus& bus,
                        const AppComponents& components) {
  Connect(scope, components.calendar_setup_panel,
          &CalendarSetupPanel::CalendarConfigEdited,
          components.calendar_configuration_store,
          &CalendarConfigStore::ReceiveCalendarConfig);

  Connect(scope, bus.calendar_config, &domain::CalendarConfigTopic::Published,
          components.calendar_setup_panel,
          &CalendarSetupPanel::ReceiveCalendarConfig);
  Connect(scope, bus.calendar_config, &domain::CalendarConfigTopic::Published,
          components.calendar_page, &CalendarPage::ReceiveCalendarConfig);
  Connect(scope, bus.calendar_metrics, &domain::CalendarMetricsTopic::Published,
          components.calendar_setup_panel,
          &CalendarSetupPanel::ReceiveCalendarMetrics);
}

// The options steer the next import alone, so they go straight to the document
// and nothing else observes them.
void BindCsv(QObject& scope, EventBus& bus, const AppComponents& components) {
  Connect(scope, components.csv_panel, &CsvPanel::CsvOptionsEdited,
          components.csv_exchange, &application::CsvExchange::ReceiveOptions);

  Connect(scope, bus.pending_csv_import,
          &domain::PendingCsvImportTopic::Published, components.csv_panel,
          &CsvPanel::ReceivePendingImport);
  Connect(scope, bus.locale_config, &domain::LocaleConfigTopic::Published,
          components.csv_panel, &CsvPanel::ReceiveLocaleConfig);
}

void BindRandomEntries(QObject& scope, const AppComponents& components) {
  Connect(scope, components.random_panel, &RandomPanel::RandomEntriesRequested,
          components.project_document,
          &application::ProjectDocument::CreateRandomEntries);
}

// The tab shows what the page comes out at, so it follows the page format and
// the project file beside its own settings. The menu names the resolution, and
// the canvas zooms as far as it shows detail.
void BindPngExport(QObject& scope, EventBus& bus,
                   const AppComponents& components) {
  Connect(scope, components.png_export_panel,
          &PngExportPanel::PngExportConfigEdited,
          components.png_export_config_store,
          &PngExportConfigStore::ReceivePngExportConfig);
  Connect(scope, bus.png_export_config,
          &domain::PngExportConfigTopic::Published, components.png_export_panel,
          &PngExportPanel::ReceivePngExportConfig);
  Connect(scope, bus.page_setup, &domain::PageSetupTopic::Published,
          components.png_export_panel, &PngExportPanel::ReceivePageSetup);
  Connect(scope, bus.project_file_path, &domain::FilePathTopic::Published,
          components.png_export_panel, &PngExportPanel::ReceiveProjectFilePath);
  Connect(scope, bus.png_export_config,
          &domain::PngExportConfigTopic::Published, components.main_window,
          &MainWindow::ReceivePngExportConfig);
  Connect(scope, bus.png_export_config,
          &domain::PngExportConfigTopic::Published, components.gl_canvas,
          &GLCanvas::ReceivePngExportConfig);
}

// The rendering adapter publishes the scene snapshots itself; the scene tree
// panel is the only consumer.
void BindSceneSnapshot(QObject& scope, EventBus& bus,
                       const AppComponents& components) {
  Connect(scope, bus.scene_snapshot, &domain::SceneSnapshotTopic::Published,
          components.scene_tree_panel, &SceneTreePanel::ReceiveSceneSnapshot);
}

// One selection of scene nodes: the tree and a click in the canvas set it, and
// the highlight, the tree and the controller follow it.
void BindSelection(QObject& scope, EventBus& bus,
                   const AppComponents& components) {
  Connect(scope, components.scene_tree_panel,
          &SceneTreePanel::SelectedNodesChanged, bus.selected_nodes,
          &domain::NodePathsTopic::Publish);

  Connect(scope, bus.selected_nodes, &domain::NodePathsTopic::Published,
          components.calendar_page, &CalendarPage::ReceiveSelectedNodes);
  Connect(scope, bus.selected_nodes, &domain::NodePathsTopic::Published,
          components.scene_tree_panel, &SceneTreePanel::ReceiveSelectedNodes);
  Connect(scope, bus.selected_nodes, &domain::NodePathsTopic::Published,
          components.interaction_controller,
          &InteractionController::ReceiveSelectedNodes);
}

// The entries table joins the selection in its own terms: its rows travel as
// date entries, and the rendering adapter translates them to the paths of
// their nodes and back.
void BindEntrySelection(const QObject& scope, EventBus& bus,
                        const AppComponents& components) {
  const auto* page = &components.calendar_page;
  auto* table = &components.data_table_panel;
  auto* selected_nodes = &bus.selected_nodes;

  QObject::connect(
      table, &DateTablePanel::SelectedEntriesChanged, &scope,
      [page, selected_nodes](const std::vector<std::size_t>& entries) {
        selected_nodes->Publish(page->EntryNodePaths(entries));
      });
  QObject::connect(selected_nodes, &domain::NodePathsTopic::Published, &scope,
                   [page, table](const std::vector<std::string>& paths) {
                     table->ReceiveSelectedEntries(page->EntriesAt(paths));
                   });
}

// Picking: the canvas reports pointer movements in page space, the controller
// tests them through the rendering adapter and publishes hover and selection
// itself. Press and double click go to the text editor first: while an edit is
// running it consumes them (set the cursor, select a word). A double click on a
// free day is the entry editor's; whatever is left reaches the controller.
//
// Whoever selects or drags a bar in the canvas works on its entry, so the
// window reveals the entry.
//
// These stay plain callbacks rather than signals: a pick source answers with a
// hit, and a Qt signal carries no return value.
void BindInteraction(QObject& scope, EventBus& bus,
                     const AppComponents& components) {
  const auto* page = &components.calendar_page;
  auto* controller = &components.interaction_controller;
  auto* editor = &components.title_text_editor;
  auto* entry_editor = &components.date_entry_editor;
  auto* selected_nodes = &bus.selected_nodes;
  auto* window = &components.main_window;

  const auto pick = [page](glm::vec2 point) { return page->Pick(point); };
  controller->SetPickSource(pick);
  controller->SetElementSource(
      [page](glm::vec2 point) { return page->ElementsAt(point); });
  editor->SetPickSource(pick);
  editor->SetCaretIndexSource(
      [page](glm::vec2 point) { return page->TitleCaretIndexAt(point); });

  entry_editor->SetCalendar(DateEntryEditor::CalendarAccess{
      .pick = pick,
      .day_at = [page](glm::vec2 point) { return page->DayAt(point); },
      .nearest_day =
          [page](glm::vec2 point) { return page->NearestDay(point); },
      .grip_at =
          [page](std::size_t entry, glm::vec2 point, float edge_reach) {
            return page->GripAt(entry, point, edge_reach);
          },
      .is_selected =
          [page, controller](std::size_t entry) {
            return controller->IsSelected(
                page->EntryNodePaths({entry}).front());
          },
      .select_entry =
          [page, selected_nodes, window](std::size_t entry) {
            selected_nodes->Publish(page->EntryNodePaths({entry}));
            window->RevealEntry(entry);
          },
  });

  components.gl_canvas.SetPointerMoveCallback(
      [controller](glm::vec2 point) { controller->OnPointerMove(point); });
  components.gl_canvas.SetPointerLeaveCallback(
      [controller] { controller->OnPointerLeave(); });

  components.gl_canvas.SetPrimaryDownCallback(
      [editor](glm::vec2 point, bool extend) {
        return editor->OnPrimaryDown(
            point, extend ? TextEditBuffer::Selection::kExtend
                          : TextEditBuffer::Selection::kReplace);
      });
  components.gl_canvas.SetClickCallback(
      [controller, page, window](glm::vec2 point, bool extend) {
        const auto selected = controller->OnClick(
            point, extend ? InteractionController::Gesture::kExtend
                          : InteractionController::Gesture::kReplace);
        if (!selected) {
          return;
        }
        for (const std::size_t entry : page->EntriesAt({*selected})) {
          window->RevealEntry(entry);
        }
      });

  components.gl_canvas.SetContextMenuCallback(
      [page, window](glm::vec2 point, QPoint position) {
        window->OpenElementMenu(page->ElementsAt(point), position);
      });
  QObject::connect(window, &MainWindow::ElementChosen, &scope,
                   [selected_nodes](const std::string& path) {
                     selected_nodes->Publish({path});
                   });

  components.gl_canvas.SetDoubleClickCallback([controller, editor,
                                               entry_editor](glm::vec2 point) {
    return editor->OnDoubleClick(point) || entry_editor->OnDoubleClick(point) ||
           controller->OnDoubleClick(point);
  });

  components.gl_canvas.SetDragCallbacks(GLCanvas::DragCallbacks{
      .begin =
          [entry_editor](glm::vec2 point, float edge_reach) {
            return entry_editor->BeginDrag(point, edge_reach);
          },
      .move = [entry_editor](glm::vec2 point) { entry_editor->DragTo(point); },
      .finish = [entry_editor] { entry_editor->FinishDrag(); },
      .cancel = [entry_editor] { entry_editor->CancelDrag(); },
      .is_on_edge =
          [entry_editor](glm::vec2 point, float edge_reach) {
            return entry_editor->IsOnEdge(point, edge_reach);
          },
  });

  components.gl_canvas.SetTextInputCallback(
      [editor](const TextInputEvent& event) { editor->Handle(event); });
  components.gl_canvas.SetEditingQuery(
      [editor] { return editor->IsEditing(); });
  components.gl_canvas.SetSelectedTextSource(
      [editor] { return editor->SelectedText(); });

  Connect(scope, bus.date_entries, &domain::DateEntriesTopic::Published,
          components.date_entry_editor, &DateEntryEditor::ReceiveDateEntries);
  Connect(scope, bus.date_entry_preview,
          &domain::DateEntryPreviewTopic::Published, components.calendar_page,
          &CalendarPage::ReceiveDateEntryPreview);
  Connect(
      scope, bus.date_entry_preview, &domain::DateEntryPreviewTopic::Published,
      components.data_table_panel, &DateTablePanel::ReceiveDateEntryPreview);
  QObject::connect(&bus.date_entry_preview,
                   &domain::DateEntryPreviewTopic::Published, &scope,
                   [window](const DateEntryPreview& preview) {
                     window->RevealEntry(preview.entry);
                   });
  Connect(scope, bus.hovered, &domain::HoveredElementTopic::Published,
          components.calendar_page, &CalendarPage::ReceiveHovered);
  Connect(scope, bus.elements_at_pointer,
          &domain::ElementsAtPointerTopic::Published,
          components.selection_panel,
          &SelectionPanel::ReceiveElementsAtPointer);
  Connect(scope, bus.edit_requested, &application::EditRequestTopic::Published,
          components.title_text_editor, &TitleTextEditor::Begin);
  Connect(scope, bus.text_edit, &domain::TextEditTopic::Published,
          components.calendar_page, &CalendarPage::ReceiveTextEdit);
}

}  // namespace

void Bind(QObject& scope, EventBus& bus, const AppComponents& components) {
  BindDateEntries(scope, bus, components);
  BindDateCategories(scope, bus, components);
  BindPageSetup(scope, bus, components);
  BindProjectState(scope, bus, components);
  BindFont(scope, bus, components);
  BindTitleConfig(scope, bus, components);
  BindLocaleConfig(scope, bus, components);
  BindStateBurst(scope, bus, components);
  BindShapeConfiguration(scope, bus, components);
  BindCalendarConfig(scope, bus, components);
  BindCsv(scope, bus, components);
  BindRandomEntries(scope, components);
  BindPngExport(scope, bus, components);
  BindSceneSnapshot(scope, bus, components);
  BindSelection(scope, bus, components);
  BindEntrySelection(scope, bus, components);
  BindInteraction(scope, bus, components);
}

void ReleaseCallbacks(const CallbackTargets& targets) {
  targets.gl_canvas.SetPointerMoveCallback(nullptr);
  targets.gl_canvas.SetPointerLeaveCallback(nullptr);
  targets.gl_canvas.SetPrimaryDownCallback(nullptr);
  targets.gl_canvas.SetClickCallback(nullptr);
  targets.gl_canvas.SetContextMenuCallback(nullptr);
  targets.gl_canvas.SetDoubleClickCallback(nullptr);
  targets.gl_canvas.SetDragCallbacks(std::nullopt);
  targets.gl_canvas.SetTextInputCallback(nullptr);
  targets.gl_canvas.SetEditingQuery(nullptr);
  targets.gl_canvas.SetSelectedTextSource(nullptr);
  targets.interaction_controller.SetPickSource(nullptr);
  targets.interaction_controller.SetElementSource(nullptr);
  targets.title_text_editor.SetPickSource(nullptr);
  targets.title_text_editor.SetCaretIndexSource(nullptr);
  targets.date_entry_editor.SetCalendar(std::nullopt);
}

void SendInitialValues(EventBus& bus, const AppComponents& components) {
  // One rebuild at the end, not one per producer (#36).
  const application::StateBurst burst(bus.state_burst);
  components.shape_configuration_store.SendShapeConfigSet();
  components.date_categories_store.SendDefaultValues();
  components.page_setup_panel.SendDefaultValues();
  components.font_config_store.SendFontConfig();
  components.title_setup_panel.SendDefaultValues();
  components.locale_config_store.SendLocaleConfig();
  components.calendar_configuration_store.SendCalendarConfig();
  components.png_export_config_store.SendPngExportConfig();
  components.project_document.MarkAsSaved();
}

}  // namespace app_binder

AppWiring::AppWiring(EventBus& bus, const AppComponents& components)
    : callback_targets_{
          .gl_canvas = components.gl_canvas,
          .interaction_controller = components.interaction_controller,
          .title_text_editor = components.title_text_editor,
          .date_entry_editor = components.date_entry_editor,
      } {
  app_binder::Bind(connection_scope_, bus, components);
  app_binder::SendInitialValues(bus, components);
}

AppWiring::~AppWiring() { app_binder::ReleaseCallbacks(callback_targets_); }
