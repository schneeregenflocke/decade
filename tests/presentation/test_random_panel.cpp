#include <gtest/gtest.h>

#include <QtCore/QDate>
#include <QtCore/QLocale>
#include <QtCore/QObject>
#include <QtCore/Qt>
#include <QtTest/QTest>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QDateEdit>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QPushButton>
#include <optional>

#include "domain/date.hpp"
#include "domain/date_period.hpp"
#include "domain/random_date_entries.hpp"
#include "presentation/random_panel.hpp"

TEST(RandomPanelTest, TheButtonAsksForWhatTheFieldsHold) {
  RandomPanel panel(nullptr);
  std::optional<RandomEntriesRequest> request;
  QObject::connect(
      &panel, &RandomPanel::RandomEntriesRequested,
      [&request](const RandomEntriesRequest& sent) { request = sent; });
  panel.show();
  const auto days = panel.findChildren<QDateEdit*>();
  ASSERT_EQ(days.size(), 2);
  days[0]->setDate(QDate(2030, 3, 1));
  days[1]->setDate(QDate(2030, 3, 31));
  panel.findChild<QDoubleSpinBox*>()->setValue(0.25);
  panel.findChild<QCheckBox*>()->setChecked(false);

  QTest::mouseClick(panel.findChild<QPushButton*>(), Qt::LeftButton);

  ASSERT_TRUE(request.has_value());
  EXPECT_EQ(request->window,
            DatePeriod(Date::FromYmd(2030, 3, 1), Date::FromYmd(2030, 4, 1)));
  EXPECT_DOUBLE_EQ(request->probability, 0.25);
  EXPECT_FALSE(request->replaces_entries);
}

TEST(RandomPanelTest, StartsWithTwoYearsThatReplaceTheEntries) {
  const RandomPanel panel(nullptr);
  const auto days = panel.findChildren<QDateEdit*>();
  ASSERT_EQ(days.size(), 2);
  const int year = QDate::currentDate().year();

  EXPECT_EQ(days[0]->date(), QDate(year - 1, 1, 1));
  EXPECT_EQ(days[1]->date(), QDate(year, 12, 31));
  EXPECT_TRUE(panel.findChild<QCheckBox*>()->isChecked());
}

TEST(RandomPanelTest, TheDaysNameTheirCentury) {
  const RandomPanel panel(nullptr);
  for (auto* day : panel.findChildren<QDateEdit*>()) {
    day->setDate(QDate(1850, 1, 1));
    EXPECT_TRUE(day->text().contains("1850")) << day->text().toStdString();
  }
}

TEST(RandomPanelTest, TheLastDayNeverPrecedesTheFirst) {
  const RandomPanel panel(nullptr);
  const auto days = panel.findChildren<QDateEdit*>();
  ASSERT_EQ(days.size(), 2);
  days[1]->setDate(QDate(2030, 1, 1));

  days[0]->setDate(QDate(2040, 1, 1));

  EXPECT_EQ(days[1]->date(), QDate(2040, 1, 1));
}

TEST(RandomPanelTest, TheDaysFollowTheLocale) {
  RandomPanel panel(nullptr);
  auto* day = panel.findChild<QDateEdit*>();
  day->setDate(QDate(2030, 6, 10));

  panel.setLocale(QLocale("de_CH"));
  EXPECT_EQ(day->text(), "10.06.2030");
  panel.setLocale(QLocale("en_US"));
  EXPECT_EQ(day->text(), "6/10/2030");
}
