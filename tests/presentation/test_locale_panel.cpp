#include <gtest/gtest.h>

#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/Qt>
#include <QtTest/QTest>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLabel>
#include <algorithm>
#include <optional>
#include <string>

#include "domain/locale_config.hpp"
#include "domain/locale_format.hpp"
#include "presentation/locale_panel.hpp"

namespace {

bool Shows(const LocaleSetupPanel& panel, const QString& text) {
  return std::ranges::any_of(
      panel.findChildren<QLabel*>(),
      [&text](const QLabel* label) { return label->text() == text; });
}

}  // namespace

TEST(LocalePanelTest, TypingANameChoosesTheLocale) {
  const LocaleFormatter formatter("de_CH");
  LocaleSetupPanel panel(nullptr, formatter);
  std::optional<std::string> chosen;
  QObject::connect(
      &panel, &LocaleSetupPanel::LocaleConfigEdited,
      [&chosen](const LocaleConfig& config) { chosen = config.Name(); });
  panel.show();

  QTest::keyClicks(panel.findChild<QComboBox*>(), "Swedish");

  EXPECT_EQ(chosen, "sv");
}

TEST(LocalePanelTest, ShowsTheLocaleItReceivesWithoutSendingItBack) {
  LocaleFormatter formatter("de_CH");
  LocaleSetupPanel panel(nullptr, formatter);
  bool sent = false;
  QObject::connect(&panel, &LocaleSetupPanel::LocaleConfigEdited,
                   [&sent](const LocaleConfig&) { sent = true; });
  EXPECT_TRUE(Shows(panel, "31.12.2024"));
  LocaleConfig config;
  config.SetName("en_US");
  formatter.UseLocale(config.Name());

  panel.ReceiveLocaleConfig(config);

  EXPECT_EQ(panel.findChild<QComboBox*>()->currentText(),
            "English (United States)");
  EXPECT_TRUE(Shows(panel, "12/31/2024"));
  EXPECT_FALSE(sent);
}
