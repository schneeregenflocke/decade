#include <gtest/gtest.h>

#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QTimer>
#include <QtCore/Qt>
#include <QtPrintSupport/QPageSetupDialog>
#include <QtTest/QTest>
#include <QtWidgets/QApplication>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QRadioButton>
#include <QtWidgets/QWidget>
#include <array>
#include <functional>
#include <vector>

#include "domain/page_setup_config.hpp"
#include "presentation/page_panel.hpp"

namespace {

constexpr int kPortrait = 0;
constexpr int kLandscape = 1;
constexpr std::array<float, 4> kMargins{10.0F, 11.0F, 12.0F, 13.0F};

PageSetupConfig MakePageSetup(const std::array<float, 2>& size,
                              int orientation) {
  PageSetupConfig page_setup;
  page_setup.SetSize(size);
  page_setup.SetMargins(kMargins);
  page_setup.SetOrientation(orientation);
  return page_setup;
}

QDoubleSpinBox* SizeField(const PageSetupPanel& panel, const QString& label) {
  const auto* form = panel.findChild<QFormLayout*>();
  for (int row = 0; row < form->rowCount(); ++row) {
    auto* field = qobject_cast<QDoubleSpinBox*>(
        form->itemAt(row, QFormLayout::FieldRole)->widget());
    if (form->labelForField(field)->property("text").toString() == label) {
      return field;
    }
  }
  return nullptr;
}

void TypeInto(QDoubleSpinBox& field, const QString& text) {
  field.selectAll();
  QTest::keyClicks(&field, text);
}

// The panel beside every page setup it sent.
class PageSetupPanelTest : public testing::Test {
 protected:
  PageSetupPanelTest() {
    QObject::connect(&panel_, &PageSetupPanel::PageSetupEdited, &panel_,
                     [this](const PageSetupConfig& page_setup) {
                       sent_.push_back(page_setup);
                     });
  }

  PageSetupPanel& panel() { return panel_; }
  [[nodiscard]] const std::vector<PageSetupConfig>& sent() const {
    return sent_;
  }

  // Opens the page setup dialogue, makes the edit in it and confirms.
  void ConfirmPageSetupDialog(
      const std::function<void(QPageSetupDialog&)>& edit =
          [](QPageSetupDialog&) {}) {
    QTimer::singleShot(0, &panel_, [&edit] {
      auto* dialog =
          qobject_cast<QPageSetupDialog*>(QApplication::activeModalWidget());
      ASSERT_NE(dialog, nullptr);
      edit(*dialog);
      dialog->accept();
    });
    panel_.findChild<QPushButton*>()->click();
  }

 private:
  PageSetupPanel panel_{nullptr};
  std::vector<PageSetupConfig> sent_;
};

}  // namespace

TEST_F(PageSetupPanelTest, StartsWithALandscapeA4Page) {
  panel().SendDefaultValues();

  ASSERT_EQ(sent().size(), 1U);
  EXPECT_EQ(sent().back().Size(), (std::array<float, 2>{297.0F, 210.0F}));
  EXPECT_EQ(sent().back().Margins(),
            (std::array<float, 4>{15.0F, 15.0F, 15.0F, 15.0F}));
  EXPECT_EQ(sent().back().Orientation(), kLandscape);
  EXPECT_EQ(SizeField(panel(), "Width")->value(), 297.0);
  EXPECT_EQ(SizeField(panel(), "Height")->value(), 210.0);
}

TEST_F(PageSetupPanelTest, ShowsAReceivedPageWithoutSendingIt) {
  panel().ReceivePageSetup(MakePageSetup({420.0F, 594.0F}, kPortrait));

  EXPECT_EQ(SizeField(panel(), "Width")->value(), 420.0);
  EXPECT_EQ(SizeField(panel(), "Height")->value(), 594.0);
  EXPECT_TRUE(sent().empty());
}

