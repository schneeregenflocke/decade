#include <QtGui/qrgb.h>
#include <gtest/gtest.h>

#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QIODevice>
#include <QtCore/QProcess>
#include <QtCore/QProcessEnvironment>
#include <QtCore/QSize>
#include <QtCore/QStandardPaths>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QTemporaryDir>
#include <QtGui/QImage>
#include <fstream>
#include <iterator>
#include <string>

namespace {

constexpr int kStartupTimeoutMs = 10000;
constexpr int kRunTimeoutMs = 60000;

const QString kSampleDates = DECADE_EXAMPLES "/sample_dates.csv";

struct Outcome {
  int exit_code{-1};
  std::string errors;
};

// Runs the program the way a person starts it, command line to exit code.
class ProgramTest : public testing::Test {
 protected:
  [[nodiscard]] Outcome Run(const QStringList& arguments) const {
    QProcess program;
    program.setProcessEnvironment(environment_);
    program.start(DECADE_PROGRAM, arguments);
    if (!program.waitForFinished(kRunTimeoutMs)) {
      ADD_FAILURE() << program.errorString().toStdString();
      program.kill();
      program.waitForFinished();
    }
    Outcome outcome{.exit_code = program.exitCode(),
                    .errors = program.readAllStandardError().toStdString()};
    EXPECT_EQ(program.exitStatus(), QProcess::NormalExit) << outcome.errors;
    return outcome;
  }

  void SetEnvironment(const QString& name, const QString& value) {
    environment_.insert(name, value);
  }

  // A place of its own for the files of one test.
  [[nodiscard]] QString Path(const QString& name) const {
    return directory_.filePath(name);
  }

  [[nodiscard]] QString WriteFile(const QString& name,
                                  const std::string& content) const {
    const QString path = Path(name);
    std::ofstream(path.toStdString()) << content;
    return path;
  }

 private:
  QTemporaryDir directory_;
  QProcessEnvironment environment_ = QProcessEnvironment::systemEnvironment();
};

// Adds the display and the OpenGL a run needs: Xvfb with Mesa's software
// renderer, so no graphics card and no session decides about the outcome.
class ProgramOnDisplayTest : public ProgramTest {
 protected:
  void SetUp() override {
    const QString xvfb = QStandardPaths::findExecutable("Xvfb");
    if (xvfb.isEmpty()) {
      GTEST_SKIP() << "this system carries no Xvfb";
    }
    // Xvfb picks a free display itself and says which, so tests may run side
    // by side.
    display_.start(xvfb, {"-displayfd", "1", "-screen", "0", "1600x1000x24",
                          "-nolisten", "tcp"});
    ASSERT_TRUE(display_.waitForReadyRead(kStartupTimeoutMs))
        << display_.readAllStandardError().toStdString();
    SetEnvironment("DISPLAY", ":" + display_.readLine().trimmed());
    SetEnvironment("QT_QPA_PLATFORM", "xcb");
    SetEnvironment("LIBGL_ALWAYS_SOFTWARE", "1");
    // Two checks of the sanitizer gate stop at foreign code: the GL drivers
    // hold memory on exit, and libxkbcommon hands strndup a length instead of a
    // terminated string.
    SetEnvironment("ASAN_OPTIONS",
                   qEnvironmentVariable("ASAN_OPTIONS") +
                       ":detect_leaks=0:strict_string_checks=0");
  }

  void TearDown() override {
    if (display_.state() != QProcess::NotRunning) {
      display_.terminate();
      display_.waitForFinished();
    }
  }

  [[nodiscard]] Outcome Play(const std::string& script,
                             QStringList arguments = {}) const {
    arguments << "--script=" + WriteFile("steps.txt", script);
    return Run(arguments);
  }

 private:
  QProcess display_;
};

bool ShowsColor(const QImage& image) {
  for (int row = 0; row < image.height(); ++row) {
    for (int column = 0; column < image.width(); ++column) {
      if (!qIsGray(image.pixel(column, row))) {
        return true;
      }
    }
  }
  return false;
}

}  // namespace

// The offscreen platform carries no OpenGL widget.
TEST_F(ProgramTest, WithoutGraphicsTheRunFails) {
  SetEnvironment("QT_QPA_PLATFORM", "offscreen");

  const Outcome outcome = Run({"--exit-after-ms=10000"});

  EXPECT_EQ(outcome.exit_code, 1);
  EXPECT_NE(outcome.errors, "");
}

TEST_F(ProgramTest, AnUnknownOptionEndsTheRun) {
  SetEnvironment("QT_QPA_PLATFORM", "offscreen");

  const Outcome outcome = Run({"--no-such-option"});

  EXPECT_EQ(outcome.exit_code, 1);
  EXPECT_TRUE(outcome.errors.contains("no-such-option")) << outcome.errors;
}

TEST_F(ProgramOnDisplayTest, DrawsTheStartupFile) {
  const QString page = Path("page.png");
  const QString window = Path("window.png");

  const Outcome outcome = Run(
      {"--dump-png=" + page, "--dump-png-dpi=50", "--dump-window-png=" + window,
       "--select-tab=Timeframe", "--exit-after-ms=500", kSampleDates});

  EXPECT_EQ(outcome.exit_code, 0) << outcome.errors;
  EXPECT_TRUE(ShowsColor(QImage(page)));
  EXPECT_FALSE(QImage(window).isNull());
}

