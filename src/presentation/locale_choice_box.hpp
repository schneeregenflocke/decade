#ifndef LOCALE_CHOICE_BOX_HPP
#define LOCALE_CHOICE_BOX_HPP

#include <QtWidgets/QComboBox>
#include <QtWidgets/QWidget>
#include <string>

// A combo box over every locale ICU carries. Its first entry chooses none and
// stands for a fallback, which the label names.
class LocaleChoiceBox : public QComboBox {
 public:
  LocaleChoiceBox(QWidget* parent, const std::string& fallback_label);

  // Empty for the fallback.
  [[nodiscard]] std::string ChosenLocale() const;

  void ShowLocale(const std::string& locale_name);
};

#endif  // LOCALE_CHOICE_BOX_HPP
