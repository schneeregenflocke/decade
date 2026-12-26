#include "locale_config_store.hpp"

#include "detail/reentry_guard.hpp"
#include "locale_config.hpp"
#include "locale_format.hpp"
#include "state_topics.hpp"

LocaleConfigStore::LocaleConfigStore(domain::LocaleConfigTopic& topic,
                                     LocaleFormatter& locale_formatter)
    : topic_(topic), locale_formatter_(locale_formatter) {}

void LocaleConfigStore::ReceiveLocaleConfig(
    const LocaleConfig& incoming_locale_config) {
  if (emitting_) {
    return;
  }
  const domain::detail::ScopedReentryFlag guard(emitting_);
  locale_formatter_.UseLocale(incoming_locale_config.Name());
  locale_config_ = incoming_locale_config;
  topic_.Publish(locale_config_);
}

void LocaleConfigStore::SendLocaleConfig() { topic_.Publish(locale_config_); }

const LocaleConfig& LocaleConfigStore::Get() const { return locale_config_; }
