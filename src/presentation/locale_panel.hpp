#ifndef LOCALE_PANEL_HPP
#define LOCALE_PANEL_HPP

#include <QtCore/QPointer>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QWidget>

#include "../domain/locale_config.hpp"
#include "../domain/locale_format.hpp"

// The locale of the project, and a sample of how it writes dates and numbers.
class LocaleSetupPanel : public QWidget {
  Q_OBJECT

 public:
  LocaleSetupPanel(QWidget* parent, const LocaleFormatter& locale_formatter);

  void ReceiveLocaleConfig(const LocaleConfig& locale_config);

 signals:
  void LocaleConfigEdited(const LocaleConfig& locale_config);

 private:
  void ShowSamples();

  const LocaleFormatter& locale_formatter_;
  // Each entry carries the locale's name as its data.
  QPointer<QComboBox> locale_;
  QPointer<QLabel> date_;
  QPointer<QLabel> months_;
  QPointer<QLabel> years_;
  QPointer<QLabel> percentage_;
};

#endif  // LOCALE_PANEL_HPP
