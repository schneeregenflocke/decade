#ifndef LOCALE_CONFIG_HPP
#define LOCALE_CONFIG_HPP

#include <string>

// The locale the project spells its dates and numbers in.
class LocaleConfig {
 public:
  // An ICU locale name such as "de_CH"; empty follows the desktop.
  [[nodiscard]] const std::string& Name() const;
  void SetName(std::string value);

  friend bool operator==(const LocaleConfig&, const LocaleConfig&) = default;

 private:
  std::string name_;
};

#endif  // LOCALE_CONFIG_HPP
