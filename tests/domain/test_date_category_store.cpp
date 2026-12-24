#include <gtest/gtest.h>

#include <QtCore/QObject>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

#include "domain/date_category.hpp"
#include "domain/date_category_store.hpp"
#include "domain/state_topics.hpp"

namespace {

std::vector<DateCategory> MakeCategories(
    std::initializer_list<const char*> names) {
  std::vector<DateCategory> categories;
  categories.reserve(names.size());
  for (const auto* name : names) {
    categories.emplace_back(std::string{name});
  }
  return categories;
}

// Four categories, two of them of one name, and an edit to them.
class CategoriesUnderEdit {
 public:
  CategoriesUnderEdit() {
    store_.ReceiveDateCategories(
        MakeCategories({"Default", "Work", "Work", "Home"}));
  }

  // What the numbers 0, 1, … turn into once `edit` ran over the list.
  std::vector<int> NumbersAfter(
      const std::function<void(std::vector<DateCategory>&)>& edit) {
    const DateCategories before = store_.Get();
    std::vector<DateCategory> edited = before.Items();
    edit(edited);
    store_.ReceiveDateCategories(edited);
    std::vector<int> numbers;
    for (const DateCategory& category : before.Items()) {
      numbers.push_back(
          before.NumberAfterEdit(category.GetNumber(), store_.Get()));
    }
    return numbers;
  }

 private:
  domain::DateCategoriesTopic topic_;
  DateCategoryStore store_{topic_};
};

}  // namespace

TEST(DateCategoryStoreTest, ReceiveAssignsAndRenumbersCategories) {
  domain::DateCategoriesTopic topic;
  DateCategoryStore store(topic);
  store.ReceiveDateCategories(MakeCategories({"alpha", "beta", "gamma"}));

  const auto& categories = store.Get().Items();
  ASSERT_EQ(categories.size(), 3U);
  EXPECT_EQ(categories[0].GetNumber(), 0);
  EXPECT_EQ(categories[1].GetNumber(), 1);
  EXPECT_EQ(categories[2].GetNumber(), 2);
}

TEST(DateCategoryStoreTest, ReceiveEmitsSignalToConnectedSlot) {
  domain::DateCategoriesTopic topic;
  DateCategoryStore store(topic);
  int call_count = 0;
  std::size_t observed_size = 0;
  QObject::connect(&topic, &domain::DateCategoriesTopic::Published,
                   [&](const std::vector<DateCategory>& categories) {
                     ++call_count;
                     observed_size = categories.size();
                   });

  store.ReceiveDateCategories(MakeCategories({"a", "b"}));

  EXPECT_EQ(call_count, 1);
  EXPECT_EQ(observed_size, 2U);
}

TEST(DateCategoryStoreTest, GetNameFindsTheCategoryOfANumber) {
  domain::DateCategoriesTopic topic;
  DateCategoryStore store(topic);
  store.ReceiveDateCategories(MakeCategories({"x", "y", "z"}));
  EXPECT_EQ(store.Get().GetName(2), "z");
}

TEST(DateCategoryStoreTest, GetNameThrowsForAnUnknownNumber) {
  domain::DateCategoriesTopic topic;
  DateCategoryStore store(topic);
  store.ReceiveDateCategories(MakeCategories({"only"}));
  EXPECT_THROW((void)store.Get().GetName(1), std::runtime_error);
}

TEST(DateCategoryStoreTest, GetCategoryMaxReflectsCurrentSize) {
  domain::DateCategoriesTopic topic;
  DateCategoryStore store(topic);
  EXPECT_EQ(store.Get().GetCategoryMax(), -1);
  store.ReceiveDateCategories(MakeCategories({"a"}));
  EXPECT_EQ(store.Get().GetCategoryMax(), 0);
  store.ReceiveDateCategories(MakeCategories({"a", "b", "c", "d"}));
  EXPECT_EQ(store.Get().GetCategoryMax(), 3);
}

