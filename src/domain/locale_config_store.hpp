#ifndef LOCALE_CONFIG_STORE_HPP
#define LOCALE_CONFIG_STORE_HPP

#include "locale_config.hpp"
#include "locale_format.hpp"
#include "state_topics.hpp"

// Owns a LocaleConfig value and publishes it on the injected topic. The
// formatter everyone shares speaks the new locale before the topic tells of
// it, so no consumer depends on being told after another.
class LocaleConfigStore {
 public:
  LocaleConfigStore(domain::LocaleConfigTopic& topic,
                    LocaleFormatter& locale_formatter);
  ~LocaleConfigStore() = default;
  LocaleConfigStore(const LocaleConfigStore&) = delete;
  LocaleConfigStore& operator=(const LocaleConfigStore&) = delete;
  LocaleConfigStore(LocaleConfigStore&&) = delete;
  LocaleConfigStore& operator=(LocaleConfigStore&&) = delete;

  void ReceiveLocaleConfig(const LocaleConfig& incoming_locale_config);

  void SendLocaleConfig();

  [[nodiscard]] const LocaleConfig& Get() const;

 private:
  LocaleConfig locale_config_;
  domain::LocaleConfigTopic& topic_;
  LocaleFormatter& locale_formatter_;
  bool emitting_{false};
};

#endif  // LOCALE_CONFIG_STORE_HPP
