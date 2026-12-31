#include "main_window.hpp"

#include <QtCore/qtmetamacros.h>

#include <QtCore/QFileInfo>
#include <QtCore/QPoint>
#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtCore/QTimer>
#include <QtCore/Qt>
#include <QtGui/QAction>
#include <QtGui/QCloseEvent>
#include <QtWidgets/QApplication>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QMenu>
#include <QtWidgets/QSplitter>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QWidget>
#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "../application/app_config.hpp"
#include "../domain/hovered_element.hpp"
#include "../domain/locale_config.hpp"
#include "../domain/locale_format.hpp"
#include "../domain/png_export_config.hpp"
#include "../domain/random_date_entries.hpp"
#include "calendar_panel.hpp"
#include "categories_panel.hpp"
#include "csv_panel.hpp"
#include "date_panel.hpp"
#include "document_panel.hpp"
#include "font_panel.hpp"
#include "gl_canvas.hpp"
#include "license_panel.hpp"
#include "locale_panel.hpp"
#include "main_menu.hpp"
#include "make_owned.hpp"
#include "page_panel.hpp"
#include "png_export_panel.hpp"
#include "random_panel.hpp"
#include "scene_tree_panel.hpp"
#include "selection_panel.hpp"
#include "shape_panel.hpp"
#include "side_tab_widget.hpp"
#include "text_copy_menu.hpp"
#include "title_panel.hpp"
#include "window_screenshot.hpp"

MainWindow::MainWindow(QWidget* parent,
                       const application::MainWindowConfig& config,
                       LocaleFormatter& locale_formatter)
    : QMainWindow(parent, config.flags),
      locale_formatter_(locale_formatter),
      program_title_(QString::fromStdString(config.title)) {
  ShowProjectName("New project");
  setObjectName(QString::fromStdString(config.object_name));
  move(config.position);
  resize(config.size);

  FollowLocale();
  CreateLayout(config.maximize_on_start);
  InitMenu();
  MakeOwned<TextCopyMenu>(this);
}

DateTablePanel& MainWindow::DataTable() { return *data_table_panel_; }

DateCategoriesTablePanel& MainWindow::DateCategoriesTable() {
  return *date_categories_table_panel_;
}

DocumentSetupPanel& MainWindow::DocumentSetup() {
  return *document_setup_panel_;
}

PageSetupPanel& MainWindow::PageSetup() { return *page_setup_panel_; }

TitleSetupPanel& MainWindow::TitleSetup() { return *title_setup_panel_; }

LocaleSetupPanel& MainWindow::LocaleSetup() { return *locale_setup_panel_; }

CalendarSetupPanel& MainWindow::CalendarSetup() {
  return *calendar_setup_panel_;
}

CsvPanel& MainWindow::Csv() { return *csv_panel_; }

RandomPanel& MainWindow::Random() { return *random_panel_; }

PngExportPanel& MainWindow::PngExport() { return *png_export_panel_; }

void MainWindow::ReceivePngExportConfig(const PngExportConfig& config) {
  menu_.ShowExportPngDpi(config.Dpi());
}

void MainWindow::ReceiveLocaleConfig(const LocaleConfig& /*locale_config*/) {
  FollowLocale();
}

void MainWindow::ReceiveProjectFilePath(const std::string& file_path) {
  ShowProjectName(QFileInfo(QString::fromStdString(file_path)).fileName());
}

void MainWindow::ReceiveUnsavedChanges(bool unsaved_changes) {
  setWindowModified(unsaved_changes);
}

FontPanel& MainWindow::Font() { return *font_panel_; }

ShapeSetupPanel& MainWindow::ShapeSetup() { return *shape_setup_panel_; }

SceneTreePanel& MainWindow::SceneTree() { return *scene_tree_panel_; }

SelectionPanel& MainWindow::Selection() { return *selection_panel_; }

GLCanvas& MainWindow::Canvas() { return *gl_canvas_; }

bool MainWindow::SelectTab(const std::string& label) {
  const QString wanted = QString::fromStdString(label);
  for (int index = 0; index < tabs_->count(); ++index) {
    if (tabs_->tabText(index).compare(wanted, Qt::CaseInsensitive) == 0) {
      tabs_->setCurrentIndex(index);
      return true;
    }
  }
  return false;
}

