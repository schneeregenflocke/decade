#include "csv_panel.hpp"

#include <QtCore/qtmetamacros.h>

#include <QtCore/QFileInfo>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtWidgets/QAbstractItemView>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QTableWidgetItem>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>
#include <cstddef>
#include <optional>
#include <string>

#include "../domain/csv_import.hpp"
#include "../domain/csv_options.hpp"
#include "../domain/date_period.hpp"
#include "../domain/locale_config.hpp"
#include "../domain/locale_format.hpp"
#include "locale_choice_box.hpp"
#include "make_owned.hpp"

namespace {

std::string ProjectLocaleLabel(const LocaleFormatter& locale_formatter) {
  return "As the project: " + LocaleLabel(locale_formatter.LocaleName());
}

QTableWidget* MakeReadOnlyTable(const QStringList& columns, QWidget* parent) {
  auto* table = MakeOwned<QTableWidget>(parent);
  table->setColumnCount(static_cast<int>(columns.size()));
  table->setHorizontalHeaderLabels(columns);
  table->setEditTriggers(QAbstractItemView::NoEditTriggers);
  table->setSelectionBehavior(QAbstractItemView::SelectRows);
  table->verticalHeader()->setVisible(false);
  table->horizontalHeader()->setStretchLastSection(true);
  return table;
}

void SetCell(QTableWidget& table, int row, int column,
             const std::string& text) {
  auto* item = MakeOwned<QTableWidgetItem>();
  item->setText(QString::fromStdString(text));
  table.setItem(row, column, item);
}

QString Counted(std::size_t count, const QString& singular,
                const QString& plural) {
  return QString::number(count) + " " + (count == 1 ? singular : plural);
}

}  // namespace

CsvPanel::CsvPanel(QWidget* parent, const LocaleFormatter& locale_formatter)
    : QWidget(parent), locale_formatter_(locale_formatter) {
  const CsvOptions defaults;
  locale_ =
      MakeOwned<LocaleChoiceBox>(this, ProjectLocaleLabel(locale_formatter));
  locale_->setToolTip(
      "How the CSV files write their dates, for the import and the export. "
      "ISO dates like 2030-06-10 get read in every locale.");
  title_from_file_name_ = MakeOwned<QCheckBox>(this);
  title_from_file_name_->setChecked(defaults.TitleFromFileName());
  title_from_file_name_->setToolTip(
      "The transfer sets the calendar title to the imported file's name, "
      "without its extension.");

  auto* import_button = MakeOwned<QPushButton>("Import File…", this);
  auto* export_button = MakeOwned<QPushButton>("Export File…", this);
  transfer_button_ = MakeOwned<QPushButton>("Transfer to Entries…", this);

  summary_ = MakeOwned<QLabel>(this);
  summary_->setWordWrap(true);
  entries_ = MakeReadOnlyTable({"From Date", "To Date"}, this);
  warnings_ = MakeReadOnlyTable({"Row", "Warning"}, this);

  auto* form = MakeOwned<QFormLayout>();
  form->addRow("Locale", locale_.data());
  form->addRow("Use file name as title", title_from_file_name_.data());

  auto* files_layout = MakeOwned<QHBoxLayout>();
  files_layout->addWidget(import_button);
  files_layout->addWidget(export_button);
  files_layout->addStretch(1);

  auto* vertical_layout = MakeOwned<QVBoxLayout>();
  vertical_layout->addLayout(form);
  vertical_layout->addLayout(files_layout);
  vertical_layout->addWidget(summary_);
  vertical_layout->addWidget(entries_, 1);
  vertical_layout->addWidget(warnings_, 1);
  vertical_layout->addWidget(transfer_button_);
  setLayout(vertical_layout);
  ShowPendingImport();

  const auto report_options = [this] { emit CsvOptionsEdited(ReadOptions()); };
  connect(locale_.data(), &QComboBox::activated, this, report_options);
  connect(title_from_file_name_.data(), &QCheckBox::toggled, this,
          report_options);
  connect(import_button, &QPushButton::clicked, this,
          &CsvPanel::ImportRequested);
  connect(export_button, &QPushButton::clicked, this,
          &CsvPanel::ExportRequested);
  connect(transfer_button_.data(), &QPushButton::clicked, this,
          &CsvPanel::TransferRequested);
}

void CsvPanel::ReceivePendingImport(
    const std::optional<PendingCsvImport>& pending) {
  pending_ = pending;
  ShowPendingImport();
}

void CsvPanel::ReceiveLocaleConfig(const LocaleConfig& /*locale_config*/) {
  locale_->setItemText(
      0, QString::fromStdString(ProjectLocaleLabel(locale_formatter_)));
  ShowPendingImport();
}

CsvOptions CsvPanel::ReadOptions() const {
  CsvOptions options;
  options.SetLocaleName(locale_->ChosenLocale());
  options.SetTitleFromFileName(title_from_file_name_->isChecked());
  return options;
}

void CsvPanel::ShowPendingImport() {
  const CsvDateEntries content =
      pending_ ? pending_->content : CsvDateEntries{};
  ShowEntries(content);
  ShowWarnings(content);
  transfer_button_->setEnabled(!content.entries.empty());
  if (!pending_) {
    summary_->setText("No file waits for its transfer.");
    return;
  }
  summary_->setText(
      QFileInfo(QString::fromStdString(pending_->file_path)).fileName() + ": " +
      Counted(content.entries.size(), "entry", "entries") + ", " +
      Counted(content.warnings.size(), "warning", "warnings") +
      (content.entries.empty() ? ". There is nothing to transfer."
                               : ". Not yet in the project."));
}

void CsvPanel::ShowEntries(const CsvDateEntries& content) {
  entries_->setRowCount(static_cast<int>(content.entries.size()));
  int row = 0;
  for (const auto& entry : content.entries) {
    const DatePeriod& period = entry.GetDateInterval();
    // With the month's name, because digits alone would not show that a wrong
    // locale swapped the day and the month.
    SetCell(*entries_, row, 0,
            locale_formatter_.FormatWithMonthName(period.Begin()));
    SetCell(*entries_, row, 1,
            locale_formatter_.FormatWithMonthName(period.Last()));
    ++row;
  }
  entries_->resizeColumnToContents(0);
}

void CsvPanel::ShowWarnings(const CsvDateEntries& content) {
  warnings_->setRowCount(static_cast<int>(content.warnings.size()));
  int row = 0;
  for (const CsvWarning& warning : content.warnings) {
    SetCell(*warnings_, row, 0, std::to_string(warning.row));
    SetCell(*warnings_, row, 1, warning.text);
    ++row;
  }
  warnings_->resizeColumnToContents(0);
  warnings_->resizeRowsToContents();
}
