#include <gtest/gtest.h>

#include <fstream>
#include <iterator>
#include <optional>
#include <string>

#include "domain/date.hpp"
#include "domain/date_category.hpp"
#include "domain/date_entry.hpp"
#include "domain/date_period.hpp"
#include "domain/png_export_config.hpp"
#include "domain/project_content.hpp"
#include "infrastructure/persistence/project_io.hpp"
#include "scoped_file_size_limit.hpp"

namespace {

using persistence::ReadProject;
using persistence::WriteProject;

// A page without a size is the one default no file may hold.
ProjectContent EmptyProject() {
  ProjectContent content;
  content.page_setup.SetSize({297.0F, 210.0F});
  return content;
}

ProjectContent SeededProject() {
  ProjectContent content = EmptyProject();
  content.date_categories = {DateCategory("Seeded")};
  DateEntry entry;
  entry.SetDateInterval(
      DatePeriod(Date::FromYmd(2030, 1, 1), Date::FromYmd(2030, 1, 10)));
  content.date_entries = {entry};
  return content;
}

std::string TempFilePath(const std::string& name) {
  return testing::TempDir() + name;
}

void WriteFile(const std::string& path, const std::string& content) {
  std::ofstream stream(path, std::ios_base::trunc);
  stream << content;
}

std::string ReadFile(const std::string& path) {
  std::ifstream stream(path);
  return {std::istreambuf_iterator<char>(stream),
          std::istreambuf_iterator<char>()};
}

}  // namespace

// Regression: a broken project file must not throw an exception into the
// caller.
TEST(ProjectIoTest, CorruptFileReportsError) {
  const std::string path = TempFilePath("decade_corrupt.json");
  WriteFile(path, "this is not a project");

  EXPECT_FALSE(ReadProject(path).has_value());
}

TEST(ProjectIoTest, MissingFileReportsError) {
  EXPECT_FALSE(
      ReadProject(TempFilePath("decade_does_not_exist.json")).has_value());
}

TEST(ProjectIoTest, UnwritablePathReportsError) {
  EXPECT_TRUE(WriteProject("/nonexistent-dir/decade_out.json", SeededProject())
                  .has_value());
}

TEST(ProjectIoTest, FailedSaveKeepsThePreviousFile) {
  const std::string path = TempFilePath("decade_failed_save.json");
  ASSERT_EQ(WriteProject(path, SeededProject()), std::nullopt);
  const std::string previous = ReadFile(path);

  std::optional<std::string> error;
  {
    const ScopedFileSizeLimit limit(100);
    error = WriteProject(path, ProjectContent{});
  }

  EXPECT_TRUE(error.has_value());
  EXPECT_EQ(ReadFile(path), previous);
}

TEST(ProjectIoTest, RoundTripKeepsCategoriesAndEntries) {
  const std::string path = TempFilePath("decade_roundtrip.json");
  ASSERT_EQ(WriteProject(path, SeededProject()), std::nullopt);

  const auto content = ReadProject(path);

  ASSERT_TRUE(content.has_value()) << content.error();
  ASSERT_EQ(content->date_categories.size(), 1U);
  EXPECT_EQ(content->date_categories[0].GetName(), "Seeded");
  ASSERT_EQ(content->date_entries.size(), 1U);
  EXPECT_EQ(content->date_entries[0].GetDateInterval().Begin(),
            Date::FromYmd(2030, 1, 1));
}

TEST(ProjectIoTest, RoundTripKeepsThePngExportConfig) {
  ProjectContent source = EmptyProject();
  source.png_export.SetDpi(300);
  source.png_export.SetMsaaSamples(4);
  source.png_export.SetFilePath("out/a.png");
  const std::string path = TempFilePath("decade_png_export.json");
  ASSERT_EQ(WriteProject(path, source), std::nullopt);

  const auto content = ReadProject(path);

  ASSERT_TRUE(content.has_value()) << content.error();
  EXPECT_EQ(content->png_export.Dpi(), 300);
  EXPECT_EQ(content->png_export.MsaaSamples(), 4);
  EXPECT_EQ(content->png_export.FilePath(), "out/a.png");
}

TEST(ProjectIoTest, RoundTripKeepsTheFont) {
  ProjectContent source = EmptyProject();
  source.font.SetFamily("Lato");
  const std::string path = TempFilePath("decade_font.json");
  ASSERT_EQ(WriteProject(path, source), std::nullopt);

  const auto content = ReadProject(path);

  ASSERT_TRUE(content.has_value()) << content.error();
  EXPECT_EQ(content->font.Family(), "Lato");
}

