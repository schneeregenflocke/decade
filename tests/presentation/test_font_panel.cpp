#include <gtest/gtest.h>

#include <QtGui/QFont>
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
  const FontConfig back = FontConfigFrom(QFontFrom(BoldItalic()));

  EXPECT_EQ(back.Family(), "Nimbus Roman");
  EXPECT_EQ(back.StyleName(), "Bold Italic");
  EXPECT_EQ(back.Weight(), 700);
  EXPECT_EQ(back.Slant(), FontSlant::kItalic);
  EXPECT_EQ(back.SizePoints(), 12.5F);
}

TEST(FontPanelTest, AFontSizedInPixelsHasASizeInPoints) {
  QFont font;
  font.setPixelSize(20);

  EXPECT_GT(FontConfigFrom(font).SizePoints(), 0.0F);
}

TEST(FontPanelTest, TheButtonShowsAReceivedFont) {
  FontPanel panel(nullptr);
  panel.ReceiveFontConfig(BoldItalic());

  const auto* button = panel.findChild<QPushButton*>();
  ASSERT_NE(button, nullptr);
  EXPECT_EQ(button->text(), "Nimbus Roman 12.5");
}
