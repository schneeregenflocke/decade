#include "locale_choice_box.hpp"

#include <QtCore/QString>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QWidget>
#include <string>

#include "../domain/locale_format.hpp"

LocaleChoiceBox::LocaleChoiceBox(QWidget* parent,
                                 const std::string& fallback_label)
    : QComboBox(parent) {
  constexpr int kShortestContents = 20;

  // The longest of the names would otherwise set the width of all tabs.
  setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
  setMinimumContentsLength(kShortestContents);
  addItem(QString::fromStdString(fallback_label), QString());
  for (const LocaleChoice& choice : AvailableLocales()) {
    addItem(QString::fromStdString(choice.label),
            QString::fromStdString(choice.name));
  }
}

std::string LocaleChoiceBox::ChosenLocale() const {
  return currentData().toString().toStdString();
}

void LocaleChoiceBox::ShowLocale(const std::string& locale_name) {
  setCurrentIndex(findData(QString::fromStdString(locale_name)));
}
