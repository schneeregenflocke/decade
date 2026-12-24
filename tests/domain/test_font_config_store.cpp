#include <gtest/gtest.h>

#include <QtCore/QObject>
#include <string>
#include <vector>

#include "domain/font_config.hpp"
#include "domain/font_config_store.hpp"
#include "domain/state_topics.hpp"

namespace {

FontConfig FontNamed(const std::string& family) {
  FontConfig font_config;
  font_config.SetFamily(family);
  return font_config;
}

}  // namespace

TEST(FontConfigTest, TheSizeCountsInMillimetresToo) {
  FontConfig font_config;
  font_config.SetSizePoints(36.0F);

  EXPECT_FLOAT_EQ(font_config.SizeMillimetres(), 36.0F * 25.4F / 72.0F);
}

TEST(FontConfigStoreTest, StartsWithTheGivenFontAndPublishesWhatItReceives) {
  domain::FontConfigTopic topic;
  FontConfigStore store(topic, FontNamed("Lato"));
  std::vector<std::string> published;
  QObject::connect(&topic, &domain::FontConfigTopic::Published,
                   [&published](const FontConfig& font_config) {
                     published.push_back(font_config.Family());
                   });

  store.SendFontConfig();
  store.ReceiveFontConfig(FontNamed("Nimbus Roman"));

  EXPECT_EQ(published, (std::vector<std::string>{"Lato", "Nimbus Roman"}));
  EXPECT_EQ(store.Get().Family(), "Nimbus Roman");
}

TEST(FontConfigStoreTest, AnEchoWhilePublishingGetsIgnored) {
  domain::FontConfigTopic topic;
  FontConfigStore store(topic, {});
  QObject::connect(
      &topic, &domain::FontConfigTopic::Published,
      [&store](const FontConfig&) { store.ReceiveFontConfig({}); });

  store.ReceiveFontConfig(FontNamed("Lato"));

  EXPECT_EQ(store.Get().Family(), "Lato");
}
