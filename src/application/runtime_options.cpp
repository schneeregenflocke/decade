#include "runtime_options.hpp"

#include <QtCore/qstringlist.h>

#include <QtCore/QCommandLineOption>
#include <QtCore/QCommandLineParser>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <iostream>
#include <limits>
#include <optional>
#include <string>

#include "../domain/png_export_config.hpp"

namespace application {

bool IsNonInteractiveRun(const RuntimeOptions& options) {
  return options.dump_png_path.has_value() ||
         options.dump_window_png_path.has_value() ||
         options.exit_after_ms.has_value();
}

void AddRuntimeOptions(QCommandLineParser& parser) {
  parser.addOption(
      {"dump-png", "render the calendar page to PNG (off-screen FBO)", "path"});
  parser.addOption({"dump-png-dpi", "export DPI for --dump-png", "dpi"});
  parser.addOption(
      {"dump-window-png", "capture the whole main window to PNG", "path"});
  parser.addOption({"select-tab",
                    "pre-select a notebook tab by label (case-insensitive)",
                    "label"});
  parser.addOption(
      {"exit-after-ms", "auto-close the main window after N ms", "ms"});
  parser.addOption({"debug-hover-bar",
                    "force the hover highlight on the bar of entry N (from 0)",
                    "index"});
  parser.addOption(
      {"debug-hover-title", "force the hover highlight on the title"});
  parser.addOption({"debug-edit-title",
                    "open the title editor and type the given text", "text"});
  parser.addOption({"debug-select-node",
                    "force the scene-tree selection on node path root/.../name",
                    "path"});
  parser.addOption({"debug-log", "enable debug logging"});
  parser.addOption({"script",
                    "play a GUI script, one step per line (operations.md)",
                    "path"});
  parser.addPositionalArgument("file", "project or CSV file to load at start",
                               "[file]");
}

namespace {

std::optional<std::string> FoundString(const QCommandLineParser& parser,
                                       const QString& name) {
  if (parser.isSet(name)) {
    return parser.value(name).toStdString();
  }
  return std::nullopt;
}

// A value that is no whole number within the bounds counts as absent — with a
// word on stderr, so a typo in a script does not pass unnoticed.
std::optional<int> FoundNumber(const QCommandLineParser& parser,
                               const QString& name, int minimum,
                               int maximum = std::numeric_limits<int>::max()) {
  if (!parser.isSet(name)) {
    return std::nullopt;
  }
  bool parsed = false;
  const int value = parser.value(name).toInt(&parsed);
  if (!parsed || value < minimum || value > maximum) {
    std::cerr << "--" << name.toStdString() << " needs a whole number from "
              << minimum << " to " << maximum << "; ignored\n";
    return std::nullopt;
  }
  return value;
}

}  // namespace

RuntimeOptions RuntimeOptionsFromParser(const QCommandLineParser& parser) {
  RuntimeOptions options;
  const auto positional = parser.positionalArguments();
  if (!positional.isEmpty()) {
    options.startup_file = positional.first().toStdString();
  }
  options.dump_png_path = FoundString(parser, "dump-png");
  options.dump_window_png_path = FoundString(parser, "dump-window-png");
  options.select_tab = FoundString(parser, "select-tab");
  options.debug_select_node = FoundString(parser, "debug-select-node");
  options.debug_hover_title = parser.isSet("debug-hover-title");
  options.debug_edit_title = FoundString(parser, "debug-edit-title");
  options.debug_log = parser.isSet("debug-log");
  options.gui_script = FoundString(parser, "script");

  options.dump_png_dpi =
      FoundNumber(parser, "dump-png-dpi", PngExportConfig::kMinDpi,
                  PngExportConfig::kMaxDpi);
  options.exit_after_ms = FoundNumber(parser, "exit-after-ms", 1);
  options.debug_hover_bar = FoundNumber(parser, "debug-hover-bar", 0);

  return options;
}
}  // namespace application
