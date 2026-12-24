#include <gtest/gtest.h>
#include <sys/resource.h>

#include <csignal>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

#include "domain/calendar_config_store.hpp"
#include "domain/date.hpp"
#include "domain/date_category.hpp"
#include "domain/date_category_store.hpp"
#include "domain/date_entry.hpp"
#include "domain/date_entry_store.hpp"
#include "domain/date_period.hpp"
#include "domain/page_setup_store.hpp"
#include "domain/png_export_config.hpp"
#include "domain/png_export_config_store.hpp"
#include "domain/shape_configuration_store.hpp"
#include "domain/state_topics.hpp"
#include "domain/title_config_store.hpp"
#include "infrastructure/persistence/project_io.hpp"

namespace {

// Bundles the seven stores Load and Save demand together with their topics —
// every store publishes on an injected channel. The topics are declared first,
// so they outlive the stores.
struct ProjectStores {
  domain::DateCategoriesTopic date_categories_topic;
  domain::DateEntriesTopic date_entries_topic;
  domain::PageSetupTopic page_setup_topic;
  domain::TitleConfigTopic title_config_topic;
  domain::ShapeConfigSetTopic shape_configuration_topic;
  domain::CalendarConfigTopic calendar_configuration_topic;
  domain::PngExportConfigTopic png_export_topic;

