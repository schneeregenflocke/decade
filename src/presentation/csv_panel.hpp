#ifndef CSV_PANEL_HPP
#define CSV_PANEL_HPP

#include <QtCore/QPointer>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QWidget>

#include "../domain/csv_options.hpp"

class CsvPanel : public QWidget {
  Q_OBJECT

 public:
  explicit CsvPanel(QWidget* parent);

 signals:
  void CsvOptionsEdited(const CsvOptions& options);

 private:
  [[nodiscard]] CsvOptions ReadOptions() const;

  QPointer<QCheckBox> title_from_file_name_;
};
#endif  // CSV_PANEL_HPP
