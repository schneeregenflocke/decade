#ifndef FILE_COMMANDS_HPP
#define FILE_COMMANDS_HPP

#include <QtCore/QFileInfo>
#include <QtCore/QString>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QMessageBox>
#include <expected>
#include <functional>
#include <memory>
#include <optional>
#include <string>

#include "../application/csv_exchange.hpp"
#include "../application/png_write_job.hpp"
#include "../application/project_document.hpp"
#include "../application/unsaved_changes.hpp"
#include "../domain/png_export_config.hpp"
#include "graphics/render_to_png.hpp"
#include "main_window.hpp"

// Carries out the menu commands around files: show the dialogue, fetch the
// path, have the project loaded or written, report errors. The dialogues are
// the reason this sits in presentation — nothing gets computed here.
class FileCommands {
 public:
  // Renders the page alone, without what the screen shows on top. The error,
  // display-ready: why there is no image.
  using PageRenderer = std::function<std::expected<RgbaImage, std::string>(
      const PngExportConfig& config)>;

  FileCommands(MainWindow& window, application::ProjectDocument& document,
               application::CsvExchange& csv_exchange,
               PageRenderer render_page);

  void Execute(FileCommand command);

  // Asks about unsaved changes, if there are any. False: the project stays.
  [[nodiscard]] bool MayLeaveProject();

 private:
  // The dialogue filter and the suffix a name gets when it carries none of the
  // ones the filter shows.
  //
  // `const char*` and not `std::string_view`, against the usual preference:
  // these are string literals in a `static constexpr` member, so they have
  // static storage duration and encode neither ownership nor a dangling risk —
  // and every consumer is a QString, which takes a `const char*` and no
  // string_view. A view would buy nothing and cost a `.data()` at each call,
  // where null termination would hold only by accident.
  struct FileType {
    const char* filter;
    const char* extension;
  };
  static constexpr FileType kProjectFile{
      .filter = "decade projects (*.json)",
      .extension = "json",
  };
  static constexpr FileType kCsvFile{
      .filter = "CSV and TXT files (*.csv *.txt)",
      .extension = "csv",
  };
  static constexpr FileType kPngFile{
      .filter = "PNG files (*.png)",
      .extension = "png",
  };

  void OpenProject();

  // Saving without a known path asks exactly as "save as" does. Both report
  // whether the project got saved.
  bool SaveProject();

  bool SaveProjectAs();

  bool SaveProjectTo(const std::string& file_path);

  [[nodiscard]] application::UnsavedChangesAnswer AskAboutUnsavedChanges();

  // Reads the file for the CSV tab to show; the project stays as it is.
  void ImportCsv();

  // Asks before the entries that got read replace the present ones.
  void TransferCsv();

  void ExportCsv();

  // Exports to the configured place: the dialogue opens only when neither the
  // tab nor the project file names one, and the chosen place stays configured.
  // The page renders here, where the GL context lives; the compression goes on
  // in a PngWriteJob, which reports to the tab.
  void ExportPng();

  void WritePngInBackground(const QString& title, const std::string& file_path,
                            RgbaImage image);

  // Skips the overwrite question: choosing writes nothing, and the export asks
  // before it replaces a file.
  void ChoosePngFile();

  // An empty return value means: cancelled.
  [[nodiscard]] std::string AskOpenPath(const QString& title,
                                        const QString& filter);

  // The overwrite question of the save dialogue asks about the typed name
  // alone, so the suffix gets appended afterwards and the question repeated for
  // the completed name — unless `options` turns the question off.
  [[nodiscard]] std::string AskSavePath(const QString& title,
                                        const FileType& type,
                                        const QString& start = QString(),
                                        QFileDialog::Options options = {});

  [[nodiscard]] bool ConfirmOverwrite(const QString& title,
                                      const QString& file_path) const;

  void Report(const QString& title,
              const std::optional<std::string>& error) const;

  MainWindow& window_;
  application::ProjectDocument& document_;
  application::CsvExchange& csv_exchange_;
  PageRenderer render_page_;
  std::unique_ptr<PngWriteJob> png_write_job_;
};

#endif  // FILE_COMMANDS_HPP
