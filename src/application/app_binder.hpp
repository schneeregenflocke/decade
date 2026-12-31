#ifndef APP_BINDER_HPP
#define APP_BINDER_HPP

#include <QtCore/QObject>

#include "../domain/calendar_config_store.hpp"
#include "../domain/date_category_store.hpp"
#include "../domain/date_entry_store.hpp"
#include "../domain/locale_config_store.hpp"
#include "../domain/page_setup_store.hpp"
#include "../domain/png_export_config_store.hpp"
#include "../domain/shape_configuration_store.hpp"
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
#include "calendar/title_text_editor.hpp"
#include "csv_exchange.hpp"
#include "event_bus.hpp"
#include "project_document.hpp"

// Everything the wiring reaches: stores, panels, rendering adapter and GL
// canvas. Which of them may send what to whom — a panel edit is a command to
// its store, the new state a fact on the bus — stands in AGENTS.md, "Event
// flow".
struct AppComponents {
  DateCategoryStore& date_categories_store;
  DateEntryStore& date_entry_store;
  PageSetupStore& page_setup_store;
  FontConfigStore& font_config_store;
  TitleConfigStore& title_config_store;
  LocaleConfigStore& locale_config_store;
  ShapeConfigurationStore& shape_configuration_store;
  CalendarConfigStore& calendar_configuration_store;
  PngExportConfigStore& png_export_config_store;
  application::ProjectDocument& project_document;
  application::CsvExchange& csv_exchange;

  DateTablePanel& data_table_panel;
  DateCategoriesTablePanel& date_categories_table_panel;
  DocumentSetupPanel& document_setup_panel;
  PageSetupPanel& page_setup_panel;
  TitleSetupPanel& title_setup_panel;
  LocaleSetupPanel& locale_setup_panel;
  CalendarSetupPanel& calendar_setup_panel;
  CsvPanel& csv_panel;
  RandomPanel& random_panel;
  PngExportPanel& png_export_panel;
  FontPanel& font_panel;
  SceneTreePanel& scene_tree_panel;
  SelectionPanel& selection_panel;
  ShapeSetupPanel& shape_setup_panel;

  MainWindow& main_window;
  CalendarPage& calendar_page;
  GLCanvas& gl_canvas;
  InteractionController& interaction_controller;
  TitleTextEditor& title_text_editor;
  DateEntryEditor& date_entry_editor;
};

// The four that carry plain `std::function` callbacks instead of Qt
// connections: they are queries as much as notifications (a pick returns a
// hit), so no signal and no context object reaches them, and the wiring has to
// release them by hand.
struct CallbackTargets {
  GLCanvas& gl_canvas;
  InteractionController& interaction_controller;
  TitleTextEditor& title_text_editor;
  DateEntryEditor& date_entry_editor;
};

namespace app_binder {

// Connects every producer to its consumer: panel edits go to the owning store,
// the stores' facts go over the bus. Every connection carries `scope` as its
// context object and thereby lives exactly as long as that object — nothing
// here has to be disconnected by hand.
void Bind(QObject& scope, EventBus& bus, const AppComponents& components);

// Drops the callbacks before the rendering adapter they capture gets dissolved.
void ReleaseCallbacks(const CallbackTargets& targets);

void SendInitialValues(EventBus& bus, const AppComponents& components);

}  // namespace app_binder

// The wiring as a lifetime instead of two calls paired by hand: it connects on
// construction and releases on destruction. Declared as the last member of the
// composition root it dies before stores and bus — exactly the order the
// release needs.
class AppWiring {
 public:
  AppWiring(EventBus& bus, const AppComponents& components);
  ~AppWiring();
  AppWiring(const AppWiring&) = delete;
  AppWiring& operator=(const AppWiring&) = delete;
  AppWiring(AppWiring&&) = delete;
  AppWiring& operator=(AppWiring&&) = delete;

 private:
  // Of the components the binder reaches, these four outlive the call:
  // their callbacks want dropping again.
  CallbackTargets callback_targets_;
  // The context object of every connection Bind makes. Qt releases them all
  // when it dies, so no counterpart to Bind has to list them.
  QObject connection_scope_;
};

#endif  // APP_BINDER_HPP