TEST_F(ProgramOnDisplayTest, WhatTheCommandLineAsksForInVainFailsTheRun) {
  const QString nowhere = Path("missing-directory/image.png");
  const struct {
    QString argument;
    std::string complaint;
  } cases[] = {
      {.argument = "missing.csv", .complaint = "missing.csv not found"},
      {.argument = "--select-tab=Nowhere", .complaint = "Nowhere"},
      {.argument = "--debug-select-node=root/nowhere", .complaint = "nowhere"},
      {.argument = "--dump-png=" + nowhere, .complaint = "Cannot write"},
      {.argument = "--dump-window-png=" + nowhere, .complaint = "Cannot write"},
  };
  for (const auto& [argument, complaint] : cases) {
    const Outcome outcome = Run({"--exit-after-ms=300", argument});

    EXPECT_EQ(outcome.exit_code, 1) << argument.toStdString();
    EXPECT_TRUE(outcome.errors.contains(complaint)) << outcome.errors;
  }
}

TEST_F(ProgramOnDisplayTest, AScriptChoosesEveryCalendarView) {
  const Outcome outcome = Play(
      "tab Timeframe\n"
      "choose \"Calendar view\" \"One quarter per row\"\n"
      "choose \"Calendar view\" \"One half-year per row\"\n"
      "choose \"Calendar view\" \"One year per row\"\n"
      "choose \"Calendar view\" \"Two years per row\"\n"
      "choose \"Calendar view\" \"All years in one row\"\n"
      "tab \"PNG export\"\nquit\n");

  EXPECT_EQ(outcome.exit_code, 0) << outcome.errors;
}

TEST_F(ProgramOnDisplayTest, AScriptSavesAProjectThatLoadsAgain) {
  const QString project = Path("plan.json");

  const Outcome saving = Play(
      "tab Categories\nedit-cell 1 Name Trips\n"
      "menu File \"Save as\"\nfile-dialog " +
          project.toStdString() + "\nmenu File Exit\n",
      {kSampleDates});

  EXPECT_EQ(saving.exit_code, 0) << saving.errors;
  ASSERT_TRUE(QFileInfo::exists(project));
  // A loaded project has nothing to save, so leaving it asks no question the
  // script would have to answer.
  const Outcome loading = Play("menu File Exit\n", {project});
  EXPECT_EQ(loading.exit_code, 0) << loading.errors;
}

TEST_F(ProgramOnDisplayTest, AScriptThatDoesNotWorkOutFailsTheRun) {
  EXPECT_EQ(Play("click Nowhere\nquit\n").exit_code, 1);
  EXPECT_EQ(Play("nonsense\n").exit_code, 1);
  EXPECT_EQ(Run({"--script=" + Path("missing.txt")}).exit_code, 1);
}

TEST_F(ProgramOnDisplayTest, TheChosenLocaleTravelsWithTheProject) {
  const QString project = Path("plan.json");
  const QString table = Path("plan.csv");

  const Outcome saving = Play(
      "tab Locale\nchoose Locale \"English (United States)\"\n"
      "tab Entries\nedit-cell 1 \"From date\" 9/20/1998\n"
      "menu File \"Save as\"\nfile-dialog " +
          project.toStdString() + "\nmenu File Exit\n",
      {kSampleDates});
  ASSERT_EQ(saving.exit_code, 0) << saving.errors;

  const Outcome loading = Play("menu File \"Export CSV\"\nfile-dialog " +
                                   table.toStdString() + "\nmenu File Exit\n",
                               {project});
  ASSERT_EQ(loading.exit_code, 0) << loading.errors;
  std::ifstream csv(table.toStdString());
  std::string first_row;
  std::getline(csv, first_row);
  EXPECT_TRUE(first_row.contains("9/20/1998")) << first_row;
}

TEST_F(ProgramOnDisplayTest, AnImportReachesTheEntriesOnceConfirmed) {
  const QString swiss = Path("swiss.csv");
  std::ofstream(swiss.toStdString()) << "10.06.2030,12.06.2030\n";
  const QString american = Path("american.csv");
  const std::string import_swiss =
      "tab CSV\nchoose Locale \"German (Switzerland)\"\n"
      "menu File \"Import CSV\"\nfile-dialog " +
      swiss.toStdString() + "\nclick \"Transfer to entries…\"\n";
  const std::string export_american =
      "tab CSV\nchoose Locale \"English (United States)\"\n"
      "click \"Export file…\"\nfile-dialog " +
      american.toStdString() + "\nquit\n";
  const auto exported = [&american] {
    std::ifstream file(american.toStdString());
    return std::string(std::istreambuf_iterator<char>(file), {});
  };

  const Outcome declined = Play(import_swiss + "click No\n" + export_american);
  ASSERT_EQ(declined.exit_code, 0) << declined.errors;
  EXPECT_EQ(exported(), "");
  ASSERT_TRUE(QFile::remove(american));

  const Outcome confirmed =
      Play(import_swiss + "click Yes\n" + export_american);
  ASSERT_EQ(confirmed.exit_code, 0) << confirmed.errors;
  EXPECT_EQ(exported(), "6/10/2030,6/12/2030\n");
}
