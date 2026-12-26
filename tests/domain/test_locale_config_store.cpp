#include <gtest/gtest.h>

#include <QtCore/QObject>
#include <string>
#include <vector>

#include "domain/locale_config.hpp"
#include "domain/locale_config_store.hpp"
#include "domain/locale_format.hpp"
#include "domain/state_topics.hpp"

namespace {

LocaleConfig Named(const std::string& name) {
  LocaleConfig config;
  config.SetName(name);
  return config;
}

}  // namespace

TEST(LocaleConfigStoreTest, TheFormatterSpeaksTheLocaleBeforeAnyoneHearsOfIt) {
  domain::LocaleConfigTopic topic;
  LocaleFormatter formatter("de_CH");
  LocaleConfigStore store(topic, formatter);
  std::vector<std::string> in_force;
  QObject::connect(
      &topic, &domain::LocaleConfigTopic::Published,
      [&](const LocaleConfig&) { in_force.push_back(formatter.LocaleName()); });

  store.ReceiveLocaleConfig(Named("fr_CH"));
  store.ReceiveLocaleConfig(Named(""));

  EXPECT_EQ(in_force, (std::vector<std::string>{"fr_CH", "de_CH"}));
  EXPECT_EQ(store.Get(), LocaleConfig());
}
