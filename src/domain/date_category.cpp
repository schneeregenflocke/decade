#include "date_category.hpp"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

DateCategory::DateCategory(std::string name) : name_(std::move(name)) {}

int DateCategory::GetNumber() const { return number_; }

void DateCategory::SetNumber(int number) { number_ = number; }

const std::string& DateCategory::GetName() const { return name_; }

void DateCategory::SetName(std::string name) { name_ = std::move(name); }

std::uint64_t DateCategory::Id() const { return id_; }

void DateCategory::SetId(std::uint64_t id) { id_ = id; }

bool operator==(const DateCategory& left, const DateCategory& right) {
  return left.number_ == right.number_ && left.name_ == right.name_;
}

void DateCategories::Assign(
    const std::vector<DateCategory>& incoming_date_categories) {
  date_categories_ = incoming_date_categories;
  UpdateNumbers();
}

const std::vector<DateCategory>& DateCategories::Items() const {
  return date_categories_;
}

std::string DateCategories::GetName(int number) const {
  const auto find_lambda = [&](const DateCategory& compare) {
    return compare.GetNumber() == number;
  };
  const auto found = std::ranges::find_if(date_categories_, find_lambda);
  if (found != date_categories_.end()) {
    return found->GetName();
  }
  throw std::runtime_error("string not found");
}

std::vector<std::string> DateCategories::GetDateCategoryNames() const {
  std::vector<std::string> name_strings;
  name_strings.reserve(date_categories_.size());
  std::ranges::transform(date_categories_, std::back_inserter(name_strings),
                         &DateCategory::GetName);
  return name_strings;
}

int DateCategories::GetCategoryMax() const {
  if (date_categories_.empty()) {
    return -1;
  }
  return static_cast<int>(date_categories_.size()) - 1;
}

int DateCategories::NumberAfterEdit(int number,
                                    const DateCategories& edited) const {
  const auto category =
      std::ranges::find(date_categories_, number, &DateCategory::GetNumber);
  if (category == date_categories_.end()) {
    return 0;
  }
  const auto kept = std::ranges::find(edited.date_categories_, category->Id(),
                                      &DateCategory::Id);
  return kept == edited.date_categories_.end() ? 0 : kept->GetNumber();
}

void DateCategories::UpdateNumbers() {
  int number = 0;
  for (auto& date_category : date_categories_) {
    date_category.SetNumber(number);
    ++number;
  }
}
