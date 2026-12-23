#include "main_menu.hpp"

#include <QtCore/QString>
#include <QtGui/QAction>
#include <QtGui/QKeySequence>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMenuBar>

const MainMenuActions& MainMenu::Actions() const { return actions_; }

void MainMenu::AttachTo(QMainWindow& window) {
  QMenuBar* menu_bar = window.menuBar();

  QMenu* file_menu = menu_bar->addMenu("&File");
  actions_.open_project = file_menu->addAction("&Open...");
  file_menu->addSeparator();
  actions_.save_project = file_menu->addAction("&Save");
  actions_.save_project->setShortcut(QKeySequence::Save);
  actions_.save_project_as = file_menu->addAction("Save &As...");
  file_menu->addSeparator();
  actions_.import_csv = file_menu->addAction("&Import csv...");
  actions_.export_csv = file_menu->addAction("&Export csv...");
  file_menu->addSeparator();
  actions_.export_png = file_menu->addAction(ExportPngLabel());
  file_menu->addSeparator();
  actions_.quit = file_menu->addAction("E&xit");
  actions_.quit->setShortcut(QKeySequence::Quit);

  QMenu* help_menu = menu_bar->addMenu("&Help");
  actions_.license_info = help_menu->addAction("&Open Source Licenses");
}

void MainMenu::ShowExportPngDpi(int dpi) {
  export_png_dpi_ = dpi;
  if (!actions_.export_png.isNull()) {
    actions_.export_png->setText(ExportPngLabel());
  }
}

QString MainMenu::ExportPngLabel() const {
  return QString("&Export png (%1 dpi)...").arg(export_png_dpi_);
}
