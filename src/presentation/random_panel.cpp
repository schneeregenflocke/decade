#include "random_panel.hpp"

#include <QtCore/qtmetamacros.h>

#include <QtCore/QDate>
#include <QtCore/QEvent>
#include <QtCore/QLocale>
#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QDateEdit>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>

#include "../domain/date.hpp"
#include "../domain/date_period.hpp"
#include "../domain/random_date_entries.hpp"
#include "make_owned.hpp"

namespace {

constexpr int kDecember = 12;
constexpr int kLastOfDecember = 31;

QDateEdit* DayField(const QDate& day, QWidget* parent) {
  auto* field = MakeOwned<QDateEdit>(parent);
  field->setDateRange(QDate(Date::kMinYear, 1, 1),
                      QDate(Date::kMaxYear, kDecember, kLastOfDecember));
  field->setCalendarPopup(true);
  // A year typed digit by digit passes through years nobody meant.
  field->setKeyboardTracking(false);
  field->setDate(day);
  return field;
}

Date FromQDate(const QDate& day) {
  return Date::FromYmd(day.year(), day.month(), day.day());
}

}  // namespace

RandomPanel::RandomPanel(QWidget* parent) : QWidget(parent) {
  constexpr int kProbabilityDecimals = 3;
  constexpr double kProbabilityStep = 0.01;
  const RandomEntriesRequest defaults;
  const int year = QDate::currentDate().year();

  // Two years, so that the page shows more than one row at once.
  first_day_ = DayField(QDate(year - 1, 1, 1), this);
  last_day_ = DayField(QDate(year, kDecember, kLastOfDecember), this);
  last_day_->setMinimumDate(first_day_->date());
  ShowDaysInLocale();

  probability_ = MakeOwned<QDoubleSpinBox>(this);
  probability_->setDecimals(kProbabilityDecimals);
  probability_->setSingleStep(kProbabilityStep);
  probability_->setRange(RandomEntriesRequest::kMinProbability,
                         RandomEntriesRequest::kMaxProbability);
  probability_->setValue(defaults.probability);
  probability_->setToolTip(
      "Parameter p of the geometric distribution: the chance, day by day, that "
      "an entry or a gap ends. A smaller p makes both longer.");
  mean_length_ = MakeOwned<QLabel>(this);

  replaces_entries_ = MakeOwned<QCheckBox>(this);
  replaces_entries_->setChecked(defaults.replaces_entries);

  auto* create_button = MakeOwned<QPushButton>("Create Entries", this);

  auto* form = MakeOwned<QFormLayout>();
  form->addRow("First day", first_day_.data());
  form->addRow("Last day", last_day_.data());
  form->addRow("Probability p", probability_.data());
  form->addRow("Mean duration and gap", mean_length_.data());
  form->addRow("Replace existing entries", replaces_entries_.data());

  auto* vertical_layout = MakeOwned<QVBoxLayout>();
  vertical_layout->addLayout(form);
  vertical_layout->addWidget(create_button);
  vertical_layout->addStretch(1);
  setLayout(vertical_layout);

  // A last day before the first one moves along with it.
  connect(first_day_.data(), &QDateEdit::dateChanged, last_day_.data(),
          [this](QDate day) { last_day_->setMinimumDate(day); });
  connect(probability_.data(), &QDoubleSpinBox::valueChanged, this,
          [this](double) { ShowMeanLength(); });
  connect(create_button, &QPushButton::clicked, this,
          [this] { emit RandomEntriesRequested(ReadRequest()); });
  ShowMeanLength();
}

void RandomPanel::changeEvent(QEvent* event) {
  QWidget::changeEvent(event);
  if (event->type() == QEvent::LocaleChange) {
    ShowDaysInLocale();
  }
}

void RandomPanel::ShowDaysInLocale() {
  // Two digits, a short format's custom, do not tell the century.
  QString format = locale().dateFormat(QLocale::ShortFormat);
  if (!format.contains("yyyy")) {
    format.replace("yy", "yyyy");
  }
  first_day_->setDisplayFormat(format);
  last_day_->setDisplayFormat(format);
}

RandomEntriesRequest RandomPanel::ReadRequest() const {
  return {
      .window = PeriodFromInclusiveDates(FromQDate(first_day_->date()),
                                         FromQDate(last_day_->date())),
      .probability = probability_->value(),
      .replaces_entries = replaces_entries_->isChecked(),
  };
}

void RandomPanel::ShowMeanLength() {
  mean_length_->setText(
      QString("%1 days").arg(1.0 / probability_->value(), 0, 'f', 1));
}
