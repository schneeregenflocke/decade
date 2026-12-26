#include "locale_services.hpp"

#include <exception>
#include <iostream>
#include <locale>
#include <string>
#include <utility>

#include "../domain/locale_format.hpp"

namespace application {

LocaleServices::LocaleServices(std::string locale_name)
    : locale_name_(std::move(locale_name)), locale_formatter_(locale_name_) {
  Initialize();
}

LocaleFormatter& LocaleServices::locale_formatter() {
  return locale_formatter_;
}

const LocaleFormatter& LocaleServices::locale_formatter() const {
  return locale_formatter_;
}

const std::string& LocaleServices::locale_name() const { return locale_name_; }

void LocaleServices::Initialize() {
  try {
    const std::locale global_locale = locale_name_.empty()
                                          ? std::locale("")
                                          : std::locale(locale_name_.c_str());
    std::locale::global(global_locale);
  } catch (const std::exception& exception) {
    std::cerr << "failed to initialize global std locale: " << exception.what()
              << '\n';
    throw;
  }
}

}  // namespace application
