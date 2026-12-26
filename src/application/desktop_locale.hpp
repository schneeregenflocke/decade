#ifndef DESKTOP_LOCALE_HPP
#define DESKTOP_LOCALE_HPP

#include <string>

namespace application {

// The ICU name of the locale the desktop writes dates in. It speaks for the
// numbers too: where the desktop mixes several locales, the program follows
// this one alone.
[[nodiscard]] std::string DesktopLocaleName();

}  // namespace application

#endif  // DESKTOP_LOCALE_HPP
