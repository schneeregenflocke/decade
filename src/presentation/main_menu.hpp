#ifndef MAIN_MENU_HPP
#define MAIN_MENU_HPP

#include <QtCore/QPointer>

#include "../domain/png_export_config.hpp"

class QAction;
class QMainWindow;
class QString;

// The commands of the main menu. QPointer, because the menu bar owns the
// actions.
struct MainMenuActions {
  QPointer<QAction> open_project;
  QPointer<QAction> save_project;
  QPointer<QAction> save_project_as;
  QPointer<QAction> import_csv;
  QPointer<QAction> export_csv;
  QPointer<QAction> export_png;
  QPointer<QAction> quit;
  QPointer<QAction> license_info;
};

// Presentation: it owns the menu *layout* alone (File plus Help). What a
// command does is the window's decision; this class builds the menu bar, hangs
// it onto a window and publishes the actions the window connects to. The menu
// changes when the menu changes — independently of wiring and commands.
class MainMenu {
 public:
  [[nodiscard]] const MainMenuActions& Actions() const;

  // Builds the menu into the window's menu bar. It has to run before the window
  // connects — the actions come into being here.
  void AttachTo(QMainWindow& window);

  void ShowExportPngDpi(int dpi);

 private:
  [[nodiscard]] QString ExportPngLabel() const;

  MainMenuActions actions_;
  int export_png_dpi_{PngExportConfig::kDefaultDpi};
};

#endif  // MAIN_MENU_HPP
