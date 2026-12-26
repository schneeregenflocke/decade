#ifndef CSV_PANEL_HPP
#define CSV_PANEL_HPP

#include <QtCore/QPointer>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QWidget>
#include <optional>

#include "../domain/csv_import.hpp"
#include "../domain/csv_options.hpp"
#include "../domain/locale_config.hpp"
#include "../domain/locale_format.hpp"
#include "locale_choice_box.hpp"

// Import and export of the entries as a CSV file. A file that got read shows
// here, with what was wrong in it, until the transfer takes it over.
class CsvPanel : public QWidget {
  Q_OBJECT

 public:
  CsvPanel(QWidget* parent, const LocaleFormatter& locale_formatter);

  void ReceivePendingImport(const std::optional<PendingCsvImport>& pending);

  // The project's locale: the files follow it unless they got one of their own.
  void ReceiveLocaleConfig(const LocaleConfig& locale_config);

 signals:
  void CsvOptionsEdited(const CsvOptions& options);
  void ImportRequested();
  void ExportRequested();
  void TransferRequested();

 private:
  [[nodiscard]] CsvOptions ReadOptions() const;

  void ShowPendingImport();
  void ShowEntries(const CsvDateEntries& content);
  void ShowWarnings(const CsvDateEntries& content);

  const LocaleFormatter& locale_formatter_;
  std::optional<PendingCsvImport> pending_;

  QPointer<LocaleChoiceBox> locale_;
  QPointer<QCheckBox> title_from_file_name_;
  QPointer<QLabel> summary_;
  QPointer<QTableWidget> entries_;
  QPointer<QTableWidget> warnings_;
  QPointer<QPushButton> transfer_button_;
};
#endif  // CSV_PANEL_HPP
