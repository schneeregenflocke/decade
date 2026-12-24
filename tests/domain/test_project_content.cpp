#include <gtest/gtest.h>

#include <functional>
#include <vector>

#include "domain/calendar_sizing.hpp"
#include "domain/date.hpp"
#include "domain/date_category.hpp"
#include "domain/date_entry.hpp"
#include "domain/date_period.hpp"
#include "domain/project_content.hpp"

TEST(ProjectContentTest, EqualsACopy) {
  ProjectContent content;
  content.date_categories = {DateCategory("Trips")};

  const ProjectContent copy = content;

  EXPECT_EQ(copy, content);
}

TEST(ProjectContentTest, EveryPartCounts) {
  const std::vector<std::function<void(ProjectContent&)>> edits{
      [](ProjectContent& content) {
        content.date_categories.emplace_back("Trips");
      },
      [](ProjectContent& content) { content.date_entries.emplace_back(); },
      [](ProjectContent& content) {
        content.page_setup.SetMargins({1.0F, 2.0F, 3.0F, 4.0F});
      },
      [](ProjectContent& content) { content.font.SetFamily("Lato"); },
      [](ProjectContent& content) { content.title.SetTitleText("Plan"); },
      [](ProjectContent& content) { content.shapes.SyncToDateCategories(1); },
      [](ProjectContent& content) {
        content.calendar.SetYears({.first_year = 1998, .last_year = 1999});
      },
      [](ProjectContent& content) {
        content.calendar.SetShowsAnnualCoverage(false);
      },
      [](ProjectContent& content) {
        CalendarSizing sizing = content.calendar.Sizing();
        sizing.SetFixesWidth(true);
        content.calendar.SetSizing(sizing);
      },
      [](ProjectContent& content) { content.png_export.SetDpi(72); },
  };
  for (const auto& edit : edits) {
    ProjectContent content;
    edit(content);
    EXPECT_NE(content, ProjectContent{});
  }
}

TEST(ProjectContentTest, AnEntryIsItsPeriodAndItsCategory) {
  DateEntry entry;
  entry.SetDateInterval(
      DatePeriod(Date::FromYmd(2024, 1, 1), Date::FromYmd(2024, 2, 1)));
  DateEntry other = entry;
  EXPECT_EQ(other, entry);

  other.SetCategory(1);
  EXPECT_NE(other, entry);
}

// The id counts within a session alone; a category deleted and typed anew is
// the same one to a reader.
TEST(ProjectContentTest, ACategoryIsItsNameAndNumberWhateverItsId) {
  DateCategory category("Trips");
  category.SetId(1);
  DateCategory again("Trips");
  again.SetId(2);
  EXPECT_EQ(again, category);

  again.SetName("Work");
  EXPECT_NE(again, category);
}
