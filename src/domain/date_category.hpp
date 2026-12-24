#ifndef DATE_CATEGORY_HPP
#define DATE_CATEGORY_HPP

#include <cstdint>
#include <string>
#include <vector>

// Pure domain value: one date category. No serialization, no signal -> Rule of
// Zero, freely copyable. Persistence is handled non-intrusively in the
// infrastructure layer (see
// infrastructure/persistence/value_serialization.hpp).
class DateCategory {
 public:
  DateCategory() = default;

  explicit DateCategory(std::string name);

  [[nodiscard]] int GetNumber() const;
  void SetNumber(int number);

  [[nodiscard]] const std::string& GetName() const;
  void SetName(std::string name);

  // Which category this is, whatever its name and position: DateCategoryStore
  // hands the ids out, and they live as long as the session. kNoId marks a
  // category the store has not seen yet.
  static constexpr std::uint64_t kNoId = 0;
  [[nodiscard]] std::uint64_t Id() const;
  void SetId(std::uint64_t id);

  // The same category to a reader and in the project file. The id tells
  // nothing about it: it belongs to the session.
  friend bool operator==(const DateCategory& left, const DateCategory& right);

 private:
  std::uint64_t id_{kNoId};
  int number_{0};
  std::string name_{"no name"};
};

// Pure value object: the set of date categories plus the queries that are the
// information expert over that data. No signal, no identity -> Rule of Zero,
// freely copyable. The owning DateCategoryStore adds the publish/subscribe and
// re-entry concerns on top.
class DateCategories {
 public:
  // Replace the contents and renumber the categories in order.
  void Assign(const std::vector<DateCategory>& incoming_date_categories);

  [[nodiscard]] const std::vector<DateCategory>& Items() const;

  [[nodiscard]] std::string GetName(int number) const;

  [[nodiscard]] std::vector<std::string> GetDateCategoryNames() const;

  [[nodiscard]] int GetCategoryMax() const;

  // The number the category `number` carries in `edited`. What a deleted one
  // held falls to the default category. Told apart by id, because a name may
  // change or occur twice.
  [[nodiscard]] int NumberAfterEdit(int number,
                                    const DateCategories& edited) const;

 private:
  void UpdateNumbers();

  std::vector<DateCategory> date_categories_;
};
#endif  // DATE_CATEGORY_HPP