void MainWindow::RevealEntry(std::size_t entry) {
  const QWidget* open_tab = tabs_->currentWidget();
  if (open_tab != scene_tree_panel_ && open_tab != selection_panel_) {
    tabs_->setCurrentWidget(data_table_panel_);
  }
  data_table_panel_->ScrollToEntry(entry);
}

void MainWindow::OpenElementMenu(const std::vector<HoveredElement>& elements,
                                 const QPoint& position) {
  if (elements.empty()) {
    return;
  }
  auto* menu = MakeOwned<QMenu>(this);
  menu->setAttribute(Qt::WA_DeleteOnClose);
  for (const HoveredElement& element : elements) {
    const QAction* choice =
        menu->addAction(QString::fromStdString(element.node_path)
                            .section('/', -1)
                            .replace('&', "&&"));
    connect(choice, &QAction::triggered, this,
            [this, path = element.node_path] {
              emit ElementChosen(path);
              tabs_->setCurrentWidget(scene_tree_panel_);
            });
  }
  // Bold: the one a left click selects.
  menu->setDefaultAction(menu->actions().constFirst());
  menu->popup(position);
}

void MainWindow::OpenCsvTab() { tabs_->setCurrentWidget(csv_panel_); }

void MainWindow::OpenEntriesTab() {
  tabs_->setCurrentWidget(data_table_panel_);
}

void MainWindow::SetCloseQuery(std::function<bool()> may_close) {
  may_close_ = std::move(may_close);
}

void MainWindow::CloseUnasked() {
  QWidget* dialog = QApplication::activeModalWidget();
  if (dialog != nullptr && dialog->close()) {
    // Queued, so whoever opened the dialogue returns before the window goes.
    QTimer::singleShot(0, this, [this] { CloseUnasked(); });
    return;
  }
  may_close_ = nullptr;
  close();
}

void MainWindow::CloseAfter(int milliseconds) {
  QTimer::singleShot(milliseconds, this, [this] { CloseUnasked(); });
}

std::optional<std::string> MainWindow::SaveScreenshot(
    const std::string& file_path) {
  const window_screenshot::Overlay overlay{
      .image = gl_canvas_->CaptureImage(),
      .origin = gl_canvas_->mapTo(this, QPoint(0, 0)),
      .size = gl_canvas_->size(),
  };
  return window_screenshot::SaveWindowPng(*this, overlay, file_path);
}

void MainWindow::closeEvent(QCloseEvent* event) {
  if (may_close_ && !may_close_()) {
    event->ignore();
    return;
  }
  emit Closing();
  QMainWindow::closeEvent(event);
}

void MainWindow::ShowProjectName(const QString& name) {
  // Qt puts the mark for unsaved changes in place of [*].
  setWindowTitle(name + "[*] — " + program_title_);
}

void MainWindow::CreateLayout(bool maximize_on_start) {
  auto* splitter = MakeOwned<QSplitter>(Qt::Horizontal, this);

  auto* tabs = MakeOwned<SideTabWidget>(splitter);
  tabs_ = tabs;
  CreatePanels(tabs);

  auto* gl_canvas = MakeOwned<GLCanvas>(splitter);
  gl_canvas_ = gl_canvas;

  splitter->addWidget(tabs);
  splitter->addWidget(gl_canvas);
  // Half and half, and it stays that way when the window grows. Without the
  // sizes the tab widget's size hint would claim nearly everything and leave
  // the page a sliver; the stretch factors alone act on resizing only.
  splitter->setSizes({kEvenSplit, kEvenSplit});
  splitter->setStretchFactor(0, 1);
  splitter->setStretchFactor(1, 1);

  setCentralWidget(splitter);

  if (maximize_on_start) {
    showMaximized();
  }
}

void MainWindow::FollowLocale() {
  setLocale(QLocale(QString::fromStdString(locale_formatter_.LocaleName())));
}

