#include <gtest/gtest.h>

#include <fstream>
#include <optional>
#include <string>

#include "application/csv_exchange.hpp"
#include "application/event_bus.hpp"
#include "application/project_document.hpp"
#include "application/runtime_options.hpp"
#include "application/startup_script.hpp"
#include "domain/locale_format.hpp"
#include "domain/page_setup_config.hpp"
#include "domain/title_config.hpp"

namespace {

using application::ProjectDocument;
using application::RuntimeOptions;
using application::StartupScript;

class StartupScriptTest : public testing::Test {
 protected:
  // Writes a project whose title tells it apart from an empty one.
  std::string SaveProjectTitled(const std::string& title,
                                const std::string& file_name) {
    EventBus bus;
    ProjectDocument document(bus, locale_formatter_);
    TitleConfig config;
    config.SetTitleText(title);
    document.TitleConfiguration().ReceiveTitleConfig(config);
    PageSetupConfig page_setup;
    page_setup.SetSize({297.0F, 210.0F});
    document.PageSetup().ReceivePageSetup(page_setup);
    std::string path = testing::TempDir() + file_name;
    EXPECT_EQ(document.SaveProject(path), std::nullopt);
    return path;
  }

  // Whether loading the file at start worked out.
  bool Load(const std::string& path) {
    options_.startup_file = path;
    StartupScript script(options_, document_, csv_exchange_);
    script.LoadStartupFile();
    return !script.Failed();
  }

  static std::string WriteFile(const std::string& file_name,
                               const std::string& content) {
    std::string path = testing::TempDir() + file_name;
    std::ofstream(path) << content;
    return path;
  }

  ProjectDocument& document() { return document_; }
  application::CsvExchange& csv_exchange() { return csv_exchange_; }

 private:
  LocaleFormatter locale_formatter_{"de_CH"};
  EventBus bus_;
  ProjectDocument document_{bus_, locale_formatter_};
  application::CsvExchange csv_exchange_{bus_, document_, locale_formatter_};
  RuntimeOptions options_;
};

}  // namespace

TEST_F(StartupScriptTest, LoadsAProject) {
  const std::string path = SaveProjectTitled("Plan", "startup.json");

  EXPECT_TRUE(Load(path));

  EXPECT_EQ(document().TitleConfiguration().Get().TitleText(), "Plan");
  EXPECT_EQ(document().FilePath(), path);
}

// Regression: only a lower-case suffix counted, and the CSV import refused the
// project (#128).
TEST_F(StartupScriptTest, LoadsAProjectWithAnUpperCaseSuffix) {
  const std::string path = SaveProjectTitled("Plan", "STARTUP.JSON");

  EXPECT_TRUE(Load(path));

  EXPECT_EQ(document().TitleConfiguration().Get().TitleText(), "Plan");
  EXPECT_EQ(document().FilePath(), path);
}

TEST_F(StartupScriptTest, WithoutAFileNothingFails) {
  const RuntimeOptions options;
  StartupScript script(options, document(), csv_exchange());

  script.LoadStartupFile();

  EXPECT_FALSE(script.Failed());
}

TEST_F(StartupScriptTest, AFileThatDoesNotLoadFailsTheStart) {
  EXPECT_FALSE(Load(testing::TempDir() + "decade_no_such_file.json"));
  EXPECT_FALSE(Load(WriteFile("startup_broken.json", "{")));
  EXPECT_FALSE(Load(WriteFile("startup_text.csv", "no dates here\n")));
}

// A header row holds no period either, so a rejected row alone is no failure.
TEST_F(StartupScriptTest, ACsvFileWithAHeaderRowLoads) {
  EXPECT_TRUE(Load(
      WriteFile("startup_header.csv", "Begin,End\n2024-01-01,2024-01-31\n")));
}

TEST_F(StartupScriptTest, AnIgnoredOptionValueFailsTheStart) {
  RuntimeOptions options;
  options.has_ignored_value = true;

  EXPECT_TRUE(StartupScript(options, document(), csv_exchange()).Failed());
}
