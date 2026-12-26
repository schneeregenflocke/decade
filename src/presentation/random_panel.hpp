#ifndef RANDOM_PANEL_HPP
#define RANDOM_PANEL_HPP

#include <QtCore/QEvent>
#include <QtCore/QPointer>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QDateEdit>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QWidget>

#include "../domain/random_date_entries.hpp"

// Asks for random entries. The user picks the window by its first and last
// day, both inclusive; the request carries it half-open.
class RandomPanel : public QWidget {
  Q_OBJECT

 public:
  explicit RandomPanel(QWidget* parent);

 signals:
  void RandomEntriesRequested(const RandomEntriesRequest& request);

 protected:
  void changeEvent(QEvent* event) override;

 private:
  void ShowDaysInLocale();

  [[nodiscard]] RandomEntriesRequest ReadRequest() const;

  void ShowMeanLength();

  QPointer<QDateEdit> first_day_;
  QPointer<QDateEdit> last_day_;
  QPointer<QDoubleSpinBox> probability_;
  QPointer<QLabel> mean_length_;
  QPointer<QCheckBox> replaces_entries_;
};

#endif  // RANDOM_PANEL_HPP