TEST_F(PageSetupPanelTest, AnEditedWidthLeavesTheRestOfThePageAlone) {
  panel().ReceivePageSetup(MakePageSetup({420.0F, 594.0F}, kPortrait));

  SizeField(panel(), "Width")->setValue(500.0);

  ASSERT_EQ(sent().size(), 1U);
  EXPECT_EQ(sent().back().Size(), (std::array<float, 2>{500.0F, 594.0F}));
  EXPECT_EQ(sent().back().Margins(), kMargins);
  EXPECT_EQ(sent().back().Orientation(), kPortrait);
}

TEST_F(PageSetupPanelTest, TheDialogueKeepsAPageItWasShown) {
  const PageSetupConfig shown = MakePageSetup({594.0F, 420.0F}, kLandscape);
  panel().ReceivePageSetup(shown);

  ConfirmPageSetupDialog();

  ASSERT_EQ(sent().size(), 1U);
  EXPECT_EQ(sent().back().Size(), shown.Size());
  EXPECT_EQ(sent().back().Margins(), shown.Margins());
  EXPECT_EQ(sent().back().Orientation(), shown.Orientation());
}

TEST_F(PageSetupPanelTest, ASizeCloseToAStandardPaperStaysAsReceived) {
  const PageSetupConfig shown = MakePageSetup({297.0F, 211.0F}, kLandscape);

  panel().ReceivePageSetup(shown);
  EXPECT_EQ(SizeField(panel(), "Height")->value(), 211.0);

  panel().SendPageSetup();
  EXPECT_EQ(sent().back().Size(), shown.Size());
}

TEST_F(PageSetupPanelTest, ASizeCloseToAStandardPaperStaysAsTyped) {
  auto* height = SizeField(panel(), "Height");

  TypeInto(*height, "209.8");

  EXPECT_EQ(height->text(), "209.8");
  EXPECT_EQ(sent().back().Size(), (std::array<float, 2>{297.0F, 209.8F}));
}

TEST_F(PageSetupPanelTest, TypingASizeKeepsTheMargins) {
  // The first digit is a page narrower than its margins.
  TypeInto(*SizeField(panel(), "Width"), "300");

  EXPECT_EQ(sent().back().Size(), (std::array<float, 2>{300.0F, 210.0F}));
  EXPECT_EQ(sent().back().Margins(),
            (std::array<float, 4>{15.0F, 15.0F, 15.0F, 15.0F}));
}

TEST_F(PageSetupPanelTest, TheDialogueKeepsASizeCloseToAStandardPaper) {
  const PageSetupConfig shown = MakePageSetup({297.0F, 209.8F}, kLandscape);
  panel().ReceivePageSetup(shown);

  ConfirmPageSetupDialog();

  ASSERT_EQ(sent().size(), 1U);
  EXPECT_EQ(sent().back().Size(), shown.Size());
}

TEST_F(PageSetupPanelTest, TheDialogueNamesAStandardPaper) {
  panel().ReceivePageSetup(MakePageSetup({420.0F, 297.0F}, kLandscape));

  ConfirmPageSetupDialog([](const QPageSetupDialog& dialog) {
    EXPECT_EQ(dialog.findChild<QComboBox*>("pageSizeCombo")->currentText(),
              "A3");
  });
}

TEST_F(PageSetupPanelTest, TurningThePageInTheDialogueSwapsItsSides) {
  panel().ReceivePageSetup(MakePageSetup({297.0F, 209.8F}, kLandscape));

  ConfirmPageSetupDialog([](const QPageSetupDialog& dialog) {
    dialog.findChild<QRadioButton*>("portrait")->click();
  });

  EXPECT_EQ(sent().back().Size(), (std::array<float, 2>{209.8F, 297.0F}));
  EXPECT_EQ(sent().back().Orientation(), kPortrait);
}

TEST_F(PageSetupPanelTest, TheDialogueSetsAnotherPaper) {
  ConfirmPageSetupDialog([](const QPageSetupDialog& dialog) {
    auto* papers = dialog.findChild<QComboBox*>("pageSizeCombo");
    papers->setCurrentIndex(papers->findText("A3"));
  });

  EXPECT_EQ(sent().back().Size(), (std::array<float, 2>{420.0F, 297.0F}));
  EXPECT_EQ(sent().back().Orientation(), kLandscape);
}
