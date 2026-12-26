#ifndef STARTUP_SCRIPT_HPP
#define STARTUP_SCRIPT_HPP

#include <string>

#include "../presentation/main_window.hpp"
#include "calendar/calendar_page.hpp"
#include "calendar/title_text_editor.hpp"
#include "csv_exchange.hpp"
#include "project_document.hpp"
#include "runtime_options.hpp"

namespace application {

// Turns the command line into actions — load the startup file, preselect a tab,
// write an image, close after N milliseconds — so the window knows nothing of
// runtime options.
//
// Two moments, because OpenGL stands ready with a delay: whatever works without
// a context runs at once, the rest afterwards.
class StartupScript {
 public:
  StartupScript(const RuntimeOptions& options, ProjectDocument& document,
                CsvExchange& csv_exchange);

  void RunBeforeGraphics(MainWindow& window);

  void RunAfterGraphics(MainWindow& window, CalendarPage& calendar_page,
                        TitleTextEditor& title_text_editor);

  // Opt-in: what came as a positional argument gets loaded, and nothing else.
  // Without one an empty project starts; a default path relative to the working
  // directory deliberately does not exist.
  void LoadStartupFile();

  // Whether anything the command line asked for could not be done.
  [[nodiscard]] bool Failed() const;

 private:
  void Fail(const std::string& message);

  void LoadCsv(const std::string& path);

  void SelectStartupTab(MainWindow& window);

  void ApplyDebugHighlights(MainWindow& window, CalendarPage& calendar_page,
                            TitleTextEditor& title_text_editor);

  void WriteRequestedImages(MainWindow& window);

  // Last, so the script meets the window the other options prepared. A script
  // that does not parse ends the run before its first step.
  void StartGuiScript(MainWindow& window);

  const RuntimeOptions& options_;
  ProjectDocument& document_;
  CsvExchange& csv_exchange_;
  bool failed_;
};

}  // namespace application

#endif  // STARTUP_SCRIPT_HPP
