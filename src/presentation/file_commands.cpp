#include "file_commands.hpp"

#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QTime>
#include <QtWidgets/QAbstractButton>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QMessageBox>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "../application/csv_exchange.hpp"
#include "../application/png_write_job.hpp"
#include "../application/project_document.hpp"
#include "../application/unsaved_changes.hpp"
#include "../domain/png_export_config.hpp"
#include "../domain/png_export_config_store.hpp"
#include "date_panel.hpp"
#include "main_window.hpp"
#include "png_export_panel.hpp"

namespace {

// "CSV and TXT files (*.csv *.txt)" -> "*.csv", "*.txt".
QStringList PatternsOf(const QString& filter) {
  return filter.section('(', 1).section(')', 0, 0).split(' ');
}

}  // namespace

FileCommands::FileCommands(MainWindow& window,
                           application::ProjectDocument& document,
                           application::CsvExchange& csv_exchange,
                           PageRenderer render_page)
    : window_(window),
      document_(document),
      csv_exchange_(csv_exchange),
      render_page_(std::move(render_page)) {}

void FileCommands::Execute(FileCommand command) {
  switch (command) {
    case FileCommand::kOpenProject:
      OpenProject();
      break;
    case FileCommand::kSaveProject:
      SaveProject();
      break;
    case FileCommand::kSaveProjectAs:
      SaveProjectAs();
      break;
    case FileCommand::kImportCsv:
      ImportCsv();
      break;
    case FileCommand::kTransferCsv:
      TransferCsv();
      break;
    case FileCommand::kExportCsv:
      ExportCsv();
      break;
    case FileCommand::kExportPng:
      ExportPng();
      break;
    case FileCommand::kChoosePngFile:
      ChoosePngFile();
      break;
  }
}

bool FileCommands::MayLeaveProject() {
  return application::MayLeaveProject(
      document_.HasUnsavedChanges(),
      [this] { return AskAboutUnsavedChanges(); },
      [this] { return SaveProject(); });
}

application::UnsavedChangesAnswer FileCommands::AskAboutUnsavedChanges() {
  const QString project =
      document_.HasFilePath()
          ? QFileInfo(QString::fromStdString(document_.FilePath())).fileName()
          : QString("The new project");
  QMessageBox question(
      QMessageBox::Warning, "Unsaved changes",
      project + " holds unsaved changes.\nDo you want to save them?",
      QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, &window_);
  question.setDefaultButton(QMessageBox::Save);
  // Some desktops write "Close without Saving", which is wrong when another
  // project gets opened.
  question.button(QMessageBox::Discard)->setText("&Discard");
  switch (question.exec()) {
    case QMessageBox::Save:
      return application::UnsavedChangesAnswer::kSave;
    case QMessageBox::Discard:
      return application::UnsavedChangesAnswer::kDiscard;
    default:
      return application::UnsavedChangesAnswer::kCancel;
  }
}

void FileCommands::OpenProject() {
  if (!MayLeaveProject()) {
    return;
  }
  const std::string file_path = AskOpenPath("Open File", kProjectFile.filter);
  if (file_path.empty()) {
    return;
  }
  if (const auto error = document_.LoadProject(file_path)) {
    Report("Open File", error);
    return;
  }
  window_.DataTable().RemoveInvalidRows();
}

bool FileCommands::SaveProject() {
  if (!document_.HasFilePath()) {
    return SaveProjectAs();
  }
  return SaveProjectTo(document_.FilePath());
}

bool FileCommands::SaveProjectAs() {
  const std::string file_path = AskSavePath("Save File", kProjectFile);
  if (file_path.empty()) {
    return false;
  }
  return SaveProjectTo(file_path);
}

bool FileCommands::SaveProjectTo(const std::string& file_path) {
  const auto error = document_.SaveProject(file_path);
  Report("Save File", error);
  return !error.has_value();
}

void FileCommands::ImportCsv() {
  const QString title = "Import file";
  const std::string file_path = AskOpenPath(title, kCsvFile.filter);
  if (file_path.empty()) {
    return;
  }
  if (const auto error = csv_exchange_.Read(file_path)) {
    Report(title, error);
    return;
  }
  window_.OpenCsvTab();
}

void FileCommands::TransferCsv() {
  const auto& pending = csv_exchange_.Pending();
  if (!pending) {
    return;
  }
  const QString file_name =
      QFileInfo(QString::fromStdString(pending->file_path)).fileName();
  QString question = QString(
                         "Replace the entries of the project (%1) by those "
                         "of %2 (%3)?")
                         .arg(document_.DateEntries().Get().Items().size())
                         .arg(file_name)
                         .arg(pending->content.entries.size());
  if (const auto title = csv_exchange_.TitleAfterTransfer()) {
    question += "\nThe calendar gets the title \"" +
                QString::fromStdString(*title) + "\".";
  }
  if (!pending->content.warnings.empty()) {
    question += "\nWarnings about the file: " +
                QString::number(pending->content.warnings.size()) + ".";
  }
  if (QMessageBox::question(&window_, "Transfer to Entries", question,
                            QMessageBox::Yes | QMessageBox::No,
                            QMessageBox::No) != QMessageBox::Yes) {
    return;
  }
  csv_exchange_.Transfer();
  window_.DataTable().RemoveInvalidRows();
  window_.OpenEntriesTab();
}

