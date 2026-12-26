#include "desktop_locale.hpp"

#include <unicode/locid.h>

#include <cstddef>
#include <locale>
#include <stdexcept>
#include <string>
#include <string_view>

namespace application {

namespace {

// A desktop that mixes locales names them all:
// "LC_CTYPE=en_US.UTF-8;LC_NUMERIC=…;LC_TIME=de_CH.UTF-8;…".
std::string TimeLocaleName(const std::string& name) {
  constexpr std::string_view kTimeCategory = "LC_TIME=";
  const std::size_t category = name.find(kTimeCategory);
  if (category == std::string::npos) {
    return name;
  }
  const std::size_t begin = category + kTimeCategory.size();
  return name.substr(begin, name.find(';', begin) - begin);
}

}  // namespace

std::string DesktopLocaleName() {
  std::string name;
  try {
    name = TimeLocaleName(std::locale("").name());
  } catch (const std::runtime_error&) {
    // The C library lacks the data of a locale, while ICU brings its own.
    return icu::Locale::getDefault().getBaseName();
  }
  const std::string without_encoding = name.substr(0, name.find('.'));
  if (without_encoding == "C" || without_encoding == "POSIX") {
    return "en_US_POSIX";
  }
  return icu::Locale::createCanonical(name.c_str()).getBaseName();
}

}  // namespace application
