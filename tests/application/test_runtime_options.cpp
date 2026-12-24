#include <gtest/gtest.h>

#include <QtCore/QCommandLineParser>
#include <QtCore/QStringList>
#include <optional>

#include "application/runtime_options.hpp"

namespace {

application::RuntimeOptions OptionsFrom(const QStringList& arguments) {
  QCommandLineParser parser;
  application::AddRuntimeOptions(parser);
  EXPECT_TRUE(parser.parse(QStringList{"decade"} + arguments))
      << parser.errorText().toStdString();
  return application::RuntimeOptionsFromParser(parser);
}

}  // namespace

TEST(RuntimeOptionsTest, WithoutArgumentsNothingIsSet) {
  const auto options = OptionsFrom({});

  EXPECT_EQ(options.startup_file, std::nullopt);
  EXPECT_EQ(options.dump_png_path, std::nullopt);
  EXPECT_EQ(options.dump_png_dpi, std::nullopt);
  EXPECT_EQ(options.dump_window_png_path, std::nullopt);
  EXPECT_EQ(options.select_tab, std::nullopt);
  EXPECT_EQ(options.exit_after_ms, std::nullopt);
  EXPECT_EQ(options.debug_hover_bar, std::nullopt);
  EXPECT_FALSE(options.debug_hover_title);
  EXPECT_EQ(options.debug_edit_title, std::nullopt);
  EXPECT_EQ(options.debug_select_node, std::nullopt);
  EXPECT_FALSE(options.debug_log);
  EXPECT_EQ(options.gui_script, std::nullopt);
  EXPECT_FALSE(application::IsNonInteractiveRun(options));
}

TEST(RuntimeOptionsTest, EveryOptionReachesItsField) {
  const auto options = OptionsFrom(
      {"--dump-png=page.png", "--dump-png-dpi=300", "--dump-window-png=ui.png",
       "--select-tab=Page", "--exit-after-ms=500", "--debug-hover-bar=0",
       "--debug-hover-title", "--debug-edit-title=Neu",
       "--debug-select-node=root/title", "--debug-log", "--script=steps.txt",
       "project.json"});

  EXPECT_EQ(options.startup_file, "project.json");
  EXPECT_EQ(options.dump_png_path, "page.png");
  EXPECT_EQ(options.dump_png_dpi, 300);
  EXPECT_EQ(options.dump_window_png_path, "ui.png");
  EXPECT_EQ(options.select_tab, "Page");
  EXPECT_EQ(options.exit_after_ms, 500);
  EXPECT_EQ(options.debug_hover_bar, 0);
  EXPECT_TRUE(options.debug_hover_title);
  EXPECT_EQ(options.debug_edit_title, "Neu");
  EXPECT_EQ(options.debug_select_node, "root/title");
  EXPECT_TRUE(options.debug_log);
  EXPECT_EQ(options.gui_script, "steps.txt");
}

// Regression: values carrying umlauts got lost on the way (#61).
TEST(RuntimeOptionsTest, UmlautsSurvive) {
  const auto options =
      OptionsFrom({"--dump-png=/tmp/Ärger.png", "Übersicht/Jahre.csv"});

  EXPECT_EQ(options.dump_png_path, "/tmp/Ärger.png");
  EXPECT_EQ(options.startup_file, "Übersicht/Jahre.csv");
}

TEST(RuntimeOptionsTest, ImplausibleNumbersCountAsAbsent) {
  const auto options = OptionsFrom(
      {"--dump-png-dpi=0", "--exit-after-ms=-5", "--debug-hover-bar=one"});

  EXPECT_EQ(options.dump_png_dpi, std::nullopt);
  EXPECT_EQ(options.exit_after_ms, std::nullopt);
  EXPECT_EQ(options.debug_hover_bar, std::nullopt);
}

TEST(RuntimeOptionsTest, WhatTheRunLeavesOutGetsNoticed) {
  for (const QStringList& arguments :
       {QStringList{"--dump-png=a.png", "--dump-png-dpi=0"},
        QStringList{"--exit-after-ms=-5"}, QStringList{"--debug-hover-bar=one"},
        QStringList{"--dump-png-dpi=300"},
        QStringList{"first.json", "second.json"}}) {
    EXPECT_TRUE(OptionsFrom(arguments).has_ignored_value)
        << arguments.join(' ').toStdString();
  }
  EXPECT_FALSE(OptionsFrom({"--dump-png=a.png", "--dump-png-dpi=300",
                            "--exit-after-ms=5", "first.json"})
                   .has_ignored_value);
}

// Regression: a number beyond an int wrapped around, 4294967596 into 300.
TEST(RuntimeOptionsTest, NumbersOutOfRangeCountAsAbsent) {
  const auto options =
      OptionsFrom({"--dump-png-dpi=2401", "--exit-after-ms=4294967596"});

  EXPECT_EQ(options.dump_png_dpi, std::nullopt);
  EXPECT_EQ(options.exit_after_ms, std::nullopt);
}

TEST(RuntimeOptionsTest, ACaptureOrAnAutoExitRunsWithoutAnybodyWatching) {
  for (const char* argument : {"--dump-png=a.png", "--dump-window-png=a.png",
                               "--exit-after-ms=1", "--script=steps.txt"}) {
    EXPECT_TRUE(application::IsNonInteractiveRun(OptionsFrom({argument})))
        << argument;
  }
  EXPECT_FALSE(application::IsNonInteractiveRun(OptionsFrom({"--debug-log"})));
}