// Whatever JSON a file holds, it is a project only when it says so: otherwise
// any object would load as an empty project.
TEST(ProjectIoTest, FilesOfAnotherFormatReportError) {
  for (const std::string text :
       {"{}", "[]", R"({"format_version": 2})", R"({"format_version": "1"})",
        R"({"format_version": 1})", "<?xml version=\"1.0\"?>"}) {
    const std::string path = TempFilePath("decade_other_format.json");
    WriteFile(path, text);

    EXPECT_FALSE(ReadProject(path).has_value()) << text;
  }
}

TEST(ProjectIoTest, TheMessageNamesThePlace) {
  const std::string path = TempFilePath("decade_place.json");
  WriteFile(path, R"({"format_version": 1, "date_entries": [
                       {"interval_begin": "2030-01-01",
                        "interval_end": "2030-01-02"},
                       {"interval_begin": "2030-01-01",
                        "interval_end": "2030-02-31"}]})");

  const auto content = ReadProject(path);

  ASSERT_FALSE(content.has_value());
  EXPECT_EQ(content.error(),
            "Loading the project file failed: date_entries, item 2: "
            "\"interval_end\" is not a date");
}

namespace {

// What reading a file with these sections complains about; empty for nothing.
// ctest runs the tests side by side, so each one needs a file of its own.
std::string ComplaintAbout(const std::string& sections) {
  const std::string test_name =
      testing::UnitTest::GetInstance()->current_test_info()->name();
  const std::string path = TempFilePath("decade_" + test_name + ".json");
  WriteFile(path, R"({"format_version": 1,
                      "page_setup": {"size": [297, 210]}, )" +
                      sections + "}");
  const auto content = ReadProject(path);
  return content ? std::string() : content.error();
}

std::string EntryIn(const std::string& category) {
  return R"("date_entries": [{"interval_begin": "2030-01-01",
                              "interval_end": "2030-01-02",
                              "category": )" +
         category + "}]";
}

}  // namespace

TEST(ProjectIoTest, AnEntryNeedsACategoryOfTheFile) {
  const std::string two_categories =
      R"("date_categories": [{"name": "Trips"}, {"name": "Work"}], )";

  EXPECT_EQ(ComplaintAbout(two_categories + EntryIn("1")), "");
  EXPECT_EQ(ComplaintAbout(EntryIn("0")), "");
  EXPECT_EQ(ComplaintAbout(two_categories + EntryIn("2")),
            "Loading the project file failed: date_entries, item 1: "
            "\"category\" is not a category of the file, 0 to 1");
  EXPECT_NE(ComplaintAbout(two_categories + EntryIn("-1")), "");
  EXPECT_NE(ComplaintAbout(EntryIn("1")), "");
}

TEST(ProjectIoTest, ACategoryNumberTellsItsPlace) {
  EXPECT_EQ(ComplaintAbout(R"("date_categories": [{"number": 0},
                                                  {"number": 1}])"),
            "");
  EXPECT_EQ(ComplaintAbout(R"("date_categories": [{"number": 0},
                                                  {"number": 2}])"),
            "Loading the project file failed: date_categories, item 2: "
            "\"number\" is not 1, its place in the list counted from 0");
}

TEST(ProjectIoTest, NoMoreCategoryShapesThanCategories) {
  EXPECT_EQ(ComplaintAbout(R"("date_categories": [{}],
                              "shapes": {"categories": [{}]})"),
            "");
  EXPECT_EQ(ComplaintAbout(R"("date_categories": [{}],
                              "shapes": {"categories": [{}, {}]})"),
            "Loading the project file failed: shapes: \"categories\" is not a "
            "list of at most 1 items, one per category");
}

TEST(ProjectIoTest, AbsentSectionsReadAsDefaults) {
  const std::string path = TempFilePath("decade_sparse.json");
  WriteFile(path, R"({"format_version": 1, "from_the_future": [1, 2],
                      "page_setup": {"size": [297, 210]}})");

  const auto content = ReadProject(path);

  ASSERT_TRUE(content.has_value()) << content.error();
  EXPECT_TRUE(content->date_categories.empty());
  EXPECT_TRUE(content->date_entries.empty());
  EXPECT_EQ(content->page_setup.Size()[0], 297.0F);
  EXPECT_EQ(content->png_export.Dpi(), PngExportConfig::kDefaultDpi);
}

TEST(ProjectIoTest, AFileWithoutAFontTakesTheGivenOne) {
  const std::string path = TempFilePath("decade_no_font.json");
  WriteFile(path, R"({"format_version": 1,
                      "page_setup": {"size": [297, 210]}})");
  FontConfig desktop_font;
  desktop_font.SetFamily("Lato");

  const auto content = ReadProject(path, desktop_font);

  ASSERT_TRUE(content.has_value()) << content.error();
  EXPECT_EQ(content->font, desktop_font);
}