void FileCommands::ExportCsv() {
  const std::string file_path = AskSavePath("Export file", kCsvFile);
  if (file_path.empty()) {
    return;
  }
  Report("Export file", csv_exchange_.Export(file_path));
}

void FileCommands::ExportPng() {
  const QString title = "Export PNG file";
  if (png_write_job_ && png_write_job_->Running()) {
    Report(title, "An export is still running.");
    return;
  }
  PngExportConfigStore& store = document_.PngExportConfiguration();
  PngExportConfig config = store.Get();
  std::string file_path = config.ResolvedFilePath(document_.FilePath());
  if (file_path.empty()) {
    file_path =
        AskSavePath(title, kPngFile, QString::fromStdString(config.FilePath()));
    if (file_path.empty()) {
      return;
    }
    config.SetFilePath(file_path);
    store.ReceivePngExportConfig(config);
  } else if (QFileInfo::exists(QString::fromStdString(file_path)) &&
             !ConfirmOverwrite(title, QString::fromStdString(file_path))) {
    return;
  }
  auto image = render_page_(config);
  PngExportPanel& panel = window_.PngExport();
  if (!image) {
    Report(title, image.error());
    panel.ShowExportFailed();
    return;
  }
  WritePngInBackground(title, file_path, *std::move(image));
}

void FileCommands::WritePngInBackground(const QString& title,
                                        const std::string& file_path,
                                        RgbaImage image) {
  PngExportPanel& panel = window_.PngExport();
  const std::string saved_path = QFileInfo(QString::fromStdString(file_path))
                                     .absoluteFilePath()
                                     .toStdString();
  panel.ShowExportStarted();
  png_write_job_ = std::make_unique<PngWriteJob>(file_path, std::move(image));
  QObject::connect(png_write_job_.get(), &PngWriteJob::Progressed, &panel,
                   &PngExportPanel::ShowProgress);
  QObject::connect(png_write_job_.get(), &PngWriteJob::Finished, &panel,
                   [this, &panel, title,
                    saved_path](const std::optional<std::string>& error) {
                     Report(title, error);
                     if (error) {
                       panel.ShowExportFailed();
                     } else {
                       panel.ShowSaved(saved_path, QTime::currentTime());
                     }
                   });
}

void FileCommands::ChoosePngFile() {
  PngExportConfigStore& store = document_.PngExportConfiguration();
  PngExportConfig config = store.Get();
  const std::string file_path = AskSavePath(
      "PNG export file", kPngFile,
      QString::fromStdString(config.ResolvedFilePath(document_.FilePath())),
      QFileDialog::DontConfirmOverwrite);
  if (file_path.empty()) {
    return;
  }
  config.SetFilePath(file_path);
  store.ReceivePngExportConfig(config);
}

std::string FileCommands::AskOpenPath(const QString& title,
                                      const QString& filter) {
  return QFileDialog::getOpenFileName(&window_, title, QString(), filter)
      .toStdString();
}

std::string FileCommands::AskSavePath(const QString& title,
                                      const FileType& type,
                                      const QString& start,
                                      QFileDialog::Options options) {
  const QString chosen = QFileDialog::getSaveFileName(
      &window_, title, start, type.filter, nullptr, options);
  if (chosen.isEmpty()) {
    return {};
  }
  // By the filter rather than by any dot: "plan.2024" is a name without one.
  if (QDir::match(PatternsOf(type.filter), QFileInfo(chosen).fileName())) {
    return chosen.toStdString();
  }
  const QString with_extension = chosen + "." + type.extension;
  if (!options.testFlag(QFileDialog::DontConfirmOverwrite) &&
      QFileInfo::exists(with_extension) &&
      !ConfirmOverwrite(title, with_extension)) {
    return {};
  }
  return with_extension.toStdString();
}

bool FileCommands::ConfirmOverwrite(const QString& title,
                                    const QString& file_path) const {
  const QString question =
      file_path + " already exists.\nDo you want to replace it?";
  return QMessageBox::warning(&window_, title, question,
                              QMessageBox::Yes | QMessageBox::No) ==
         QMessageBox::Yes;
}

void FileCommands::Report(const QString& title,
                          const std::optional<std::string>& error) const {
  if (error) {
    QMessageBox::critical(&window_, title, QString::fromStdString(*error));
  }
}
