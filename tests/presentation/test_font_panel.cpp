#include <gtest/gtest.h>

#include <QtCore/QObject>
#include <QtGui/QFont>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>

#include "domain/font_config.hpp"
#include "presentation/font_panel.hpp"

namespace {

FontConfig BoldItalic() {
  FontConfig font_config;
  font_config.SetFamily("Nimbus Roman");
  font_config.SetStyleName("Bold Italic");
  font_config.SetWeight(700);
  font_config.SetSlant(FontSlant::kItalic);
  font_config.SetSizePoints(12.5F);
  return font_config;
}

}  // namespace

TEST(FontPanelTest, AFontSurvivesTheWayThroughTheDialogue) {
  EXPECT_EQ(FontConfigFrom(QFontFrom(BoldItalic())), BoldItalic());
}

TEST(FontPanelTest, AFontSizedInPixelsHasASizeInPoints) {
  QFont font;
  font.setPixelSize(20);

  EXPECT_GT(FontConfigFrom(font).SizePoints(), 0.0F);
}

TEST(FontPanelTest, TheButtonShowsAReceivedFontQuietly) {
  FontPanel panel(nullptr);
  int edits = 0;
  QObject::connect(&panel, &FontPanel::FontConfigEdited,
                   [&edits](const FontConfig&) { ++edits; });

  panel.ReceiveFontConfig(BoldItalic());

  EXPECT_EQ(edits, 0);

  const auto* button = panel.findChild<QPushButton*>();
  ASSERT_NE(button, nullptr);
  EXPECT_EQ(button->text(), "Nimbus Roman Bold Italic 12.5");
}

TEST(FontPanelTest, ANoteNamesTheFontDrawnInsteadOfAMissingOne) {
  FontPanel panel(nullptr);
  const auto* note = panel.findChild<QLabel*>();
  ASSERT_NE(note, nullptr);

  panel.SetDrawnFamilySource([](const FontConfig&) { return "Nimbus Sans"; });
  panel.ReceiveFontConfig(BoldItalic());
  EXPECT_FALSE(note->isHidden());
  EXPECT_EQ(note->text(), "The calendar draws with Nimbus Sans.");

  panel.SetDrawnFamilySource(
      [](const FontConfig& font_config) { return font_config.Family(); });
  panel.ReceiveFontConfig(BoldItalic());
  EXPECT_TRUE(note->isHidden());
}
