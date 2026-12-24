#include "date_category_store.hpp"

#include <vector>

#include "date_category.hpp"
#include "detail/reentry_guard.hpp"
#include "state_topics.hpp"

namespace {

std::vector<DateCategory> DefaultCategories() {
  return {DateCategory("Default")};
}

}  // namespace

DateCategoryStore::DateCategoryStore(domain::DateCategoriesTopic& topic)
    : topic_(topic) {}

void DateCategoryStore::ReceiveDateCategories(
    const std::vector<DateCategory>& incoming_date_categories) {
  if (emitting_) {
    return;
  }
  const domain::detail::ScopedReentryFlag guard(emitting_);
  std::vector<DateCategory> date_categories = incoming_date_categories.empty()
                                                  ? DefaultCategories()
                                                  : incoming_date_categories;
  for (DateCategory& date_category : date_categories) {
    if (date_category.Id() == DateCategory::kNoId) {
      date_category.SetId(++last_id_);
    }
  }
  date_categories_.Assign(date_categories);
  topic_.Publish(date_categories_.Items());
}

const DateCategories& DateCategoryStore::Get() const {
  return date_categories_;
}

void DateCategoryStore::SendDefaultValues() {
  ReceiveDateCategories(DefaultCategories());
}
