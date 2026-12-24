#include <gtest/gtest.h>

#include <QtCore/QByteArray>
#include <optional>
#include <string>

#include "infrastructure/persistence/file_access.hpp"

using persistence::ReadFile;
using persistence::ReplaceFile;

TEST(FileAccessTest, ReadsWhatWasWritten) {
  const std::string path = testing::TempDir() + "decade_file_access.txt";
  ASSERT_EQ(ReplaceFile(path, "one"), std::nullopt);
  ASSERT_EQ(ReplaceFile(path, "two"), std::nullopt);

  const auto content = ReadFile(path);

  ASSERT_TRUE(content.has_value()) << content.error();
  EXPECT_EQ(*content, QByteArray("two"));
}

// "Cannot open" alone left open whether the file is missing or locked.
TEST(FileAccessTest, AnErrorNamesTheFileAndTheReason) {
  const std::string path = "/nonexistent-dir/decade.txt";

  const auto content = ReadFile(path);
  const auto error = ReplaceFile(path, "one");

  ASSERT_FALSE(content.has_value());
  EXPECT_TRUE(content.error().starts_with("Cannot read " + path + ": "));
  EXPECT_FALSE(content.error().ends_with(": "));
  ASSERT_TRUE(error.has_value());
  EXPECT_TRUE(error->starts_with("Cannot write " + path + ": "));
  EXPECT_FALSE(error->ends_with(": "));
}

TEST(FileAccessTest, ADirectoryIsNoFile) {
  EXPECT_FALSE(ReadFile(testing::TempDir()).has_value());
}