TEST(DateCategoryStoreTest, SendDefaultValuesEmitsOneDefaultCategory) {
  domain::DateCategoriesTopic topic;
  DateCategoryStore store(topic);
  std::vector<DateCategory> captured;
  QObject::connect(&topic, &domain::DateCategoriesTopic::Published,
                   [&](const std::vector<DateCategory>& categories) {
                     captured = categories;
                   });

  store.SendDefaultValues();

  ASSERT_EQ(captured.size(), 1U);
  EXPECT_EQ(captured[0].GetName(), "Default");
}

// Every date entry points at a category, so there has to be one.
TEST(DateCategoryStoreTest, AnEmptyListTurnsIntoTheDefaultCategory) {
  domain::DateCategoriesTopic topic;
  DateCategoryStore store(topic);
  store.ReceiveDateCategories(MakeCategories({"a", "b"}));

  store.ReceiveDateCategories({});

  ASSERT_EQ(store.Get().Items().size(), 1U);
  EXPECT_EQ(store.Get().Items()[0].GetName(), "Default");
}

TEST(DateCategoryStoreTest, ReentryGuardBlocksRecursiveReceive) {
  // A slot that re-calls Receive on the same store would cause an infinite
  // signal storm. The re-entry guard must suppress the inner call entirely.
  domain::DateCategoriesTopic topic;
  DateCategoryStore store(topic);
  int outer_emissions = 0;
  QObject::connect(
      &topic, &domain::DateCategoriesTopic::Published,
      [&](const std::vector<DateCategory>& /*categories*/) {
        ++outer_emissions;
        if (outer_emissions == 1) {
          // Try to re-enter from inside the slot. The guard must
          // drop this.
          store.ReceiveDateCategories(MakeCategories({"recursive"}));
        }
      });

  store.ReceiveDateCategories(MakeCategories({"initial"}));

  EXPECT_EQ(outer_emissions, 1);
  ASSERT_EQ(store.Get().Items().size(), 1U);
  EXPECT_EQ(store.Get().Items()[0].GetName(), "initial");
}

TEST(DateCategoriesTest, ARenamedCategoryKeepsItsNumber) {
  EXPECT_EQ(
      CategoriesUnderEdit().NumbersAfter(
          [](std::vector<DateCategory>& list) { list[1].SetName("Office"); }),
      (std::vector<int>{0, 1, 2, 3}));
}

TEST(DateCategoriesTest, AnInsertedCategoryShiftsTheOnesBehindIt) {
  EXPECT_EQ(
      CategoriesUnderEdit().NumbersAfter([](std::vector<DateCategory>& list) {
        list.insert(list.begin() + 2, DateCategory("Work"));
      }),
      (std::vector<int>{0, 1, 3, 4}));
}

// The two neighbours read alike, so only the id tells which one went.
TEST(DateCategoriesTest, ADeletedCategoryFallsToTheDefault) {
  EXPECT_EQ(
      CategoriesUnderEdit().NumbersAfter([](std::vector<DateCategory>& list) {
        list.erase(list.begin() + 1);
      }),
      (std::vector<int>{0, 0, 1, 2}));
  EXPECT_EQ(
      CategoriesUnderEdit().NumbersAfter([](std::vector<DateCategory>& list) {
        list.erase(list.begin() + 2);
      }),
      (std::vector<int>{0, 1, 0, 2}));
}

TEST(DateCategoriesTest, AnUnknownNumberFallsToTheDefault) {
  DateCategories categories;
  categories.Assign(MakeCategories({"Default"}));
  EXPECT_EQ(categories.NumberAfterEdit(5, categories), 0);
}

TEST(DateCategoryStoreTest, EveryCategoryGetsAnIdOfItsOwnAndKeepsIt) {
  domain::DateCategoriesTopic topic;
  DateCategoryStore store(topic);
  store.ReceiveDateCategories(MakeCategories({"a", "a"}));
  const std::vector<DateCategory> first = store.Get().Items();
  ASSERT_NE(first[0].Id(), DateCategory::kNoId);
  EXPECT_NE(first[0].Id(), first[1].Id());

  std::vector<DateCategory> edited = first;
  edited.emplace_back("a");
  store.ReceiveDateCategories(edited);

  EXPECT_EQ(store.Get().Items()[1].Id(), first[1].Id());
  EXPECT_NE(store.Get().Items()[2].Id(), first[1].Id());
}
