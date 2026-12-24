#include <gtest/gtest.h>

#include "application/unsaved_changes.hpp"

namespace {

using application::MayLeaveProject;
using application::UnsavedChangesAnswer;

bool AskedTooMuch() {
  ADD_FAILURE() << "nobody asked for a save";
  return false;
}

}  // namespace

TEST(MayLeaveProjectTest, WithoutChangesNobodyGetsAsked) {
  EXPECT_TRUE(MayLeaveProject(
      false,
      [] {
        ADD_FAILURE() << "there is nothing to lose";
        return UnsavedChangesAnswer::kCancel;
      },
      AskedTooMuch));
}

TEST(MayLeaveProjectTest, DiscardLeavesWithoutSaving) {
  EXPECT_TRUE(MayLeaveProject(
      true, [] { return UnsavedChangesAnswer::kDiscard; }, AskedTooMuch));
}

TEST(MayLeaveProjectTest, CancelStaysWithoutSaving) {
  EXPECT_FALSE(MayLeaveProject(
      true, [] { return UnsavedChangesAnswer::kCancel; }, AskedTooMuch));
}

// A cancelled file dialogue and a failed write both report "not saved".
TEST(MayLeaveProjectTest, SaveLeavesOnlyOnceTheProjectIsSaved) {
  for (const bool saved : {true, false}) {
    EXPECT_EQ(MayLeaveProject(
                  true, [] { return UnsavedChangesAnswer::kSave; },
                  [saved] { return saved; }),
              saved);
  }
}
