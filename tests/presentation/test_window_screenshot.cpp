#include <gtest/gtest.h>

#include <QtCore/QSizeF>
#include <QtCore/QString>
#include <QtGui/QImage>
#include <QtWidgets/QWidget>
#include <filesystem>
#include <optional>
#include <string>

#include "presentation/window_screenshot.hpp"

TEST(WindowScreenshotTest, TheFileHoldsTheWindow) {
  const std::string file = testing::TempDir() + "decade_window.png";
  QWidget window;
  window.resize(40, 30);

  EXPECT_EQ(window_screenshot::SaveWindowPng(window, {}, file), std::nullopt);

  EXPECT_EQ(QImage(QString::fromStdString(file)).deviceIndependentSize(),
            QSizeF(40, 30));
  std::filesystem::remove(file);
}

TEST(WindowScreenshotTest, TheErrorNamesTheFileAndAReason) {
  const std::string file = testing::TempDir() + "missing-directory/window.png";
  QWidget window;
  window.resize(40, 30);

  const auto error = window_screenshot::SaveWindowPng(window, {}, file);

  ASSERT_TRUE(error);
  const std::string prefix = "Cannot write " + file + ": ";
  EXPECT_TRUE(error->starts_with(prefix)) << *error;
  EXPECT_GT(error->size(), prefix.size());
}
