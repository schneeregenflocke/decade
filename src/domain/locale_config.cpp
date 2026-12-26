#include "locale_config.hpp"

#include <string>
#include <utility>

const std::string& LocaleConfig::Name() const { return name_; }

void LocaleConfig::SetName(std::string value) { name_ = std::move(value); }
