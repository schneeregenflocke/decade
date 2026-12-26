#include "startup_script.hpp"

#include <QtCore/QCoreApplication>
#include <QtCore/QFileInfo>
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QTimer>
#include <QtCore/Qt>
#include <cstddef>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <optional>
#include <ranges>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "../common/debug_log.hpp"
#include "../domain/csv_import.hpp"
#include "../domain/hovered_element.hpp"
#include "../domain/png_export_config.hpp"
#include "../presentation/gl_canvas.hpp"
#include "../presentation/gui_script.hpp"
#include "../presentation/gui_script_runner.hpp"
#include "../presentation/main_window.hpp"
#include "../presentation/make_owned.hpp"
#include "../presentation/scene_tree_panel.hpp"
#include "calendar/calendar_page.hpp"
#include "calendar/title_text_editor.hpp"
#include "csv_exchange.hpp"
#include "graphics/pick_id.hpp"
#include "graphics/render_to_png.hpp"
#include "project_document.hpp"
#include "runtime_options.hpp"

namespace application {

namespace {

bool IsProjectFile(const QFileInfo& file) {
  return file.suffix().compare("json", Qt::CaseInsensitive) == 0;
}

// Not a failure: a header row leaves a warning too.
void ReportWarnings(const std::vector<CsvWarning>& warnings) {
  constexpr std::size_t kReportedWarnings = 10;
  for (const CsvWarning& warning :
       warnings | std::views::take(kReportedWarnings)) {
    std::cerr << "LoadStartupFile: row " << warning.row << ": " << warning.text
              << '\n';
  }
  if (warnings.size() > kReportedWarnings) {
    std::cerr << "LoadStartupFile: and " << warnings.size() - kReportedWarnings
              << " more warnings\n";
  }
}

}  // namespace

StartupScript::StartupScript(const RuntimeOptions& options,
                             ProjectDocument& document,
                             CsvExchange& csv_exchange)
    : options_(options),
      document_(document),
      csv_exchange_(csv_exchange),
      failed_(options.has_ignored_value) {}

void StartupScript::RunBeforeGraphics(MainWindow& window) {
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
                                     TitleTextEditor& title_text_editor) {
  LoadStartupFile();
  ApplyDebugHighlights(window, calendar_page, title_text_editor);
  WriteRequestedImages(window);
  StartGuiScript(window);
}

bool StartupScript::Failed() const { return failed_; }

void StartupScript::Fail(const std::string& message) {
  std::cerr << message << '\n';
  failed_ = true;
}

void StartupScript::SelectStartupTab(MainWindow& window) {
  if (!options_.select_tab) {
    return;
  }
  if (!window.SelectTab(*options_.select_tab)) {
    Fail("--select-tab: no tab labelled '" + *options_.select_tab + "'");
  }
}

void StartupScript::LoadStartupFile() {
  if (!options_.startup_file) {
    return;
  }
  const std::string& path = *options_.startup_file;

  const QFileInfo file(QString::fromStdString(path));
  if (!file.exists()) {
    Fail("LoadStartupFile: " + path + " not found, skipping");
    return;
  }

  if (decade_debug::LogEnabled()) {
    std::cout << "LoadStartupFile: loading " << path << '\n';
  }
  if (IsProjectFile(file)) {
    // Headless runs: errors to the console instead of into a modal dialogue,
    // which would block an --exit-after-ms run.
    if (const auto error = document_.LoadProject(path)) {
      Fail("LoadStartupFile: " + *error);
    }
    return;
  }
  LoadCsv(path);
}

void StartupScript::LoadCsv(const std::string& path) {
  if (const auto error = csv_exchange_.Read(path)) {
    Fail("LoadStartupFile: " + *error);
    return;
  }
  const auto& pending = csv_exchange_.Pending();
  if (pending) {
    ReportWarnings(pending->content.warnings);
  }
  if (!pending || pending->content.entries.empty()) {
    Fail("LoadStartupFile: no row holds a valid period: " + path);
    return;
  }
  // Without the question the window asks: the command line named the file for
  // it, and no project is open that could lose its entries.
  csv_exchange_.Transfer();
}

void StartupScript::ApplyDebugHighlights(MainWindow& window,
                                         CalendarPage& calendar_page,
                                         TitleTextEditor& title_text_editor) {
  const auto hover = [&calendar_page](const PickId& element) {
    if (const auto path = calendar_page.NodePathFor(element)) {
      calendar_page.ReceiveHovered(
          HoveredElement{.node_path = *path, .box = std::nullopt});
    }
  };
  // At most one element is ever hovered, so the two hover options exclude
  // each other.
  if (options_.debug_hover_title) {
    hover({.kind = PickId::Kind::kTitle, .index = 0});
  } else if (options_.debug_hover_bar) {
    const auto entry = static_cast<std::size_t>(*options_.debug_hover_bar);
    if (entry < document_.DateEntries().Get().Items().size()) {
      hover({.kind = PickId::Kind::kBar, .index = entry});
    } else {
      Fail("--debug-hover-bar: no entry " + std::to_string(entry));
    }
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
    if (!window.SceneTree().SelectNodeByPath(*options_.debug_select_node)) {
      Fail("--debug-select-node: no node at '" + *options_.debug_select_node +
           "'");
    }
  }
}

void StartupScript::WriteRequestedImages(MainWindow& window) {
  if (options_.dump_png_path) {
    const PngExportConfig& config = document_.PngExportConfiguration().Get();
    const int dpi = options_.dump_png_dpi.value_or(config.Dpi());
    if (decade_debug::LogEnabled()) {
      std::cout << "--dump-png: writing " << *options_.dump_png_path << " at "
                << dpi << " dpi\n";
    }
    const auto image = window.Canvas().RenderPng(dpi, config.MsaaSamples());
    if (!image) {
      Fail("--dump-png: " + image.error());
    } else if (const auto error = WritePng(*options_.dump_png_path, *image)) {
      Fail("--dump-png: " + *error);
    }
  }
  if (options_.dump_window_png_path) {
    const std::string path = *options_.dump_window_png_path;
    // After the first real paint alone, so every panel is drawn: queued on
    // the event loop, which runs it once the pending paints are through.
    QTimer::singleShot(0, &window, [this, &window, path] {
      if (decade_debug::LogEnabled()) {
        std::cout << "--dump-window-png: writing " << path << '\n';
      }
      if (const auto error = window.SaveScreenshot(path)) {
        Fail("--dump-window-png: " + *error);
      }
    });
  }
}

void StartupScript::StartGuiScript(MainWindow& window) {
  if (!options_.gui_script) {
    return;
  }
  // Queued, because the event loop has to run before it can be left, and this
  // may come from within show().
  const auto end_run = [&window] {
    QTimer::singleShot(0, &window,
                       [] { QCoreApplication::exit(EXIT_FAILURE); });
  };
  const std::ifstream file(*options_.gui_script);
  if (!file) {
    Fail("--script: cannot read " + *options_.gui_script);
    end_run();
    return;
  }
  std::stringstream text;
  text << file.rdbuf();
  auto steps = ParseGuiScript(text.str());
  if (!steps) {
    Fail("script: line " + std::to_string(steps.error().line) + ": " +
         steps.error().message);
    end_run();
    return;
  }
  // The window owns the runner, so it stops with the window.
  MakeOwned<GuiScriptRunner>(std::move(*steps), window, [&window] {
    window.CloseUnasked();
  })->Start();
}

}  // namespace application