  DateCategoryStore date_categories{date_categories_topic};
  DateEntryStore date_entries{date_entries_topic};
  PageSetupStore page_setup{page_setup_topic};
  TitleConfigStore title_config{title_config_topic};
  ShapeConfigurationStore shape_configuration{shape_configuration_topic};
  CalendarConfigStore calendar_configuration{calendar_configuration_topic};
  PngExportConfigStore png_export{png_export_topic};
};

std::optional<std::string> Load(const std::string& path, ProjectStores& s) {
  return persistence::LoadProject(
      path, s.date_categories, s.date_entries, s.page_setup, s.title_config,
      s.shape_configuration, s.calendar_configuration, s.png_export);
}

std::optional<std::string> Save(const std::string& path,
                                const ProjectStores& s) {
  return persistence::SaveProject(
      path, s.date_categories, s.date_entries, s.page_setup, s.title_config,
      s.shape_configuration, s.calendar_configuration, s.png_export);
}

void SeedProject(ProjectStores& s) {
  std::vector<DateCategory> categories;
  categories.emplace_back("Seeded");
  s.date_categories.ReceiveDateCategories(categories);
  s.date_entries.ReceiveDateCategories(categories);

  DateEntry entry;
  entry.SetDateInterval(
      DatePeriod(Date::FromYmd(2030, 1, 1), Date::FromYmd(2030, 1, 10)));
  std::vector<DateEntry> entries;
  entries.push_back(entry);
  s.date_entries.ReceiveDateEntries(entries);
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

// Lets every write past the given file size fail, as a full disk would. Unlike
// a read-only directory this also holds for root, which CI runs as.
class ScopedFileSizeLimit {
 public:
  explicit ScopedFileSizeLimit(rlim_t bytes)
      : previous_handler_(std::signal(SIGXFSZ, SIG_IGN)) {
    getrlimit(RLIMIT_FSIZE, &previous_limit_);
    const rlimit limit{.rlim_cur = bytes, .rlim_max = previous_limit_.rlim_max};
    setrlimit(RLIMIT_FSIZE, &limit);
  }
  ~ScopedFileSizeLimit() {
    setrlimit(RLIMIT_FSIZE, &previous_limit_);
    std::signal(SIGXFSZ, previous_handler_);
  }
  ScopedFileSizeLimit(const ScopedFileSizeLimit&) = delete;
  ScopedFileSizeLimit& operator=(const ScopedFileSizeLimit&) = delete;
  ScopedFileSizeLimit(ScopedFileSizeLimit&&) = delete;
  ScopedFileSizeLimit& operator=(ScopedFileSizeLimit&&) = delete;

 private:
  rlimit previous_limit_{};
  void (*previous_handler_)(int);
};

}  // namespace

// Regression: a broken project file must neither throw an exception into the
// caller nor half-overwrite the stores — the error gets reported, the state
// stays.
TEST(ProjectIoTest, CorruptFileReportsErrorAndLeavesStoresUntouched) {
  ProjectStores stores;
  SeedProject(stores);
  const std::string path = TempFilePath("decade_corrupt.json");
  WriteFile(path, "this is not a project");

  const auto error = Load(path, stores);

  ASSERT_TRUE(error.has_value());
  ASSERT_EQ(stores.date_entries.Get().Items().size(), 1U);
  EXPECT_EQ(stores.date_categories.Get().Items().size(), 1U);
  EXPECT_EQ(stores.date_categories.Get().Items()[0].GetName(), "Seeded");
}

TEST(ProjectIoTest, MissingFileReportsError) {
  ProjectStores stores;
  const auto error = Load(TempFilePath("decade_does_not_exist.json"), stores);
  EXPECT_TRUE(error.has_value());
}

TEST(ProjectIoTest, UnwritablePathReportsError) {
  ProjectStores stores;
  SeedProject(stores);
  const auto error = Save("/nonexistent-dir/decade_out.json", stores);
  EXPECT_TRUE(error.has_value());
}

TEST(ProjectIoTest, FailedSaveKeepsThePreviousFile) {
  ProjectStores stores;
  SeedProject(stores);
  const std::string path = TempFilePath("decade_failed_save.json");
  ASSERT_FALSE(Save(path, stores).has_value());
  const std::string previous = ReadFile(path);
  stores.date_entries.ReceiveDateEntries({});

  std::optional<std::string> error;
  {
    const ScopedFileSizeLimit limit(100);
    error = Save(path, stores);
  }

  EXPECT_TRUE(error.has_value());
  EXPECT_EQ(ReadFile(path), previous);
}

TEST(ProjectIoTest, RoundTripSucceedsWithoutError) {
  ProjectStores source;
  SeedProject(source);
  const std::string path = TempFilePath("decade_roundtrip.json");

  ASSERT_FALSE(Save(path, source).has_value());

  ProjectStores target;
  ASSERT_FALSE(Load(path, target).has_value());
  ASSERT_EQ(target.date_entries.Get().Items().size(), 1U);
  EXPECT_EQ(target.date_entries.Get().Items()[0].GetDateInterval().Begin(),
            Date::FromYmd(2030, 1, 1));
}

TEST(ProjectIoTest, RoundTripKeepsThePngExportConfig) {
  ProjectStores source;
  PngExportConfig config;
  config.SetDpi(300);
  config.SetMsaaSamples(4);
  config.SetFilePath("out/a.png");
  source.png_export.ReceivePngExportConfig(config);
  const std::string path = TempFilePath("decade_png_export.json");

  ASSERT_FALSE(Save(path, source).has_value());

  ProjectStores target;
  ASSERT_FALSE(Load(path, target).has_value());
  EXPECT_EQ(target.png_export.Get().Dpi(), 300);
  EXPECT_EQ(target.png_export.Get().MsaaSamples(), 4);
  EXPECT_EQ(target.png_export.Get().FilePath(), "out/a.png");
}

// Whatever JSON a file holds, it is a project only when it says so: otherwise
// any object would load as an empty project.
TEST(ProjectIoTest, FilesOfAnotherFormatLeaveStoresUntouched) {
  for (const std::string content :
       {"{}", "[]", R"({"format_version": 2})", R"({"format_version": "1"})",
        R"({"format_version": 1})", "<?xml version=\"1.0\"?>"}) {
    ProjectStores stores;
    SeedProject(stores);
    const std::string path = TempFilePath("decade_other_format.json");
    WriteFile(path, content);

    EXPECT_TRUE(Load(path, stores).has_value()) << content;
    EXPECT_EQ(stores.date_entries.Get().Items().size(), 1U) << content;
  }
}

TEST(ProjectIoTest, AbsentSectionsLoadAsDefaults) {
  ProjectStores stores;
  SeedProject(stores);
  const std::string path = TempFilePath("decade_sparse.json");
  WriteFile(path, R"({"format_version": 1, "from_the_future": [1, 2],
                      "page_setup": {"size": [297, 210]}})");

  const auto error = Load(path, stores);

  ASSERT_FALSE(error.has_value()) << *error;
  EXPECT_TRUE(stores.date_entries.Get().Items().empty());
  ASSERT_EQ(stores.date_categories.Get().Items().size(), 1U);
  EXPECT_EQ(stores.date_categories.Get().Items()[0].GetName(), "Default");
  EXPECT_EQ(stores.page_setup.Get().Size()[0], 297.0F);
  EXPECT_EQ(stores.png_export.Get().Dpi(), PngExportConfig::kDefaultDpi);
}
