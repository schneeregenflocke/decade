#ifndef MAIN_WINDOW_HPP
#define MAIN_WINDOW_HPP

#include <QtCore/QPoint>
#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtCore/QTimer>
#include <QtGui/QCloseEvent>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QSplitter>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QWidget>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "../application/app_config.hpp"
#include "../domain/hovered_element.hpp"
#include "../domain/locale_format.hpp"
#include "../domain/png_export_config.hpp"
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
#include "page_panel.hpp"
#include "png_export_panel.hpp"
#include "random_panel.hpp"
#include "scene_tree_panel.hpp"
#include "selection_panel.hpp"
#include "shape_panel.hpp"
#include "title_panel.hpp"
#include "window_screenshot.hpp"

// Menu commands handled outside the window, because they concern the project.
// Quit and the licence text stay here — they need nobody but the window
// itself.
enum class FileCommand : std::uint8_t {
  kOpenProject,
  kSaveProject,
  kSaveProjectAs,
  kImportCsv,
  kTransferCsv,
  kExportCsv,
  kExportPng,
  kChoosePngFile,
};

// The main window: it builds the layout, owns panels, canvas and menu and
// reports menu commands as a signal. It knows neither stores nor bus — whoever
// wires the panels fetches them through the accessors.
class MainWindow : public QMainWindow {
  Q_OBJECT

 public:
  MainWindow(QWidget* parent, const application::MainWindowConfig& config,
             LocaleFormatter& locale_formatter);

  ~MainWindow() override = default;
  MainWindow(const MainWindow&) = delete;
  MainWindow& operator=(const MainWindow&) = delete;
  MainWindow(MainWindow&&) = delete;
  MainWindow& operator=(MainWindow&&) = delete;

  [[nodiscard]] DateTablePanel& DataTable();
  [[nodiscard]] DateCategoriesTablePanel& DateCategoriesTable();
  [[nodiscard]] DocumentSetupPanel& DocumentSetup();
  [[nodiscard]] PageSetupPanel& PageSetup();
  [[nodiscard]] TitleSetupPanel& TitleSetup();
  [[nodiscard]] LocaleSetupPanel& LocaleSetup();
  [[nodiscard]] CalendarSetupPanel& CalendarSetup();
  [[nodiscard]] CsvPanel& Csv();
  [[nodiscard]] RandomPanel& Random();
  [[nodiscard]] PngExportPanel& PngExport();
  [[nodiscard]] FontPanel& Font();
  [[nodiscard]] ShapeSetupPanel& ShapeSetup();
  [[nodiscard]] SceneTreePanel& SceneTree();
  [[nodiscard]] SelectionPanel& Selection();
  [[nodiscard]] GLCanvas& Canvas();

  // The menu entry names the resolution it exports at.
  void ReceivePngExportConfig(const PngExportConfig& config);

  // The title names the project file and marks unsaved changes.
  void ReceiveProjectFilePath(const std::string& file_path);
  void ReceiveUnsavedChanges(bool unsaved_changes);

  // Hands the locale on to the number and date fields of every panel.
  void ReceiveLocaleConfig(const LocaleConfig& locale_config);

  // Preselects the tab with this caption (case-insensitively). It reports
  // whether the tab exists.
  [[nodiscard]] bool SelectTab(const std::string& label);

  // Brings the entries table to the front and scrolls to the row of the date
  // entry. An open scene tree or selection tab stays in front, because it shows
  // the entry too.
  void RevealEntry(std::size_t entry);

  // Offers the elements at a position on the screen, first to last. The chosen
  // one gets reported, and the scene tree comes to the front to show it.
  void OpenElementMenu(const std::vector<HoveredElement>& elements,
                       const QPoint& position);

  // What an import read stands in the one, what it transferred in the other.
  void OpenCsvTab();
  void OpenEntriesTab();

  // Asks before the window closes; false keeps it open. A callback rather than
  // a signal, because a signal carries no answer.
  void SetCloseQuery(std::function<bool()> may_close);

  // Closes without asking, for a run nobody watches: a question would hold it
  // forever, and so would a dialogue already open, which gets cancelled first.
  void CloseUnasked();

  // The same after N milliseconds.
  void CloseAfter(int milliseconds);

  // Writes the whole window as a PNG: the widget capture plus the mounted-in GL
  // content, which the widget capture does not draw.
  [[nodiscard]] std::optional<std::string> SaveScreenshot(
      const std::string& file_path);

 signals:
  void FileCommandRequested(FileCommand command);

  void ElementChosen(const std::string& node_path);

  // Fires while the window is still whole, so whoever holds wiring onto its
  // children can dissolve it before the children go.
  void Closing();

 protected:
  void closeEvent(QCloseEvent* event) override;

 private:
  // Any two equal numbers do: QSplitter reads the sizes as proportions of the
  // space it actually has.
  static constexpr int kEvenSplit = 10000;

  void ShowProjectName(const QString& name);

  void CreateLayout(bool maximize_on_start);

  void FollowLocale();

  void CreatePanels(QTabWidget* tabs);

  void InitMenu();

  void ConnectFileCommand(QAction* action, FileCommand command);

  LocaleFormatter& locale_formatter_;
  QString program_title_;
  std::function<bool()> may_close_;

  QPointer<QTabWidget> tabs_;

  QPointer<DateCategoriesTablePanel> date_categories_table_panel_;
  QPointer<DocumentSetupPanel> document_setup_panel_;
  QPointer<PageSetupPanel> page_setup_panel_;
  QPointer<TitleSetupPanel> title_setup_panel_;
  QPointer<LocaleSetupPanel> locale_setup_panel_;
  QPointer<CalendarSetupPanel> calendar_setup_panel_;
  QPointer<CsvPanel> csv_panel_;
  QPointer<RandomPanel> random_panel_;
  QPointer<PngExportPanel> png_export_panel_;
  QPointer<GLCanvas> gl_canvas_;
  QPointer<FontPanel> font_panel_;
  QPointer<DateTablePanel> data_table_panel_;
  QPointer<SceneTreePanel> scene_tree_panel_;
  QPointer<SelectionPanel> selection_panel_;
  QPointer<ShapeSetupPanel> shape_setup_panel_;

  MainMenu menu_;
};

#endif  // MAIN_WINDOW_HPP