void MainWindow::CreatePanels(QTabWidget* tabs) {
  auto* data_table_panel = MakeOwned<DateTablePanel>(tabs, locale_formatter_);
  data_table_panel_ = data_table_panel;
  auto* date_categories_table_panel = MakeOwned<DateCategoriesTablePanel>(tabs);
  date_categories_table_panel_ = date_categories_table_panel;
  auto* calendar_setup_panel = MakeOwned<CalendarSetupPanel>(tabs);
  calendar_setup_panel_ = calendar_setup_panel;
  auto* csv_panel = MakeOwned<CsvPanel>(tabs, locale_formatter_);
  csv_panel_ = csv_panel;
  auto* random_panel = MakeOwned<RandomPanel>(tabs);
  random_panel_ = random_panel;
  connect(random_panel, &RandomPanel::RandomEntriesRequested, data_table_panel,
          [data_table_panel](const RandomEntriesRequest& request) {
            if (request.replaces_entries) {
              data_table_panel->RemoveInvalidRows();
            }
          });
  auto* png_export_panel = MakeOwned<PngExportPanel>(tabs);
  png_export_panel_ = png_export_panel;
  auto* scene_tree_panel = MakeOwned<SceneTreePanel>(tabs);
  scene_tree_panel_ = scene_tree_panel;
  auto* selection_panel = MakeOwned<SelectionPanel>(tabs);
  selection_panel_ = selection_panel;
  auto* shape_setup_panel = MakeOwned<ShapeSetupPanel>(tabs);
  shape_setup_panel_ = shape_setup_panel;

  // Page, font and title share the tab "Document"; the collecting panel owns
  // the three children, and they get wired one by one through the pointers
  // below.
  auto* document_setup_panel = MakeOwned<DocumentSetupPanel>(tabs);
  document_setup_panel_ = document_setup_panel;
  page_setup_panel_ = document_setup_panel->GetPageSetupPanel();
  font_panel_ = document_setup_panel->GetFontPanel();
  title_setup_panel_ = document_setup_panel->GetTitleSetupPanel();

  tabs->addTab(date_categories_table_panel, "Categories");
  tabs->addTab(data_table_panel, "Entries");
  tabs->addTab(csv_panel, "CSV");
  tabs->addTab(random_panel, "Random");
  tabs->addTab(document_setup_panel, "Document");
  auto* locale_setup_panel =
      MakeOwned<LocaleSetupPanel>(tabs, locale_formatter_);
  locale_setup_panel_ = locale_setup_panel;
  tabs->addTab(locale_setup_panel, "Locale");
  tabs->addTab(shape_setup_panel, "Shapes");
  tabs->addTab(calendar_setup_panel, "Timeframe");
  tabs->addTab(png_export_panel, "PNG export");
  tabs->addTab(scene_tree_panel, "Scene");
  tabs->addTab(selection_panel, "Selection");
}

void MainWindow::InitMenu() {
  menu_.AttachTo(*this);
  const MainMenuActions& actions = menu_.Actions();

  ConnectFileCommand(actions.open_project, FileCommand::kOpenProject);
  ConnectFileCommand(actions.save_project, FileCommand::kSaveProject);
  ConnectFileCommand(actions.save_project_as, FileCommand::kSaveProjectAs);
  ConnectFileCommand(actions.import_csv, FileCommand::kImportCsv);
  ConnectFileCommand(actions.export_csv, FileCommand::kExportCsv);
  ConnectFileCommand(actions.export_png, FileCommand::kExportPng);
  connect(csv_panel_.data(), &CsvPanel::ImportRequested, this,
          [this] { emit FileCommandRequested(FileCommand::kImportCsv); });
  connect(csv_panel_.data(), &CsvPanel::TransferRequested, this,
          [this] { emit FileCommandRequested(FileCommand::kTransferCsv); });
  connect(csv_panel_.data(), &CsvPanel::ExportRequested, this,
          [this] { emit FileCommandRequested(FileCommand::kExportCsv); });
  connect(png_export_panel_.data(), &PngExportPanel::ExportRequested, this,
          [this] { emit FileCommandRequested(FileCommand::kExportPng); });
  connect(png_export_panel_.data(), &PngExportPanel::BrowseRequested, this,
          [this] { emit FileCommandRequested(FileCommand::kChoosePngFile); });

  connect(actions.quit, &QAction::triggered, this, [this] { close(); });
  connect(actions.license_info, &QAction::triggered, this, [this] {
    LicenseInformationDialog dialog(this);
    dialog.exec();
  });
}

void MainWindow::ConnectFileCommand(QAction* action, FileCommand command) {
  connect(action, &QAction::triggered, this,
          [this, command] { emit FileCommandRequested(command); });
}
