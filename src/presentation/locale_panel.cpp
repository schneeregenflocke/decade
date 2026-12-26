#include "locale_panel.hpp"

#include <QtCore/qtmetamacros.h>

#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QWidget>
#include <string>

#include "../domain/date.hpp"
#include "../domain/date_period.hpp"
#include "../domain/locale_config.hpp"
#include "../domain/locale_format.hpp"
#include "locale_choice_box.hpp"
#include "make_owned.hpp"

LocaleSetupPanel::LocaleSetupPanel(QWidget* parent,
                                   const LocaleFormatter& locale_formatter)
    : QWidget(parent), locale_formatter_(locale_formatter) {
  locale_ = MakeOwned<LocaleChoiceBox>(
      this, "System: " + LocaleLabel(locale_formatter.DefaultLocaleName()));
  locale_->setToolTip(
      "How the calendar and the tables write dates and numbers, and the CSV "
      "files unless their tab names another. The project keeps it.");

  date_ = MakeOwned<QLabel>(this);
  months_ = MakeOwned<QLabel>(this);
  months_->setWordWrap(true);
  years_ = MakeOwned<QLabel>(this);
  percentage_ = MakeOwned<QLabel>(this);

  auto* form = MakeOwned<QFormLayout>();
  form->addRow("Locale", locale_.data());
  form->addRow("Date", date_.data());
  form->addRow("Months", months_.data());
  form->addRow("Years", years_.data());
  form->addRow("Percentage", percentage_.data());
  setLayout(form);
  ShowSamples();

  connect(locale_.data(), &QComboBox::activated, this, [this] {
    LocaleConfig config;
    config.SetName(locale_->ChosenLocale());
    emit LocaleConfigEdited(config);
  });
}

void LocaleSetupPanel::ReceiveLocaleConfig(const LocaleConfig& locale_config) {
  locale_->ShowLocale(locale_config.Name());
  ShowSamples();
}

void LocaleSetupPanel::ShowSamples() {
  constexpr double kSampleRatio = 0.419;
  constexpr int kFirstYear = 2020;
  constexpr int kLastYear = 2024;
  constexpr int kDecember = 12;
  constexpr int kLastOfDecember = 31;
  const Date last_day = Date::FromYmd(kLastYear, kDecember, kLastOfDecember);
  date_->setText(QString::fromStdString(locale_formatter_.Format(last_day)));
  QStringList months;
  for (const std::string& month : locale_formatter_.MonthNames()) {
    months.append(QString::fromStdString(month));
  }
  months_->setText(months.join(" · "));
  years_->setText(QString::fromStdString(locale_formatter_.FormatYears(
      PeriodFromInclusiveDates(Date::FromYmd(kFirstYear, 1, 1), last_day))));
  percentage_->setText(
      QString::fromStdString(locale_formatter_.FormatPercent(kSampleRatio)));
}
