#include <gtest/gtest.h>

#include <optional>
#include <string>

#include "application/event_bus.hpp"
#include "application/project_document.hpp"
#include "application/runtime_options.hpp"
#include "application/startup_script.hpp"
#include "domain/date_format.hpp"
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
    ProjectDocument document(bus, date_formatter_);
    TitleConfig config;
    config.SetTitleText(title);
    document.TitleConfiguration().ReceiveTitleConfig(config);
    std::string path = testing::TempDir() + file_name;
    EXPECT_EQ(document.SaveProject(path), std::nullopt);
    return path;
  }

  void Load(const std::string& path) {
    options_.startup_file = path;
    StartupScript(options_, document_).LoadStartupFile();
  }

  ProjectDocument& document() { return document_; }

 private:
  LocaleDateFormatter date_formatter_{"de_CH"};
  EventBus bus_;
  ProjectDocument document_{bus_, date_formatter_};
  RuntimeOptions options_;
};

}  // namespace

TEST_F(StartupScriptTest, LoadsAProject) {
  const std::string path = SaveProjectTitled("Plan", "startup.json");

  Load(path);

  EXPECT_EQ(document().TitleConfiguration().Get().TitleText(), "Plan");
  EXPECT_EQ(document().FilePath(), path);
}

// Regression: only a lower-case suffix counted, and the CSV import refused the
// project (#128).
TEST_F(StartupScriptTest, LoadsAProjectWithAnUpperCaseSuffix) {
  const std::string path = SaveProjectTitled("Plan", "STARTUP.JSON");

  Load(path);

  EXPECT_EQ(document().TitleConfiguration().Get().TitleText(), "Plan");
  EXPECT_EQ(document().FilePath(), path);
}
