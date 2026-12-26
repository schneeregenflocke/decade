#include <gtest/gtest.h>

#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/Qt>
#include <QtTest/QTest>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QTableWidget>
#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#include "domain/csv_import.hpp"
#include "domain/csv_options.hpp"
#include "domain/date.hpp"
#include "domain/date_entry.hpp"
#include "domain/date_period.hpp"
#include "domain/locale_config.hpp"
#include "domain/locale_format.hpp"
#include "presentation/csv_panel.hpp"

namespace {

class CsvPanelTest : public testing::Test {
 protected:
  CsvPanelTest() { panel_.show(); }

  static PendingCsvImport OneEntryAndOneWarning() {
    DateEntry entry;
    entry.SetDateInterval(
        DatePeriod(Date::FromYmd(2030, 6, 10), Date::FromYmd(2030, 6, 22)));
    return {
        .file_path = "/tables/trips.csv",
        .content = {.entries = {entry},
                    .warnings = {{.row = 3, .text = "Left out: no date."}}},
    };
  }

  QPushButton* Button(const QString& label) {
    for (auto* button : panel_.findChildren<QPushButton*>()) {
      if (button->text() == label) {
        return button;
      }
    }
    return nullptr;
  }

  QTableWidget* Table(const QString& first_column) {
    for (auto* table : panel_.findChildren<QTableWidget*>()) {
      if (table->horizontalHeaderItem(0)->text() == first_column) {
        return table;
      }
    }
    return nullptr;
  }

  bool Shows(const QString& text) {
    return std::ranges::any_of(
        panel_.findChildren<QLabel*>(),
        [&text](const QLabel* label) { return label->text() == text; });
  }

  LocaleFormatter& formatter() { return formatter_; }
  CsvPanel& panel() { return panel_; }

 private:
  LocaleFormatter formatter_{"de_CH"};
  CsvPanel panel_{nullptr, formatter_};
};

}  // namespace

TEST_F(CsvPanelTest, AnEditReportsAllOptions) {
  std::vector<CsvOptions> reported;
  QObject::connect(
      &panel(), &CsvPanel::CsvOptionsEdited,
      [&reported](const CsvOptions& options) { reported.push_back(options); });
  auto* title_option = panel().findChild<QCheckBox*>();
  ASSERT_TRUE(title_option->isChecked());

  QTest::keyClick(title_option, Qt::Key_Space);
  QTest::keyClicks(panel().findChild<QComboBox*>(), "Swedish");

  ASSERT_GE(reported.size(), 2U);
  EXPECT_EQ(reported.front().LocaleName(), "");
  EXPECT_FALSE(reported.front().TitleFromFileName());
  EXPECT_EQ(reported.back().LocaleName(), "sv");
  EXPECT_FALSE(reported.back().TitleFromFileName());
}

TEST_F(CsvPanelTest, ShowsWhatWaitsAndOffersItsTransfer) {
  int requested = 0;
  QObject::connect(&panel(), &CsvPanel::TransferRequested,
                   [&requested] { ++requested; });
  EXPECT_FALSE(Button("Transfer to Entries…")->isEnabled());

  panel().ReceivePendingImport(OneEntryAndOneWarning());

  EXPECT_TRUE(Shows("trips.csv: 1 entry, 1 warning. Not yet in the project."));
  const auto* entries = Table("From Date");
  ASSERT_EQ(entries->rowCount(), 1);
  EXPECT_EQ(entries->item(0, 0)->text(), "10. Juni 2030");
  EXPECT_EQ(entries->item(0, 1)->text(), "21. Juni 2030");
  const auto* warnings = Table("Row");
  ASSERT_EQ(warnings->rowCount(), 1);
  EXPECT_EQ(warnings->item(0, 0)->text(), "3");
  EXPECT_EQ(warnings->item(0, 1)->text(), "Left out: no date.");
  QTest::mouseClick(Button("Transfer to Entries…"), Qt::LeftButton);
  EXPECT_EQ(requested, 1);

  panel().ReceivePendingImport(std::nullopt);

  EXPECT_FALSE(Button("Transfer to Entries…")->isEnabled());
  EXPECT_EQ(entries->rowCount(), 0);
  EXPECT_EQ(warnings->rowCount(), 0);
}

TEST_F(CsvPanelTest, AFileWithoutAnEntryOffersNoTransfer) {
  PendingCsvImport pending = OneEntryAndOneWarning();
  pending.content.entries.clear();

  panel().ReceivePendingImport(pending);

  EXPECT_FALSE(Button("Transfer to Entries…")->isEnabled());
  EXPECT_EQ(Table("Row")->rowCount(), 1);
}

TEST_F(CsvPanelTest, NamesTheLocaleOfTheProject) {
  const auto* locale = panel().findChild<QComboBox*>();
  EXPECT_EQ(locale->currentText(), "As the project: German (Switzerland)");
  panel().ReceivePendingImport(OneEntryAndOneWarning());
  LocaleConfig config;
  config.SetName("en_US");
  formatter().UseLocale(config.Name());

  panel().ReceiveLocaleConfig(config);

  EXPECT_EQ(locale->currentText(), "As the project: English (United States)");
  EXPECT_EQ(Table("From Date")->item(0, 0)->text(), "Jun 10, 2030");
}
