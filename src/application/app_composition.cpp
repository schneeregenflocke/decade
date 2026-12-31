#include "app_composition.hpp"

#include <QtCore/QCoreApplication>
#include <QtCore/QDate>
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QTimer>
#include <QtGui/QGuiApplication>
#include <QtWidgets/QMessageBox>
#include <cstdlib>
#include <exception>
#include <expected>
#include <iostream>
#include <memory>
#include <string>
#include <utility>

#include "../domain/calendar_config.hpp"
#include "../domain/font_config.hpp"
#include "../domain/locale_format.hpp"
#include "../domain/png_export_config.hpp"
#include "../infrastructure/font_lookup.hpp"
#include "../presentation/file_commands.hpp"
#include "../presentation/font_panel.hpp"
#include "../presentation/gl_canvas.hpp"
#include "../presentation/main_window.hpp"
#include "../presentation/open_edit.hpp"
#include "app_binder.hpp"
#include "app_config.hpp"
#include "calendar/calendar_page.hpp"
#include "event_bus.hpp"
#include "graphics/render_to_png.hpp"
#include "project_document.hpp"
#include "runtime_options.hpp"
#include "startup_script.hpp"

namespace application {

namespace {

// The desktop may run on a font the calendar cannot draw with.
FontConfig ApplicationFont(const FontLookup& font_lookup) {
  FontConfig font_config = FontConfigFrom(QGuiApplication::font());
  if (const auto font_file = font_lookup.FileOf(font_config); !font_file) {
    std::cerr << font_file.error() << '\n';
    font_config.SetFamily(FontConfig().Family());
  }
  return font_config;
}

CalendarConfig CurrentYearCalendar() {
  const int year = QDate::currentDate().year();
  CalendarConfig calendar_config;
  calendar_config.SetYears({.first_year = year, .last_year = year});
  return calendar_config;
}

}  // namespace

AppComposition::AppComposition(LocaleFormatter& locale_formatter,
                               RuntimeOptions options)
    : locale_formatter_(locale_formatter),
      runtime_options_(std::move(options)),
      document_(bus_, locale_formatter, ApplicationFont(font_lookup_),
                CurrentYearCalendar()),
      csv_exchange_(bus_, document_, locale_formatter),
      interaction_controller_(bus_.hovered, bus_.elements_at_pointer,
                              bus_.selected_nodes, bus_.edit_requested),
      title_text_editor_(document_.TitleConfiguration(), bus_.text_edit),
      date_entry_editor_(document_.DateEntries(), bus_.date_entry_preview),
      startup_script_(runtime_options_, document_, csv_exchange_),
      // A top-level window has no Qt parent to own it, so the composition
      // root does — the same hand that owns everything else here.
      window_(std::make_unique<MainWindow>(nullptr, DefaultMainWindowConfig(),
                                           locale_formatter)) {
  file_commands_.emplace(*window_, document_, csv_exchange_,
                         [this](const PngExportConfig& config) {
                           return RenderPageAlone(config);
                         });
  // The commands go once the graphics are released, while the window can still
  // raise a menu action — hence the check rather than a captured address.
  QObject::connect(window_.get(), &MainWindow::FileCommandRequested,
                   &connection_scope_, [this](FileCommand command) {
                     if (file_commands_.has_value()) {
                       CommitOpenEdits();
                       file_commands_->Execute(command);
                     }
                   });
  window_->SetCloseQuery([this] {
    CommitOpenEdits();
    return !file_commands_.has_value() || file_commands_->MayLeaveProject();
  });
  QObject::connect(window_.get(), &MainWindow::Closing, &connection_scope_,
                   [this] { ReleaseGraphics(); });
  window_->Font().SetDrawnFamilySource([this](const FontConfig& font_config) {
    return font_lookup_.FileOf(font_config).transform([](const FontFile& file) {
      return file.family;
    });
  });

  startup_script_.RunBeforeGraphics(*window_);

  window_->show();
  window_->raise();
  window_->Canvas().InitOpenGL(
      [this] { OnGraphicsReady(); },
      [this](const std::string& message) { OnGraphicsFailed(message); });
}

AppComposition::~AppComposition() { ReleaseGraphics(); }

bool AppComposition::StartupFailed() const { return startup_script_.Failed(); }

void AppComposition::OnGraphicsReady() {
  try {
    CalendarPage& calendar_page = calendar_page_.emplace(
        window_->Canvas().Engine(), window_->Canvas(), font_lookup_,
        document_.FontConfiguration().Get(), locale_formatter_,
        bus_.scene_snapshot, bus_.calendar_metrics);
    wiring_.emplace(bus_, Components(calendar_page));
    startup_script_.RunAfterGraphics(*window_, calendar_page,
                                     title_text_editor_);
  } catch (const std::exception& error) {
    wiring_.reset();
    calendar_page_.reset();
    OnGraphicsFailed(std::string("scene setup failed: ") + error.what());
  }
}

std::expected<RgbaImage, std::string> AppComposition::RenderPageAlone(
    const PngExportConfig& config) {
  if (!calendar_page_.has_value()) {
    return std::unexpected("There is no page to render yet.");
  }
  calendar_page_->SetHighlightsVisible(false);
  auto image = window_->Canvas().RenderPng(config.Dpi(), config.MsaaSamples());
  calendar_page_->SetHighlightsVisible(true);
  return image;
}

void AppComposition::OnGraphicsFailed(const std::string& message) {
  std::cerr << message << '\n';
  const bool interactive = !IsNonInteractiveRun(runtime_options_);
  QTimer::singleShot(0, window_.get(), [this, message, interactive] {
    if (interactive) {
      QMessageBox::critical(window_.get(), "OpenGL",
                            QString::fromStdString(message));
    }
    window_->CloseUnasked();
    QCoreApplication::exit(EXIT_FAILURE);
  });
}

void AppComposition::CommitOpenEdits() {
  CommitOpenEdit(*window_);
  title_text_editor_.Commit();
}

AppComponents AppComposition::Components(CalendarPage& calendar_page) {
  return AppComponents{
      .date_categories_store = document_.DateCategories(),
      .date_entry_store = document_.DateEntries(),
      .page_setup_store = document_.PageSetup(),
      .font_config_store = document_.FontConfiguration(),
      .title_config_store = document_.TitleConfiguration(),
      .locale_config_store = document_.LocaleConfiguration(),
      .shape_configuration_store = document_.ShapeConfiguration(),
      .calendar_configuration_store = document_.CalendarConfiguration(),
      .png_export_config_store = document_.PngExportConfiguration(),
      .project_document = document_,
      .csv_exchange = csv_exchange_,
      .data_table_panel = window_->DataTable(),
      .date_categories_table_panel = window_->DateCategoriesTable(),
      .document_setup_panel = window_->DocumentSetup(),
      .page_setup_panel = window_->PageSetup(),
      .title_setup_panel = window_->TitleSetup(),
      .locale_setup_panel = window_->LocaleSetup(),
      .calendar_setup_panel = window_->CalendarSetup(),
      .csv_panel = window_->Csv(),
      .random_panel = window_->Random(),
      .png_export_panel = window_->PngExport(),
      .font_panel = window_->Font(),
      .scene_tree_panel = window_->SceneTree(),
      .selection_panel = window_->Selection(),
      .shape_setup_panel = window_->ShapeSetup(),
      .main_window = *window_,
      .calendar_page = calendar_page,
      .gl_canvas = window_->Canvas(),
      .interaction_controller = interaction_controller_,
      .title_text_editor = title_text_editor_,
      .date_entry_editor = date_entry_editor_,
  };
}

void AppComposition::ReleaseGraphics() {
  wiring_.reset();
  if (calendar_page_.has_value() && window_ && window_->Canvas().HasEngine()) {
    window_->Canvas().MakeGraphicsCurrent();
  }
  calendar_page_.reset();
  file_commands_.reset();
}

}  // namespace application
