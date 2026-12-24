#include "startup_script.hpp"

#include <QtCore/QCoreApplication>
#include <QtCore/QFileInfo>
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QTimer>
#include <QtCore/Qt>
#include <cstddef>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>

#include "../common/debug_log.hpp"
#include "../domain/png_export_config.hpp"
#include "../presentation/gl_canvas.hpp"
#include "../presentation/gui_script.hpp"
#include "../presentation/gui_script_runner.hpp"
#include "../presentation/main_window.hpp"
#include "../presentation/make_owned.hpp"
#include "../presentation/scene_tree_panel.hpp"
#include "calendar/calendar_page.hpp"
#include "calendar/title_text_editor.hpp"
#include "graphics/pick_id.hpp"
#include "graphics/render_to_png.hpp"
#include "project_document.hpp"
#include "runtime_options.hpp"

namespace application {

namespace {

bool IsProjectFile(const QFileInfo& file) {
  return file.suffix().compare("json", Qt::CaseInsensitive) == 0;
}

}  // namespace

StartupScript::StartupScript(const RuntimeOptions& options,
                             ProjectDocument& document)
    : options_(options), document_(document) {}

void StartupScript::RunBeforeGraphics(MainWindow& window) const {
  SelectStartupTab(window);
  if (options_.exit_after_ms) {
    if (decade_debug::LogEnabled()) {
      std::cout << "Auto-exit in ms: " << *options_.exit_after_ms << '\n';
    }
    window.CloseAfter(*options_.exit_after_ms);
  }
}

void StartupScript::RunAfterGraphics(MainWindow& window,
                                     CalendarPage& calendar_page,
                                     TitleTextEditor& title_text_editor) const {
  LoadStartupFile();
  ApplyDebugHighlights(window, calendar_page, title_text_editor);
  WriteRequestedImages(window);
  StartGuiScript(window);
}

void StartupScript::SelectStartupTab(MainWindow& window) const {
  if (!options_.select_tab) {
    return;
  }
  if (!window.SelectTab(*options_.select_tab)) {
    std::cerr << "--select-tab: no tab labelled '" << *options_.select_tab
              << "'\n";
  }
}

void StartupScript::LoadStartupFile() const {
  if (!options_.startup_file) {
    return;
  }
  const std::string& path = *options_.startup_file;

  const QFileInfo file(QString::fromStdString(path));
  if (!file.exists()) {
    std::cerr << "LoadStartupFile: " << path << " not found, skipping\n";
    return;
  }

  if (decade_debug::LogEnabled()) {
    std::cout << "LoadStartupFile: loading " << path << '\n';
  }
  if (IsProjectFile(file)) {
    // Headless runs: errors to the console instead of into a modal dialogue,
    // which would block an --exit-after-ms run.
    if (const auto error = document_.LoadProject(path)) {
      std::cerr << "LoadStartupFile: " << *error << '\n';
    }
    return;
  }
  const auto imported = document_.ImportCsv(path);
  if (!imported) {
    std::cerr << "LoadStartupFile: " << imported.error() << '\n';
  } else if (*imported) {
    std::cerr << "LoadStartupFile: " << **imported << '\n';
  }
}

void StartupScript::ApplyDebugHighlights(
    MainWindow& window, CalendarPage& calendar_page,
    TitleTextEditor& title_text_editor) const {
  // At most one element is ever hovered, so the two hover options exclude
  // each other.
  if (options_.debug_hover_title) {
    calendar_page.ReceiveHovered(
        PickId{.kind = PickId::Kind::kTitle, .index = 0});
  } else if (options_.debug_hover_bar) {
    calendar_page.ReceiveHovered(PickId{
        .kind = PickId::Kind::kBar,
        .index = static_cast<std::size_t>(*options_.debug_hover_bar),
    });
  }
  if (options_.debug_edit_title) {
    title_text_editor.Begin(PickId{.kind = PickId::Kind::kTitle, .index = 0});
    if (!options_.debug_edit_title->empty()) {
      title_text_editor.Insert(*options_.debug_edit_title);
    }
  }
  if (options_.debug_select_node) {
    // Over the real selection path (tree -> detail grid -> bus -> highlight),
    // so this walks the panel exactly as a click would.
    window.SceneTree().SelectNodeByPath(*options_.debug_select_node);
  }
}

void StartupScript::WriteRequestedImages(MainWindow& window) const {
  if (options_.dump_png_path) {
    const PngExportConfig& config = document_.PngExportConfiguration().Get();
    const int dpi = options_.dump_png_dpi.value_or(config.Dpi());
    if (decade_debug::LogEnabled()) {
      std::cout << "--dump-png: writing " << *options_.dump_png_path << " at "
                << dpi << " dpi\n";
    }
    const auto image = window.Canvas().RenderPng(dpi, config.MsaaSamples());
    if (!image) {
      std::cerr << "--dump-png: " << image.error() << '\n';
    } else if (const auto error = WritePng(*options_.dump_png_path, *image)) {
      std::cerr << "--dump-png: " << *error << '\n';
    }
  }
  if (options_.dump_window_png_path) {
    const std::string path = *options_.dump_window_png_path;
    // After the first real paint alone, so every panel is drawn: queued on
    // the event loop, which runs it once the pending paints are through.
    QTimer::singleShot(0, &window, [&window, path] {
      if (decade_debug::LogEnabled()) {
        std::cout << "--dump-window-png: writing " << path << '\n';
      }
      if (!window.SaveScreenshot(path)) {
        std::cerr << "--dump-window-png: failed to write " << path << '\n';
      }
    });
  }
}

void StartupScript::StartGuiScript(MainWindow& window) const {
  if (!options_.gui_script) {
    return;
  }
  const std::ifstream file(*options_.gui_script);
  if (!file) {
    std::cerr << "--script: cannot read " << *options_.gui_script << '\n';
    QCoreApplication::exit(1);
    return;
  }
  std::stringstream text;
  text << file.rdbuf();
  auto steps = ParseGuiScript(text.str());
  if (!steps) {
    std::cerr << "script: line " << steps.error().line << ": "
              << steps.error().message << '\n';
    QCoreApplication::exit(1);
    return;
  }
  // The window owns the runner, so it stops with the window.
  MakeOwned<GuiScriptRunner>(std::move(*steps), window)->Start();
}

}  // namespace application
