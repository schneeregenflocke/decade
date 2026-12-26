#include <gtest/gtest.h>

#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/Qt>
#include <QtGui/QColor>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QTableWidget>
#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <glm/vec3.hpp>
#include <optional>
#include <string>
#include <vector>

#include "application/event_bus.hpp"
#include "application/project_document.hpp"
#include "domain/date.hpp"
#include "domain/date_category.hpp"
#include "domain/date_entry.hpp"
#include "domain/date_entry_bars.hpp"
#include "domain/date_period.hpp"
#include "domain/locale_format.hpp"
#include "domain/shape_configuration.hpp"
#include "domain/state_topics.hpp"
#include "presentation/categories_panel.hpp"
#include "presentation/date_panel.hpp"
#include "presentation/shape_panel.hpp"

namespace {

constexpr std::size_t kConsumerCount = 5;
using ConnectionOrder = std::array<std::size_t, kConsumerCount>;

DateEntry EntryIn(int year, int category) {
  DateEntry entry;
  entry.SetDateInterval(
      DatePeriod(Date::FromYmd(year, 1, 1), Date::FromYmd(year, 1, 10)));
  entry.SetCategory(category);
  return entry;
}

// The document and everyone who shows categories, entries or shapes, connected
// to the bus in a given order. Qt delivers a signal in that order.
class ConnectedInOrder {
 public:
  explicit ConnectedInOrder(const ConnectionOrder& order) {
    const std::array<std::function<void()>, kConsumerCount> connect{
        [this] { document_.emplace(bus_, locale_formatter_); },
        [this] {
          QObject::connect(&bus_.date_categories,
                           &domain::DateCategoriesTopic::Published, &table_,
                           &DateTablePanel::ReceiveDateCategories);
          QObject::connect(&bus_.date_entries,
                           &domain::DateEntriesTopic::Published, &table_,
                           &DateTablePanel::ReceiveDateEntries);
        },
        [this] {
          QObject::connect(
              &bus_.date_categories, &domain::DateCategoriesTopic::Published,
              &categories_, &DateCategoriesTablePanel::ReceiveDateCategories);
          QObject::connect(
              &bus_.shape_config_set, &domain::ShapeConfigSetTopic::Published,
              &categories_, &DateCategoriesTablePanel::ReceiveShapeConfigSet);
        },
        [this] {
          QObject::connect(&bus_.date_categories,
                           &domain::DateCategoriesTopic::Published, &shapes_,
                           &ShapeSetupPanel::ReceiveDateCategories);
          QObject::connect(&bus_.shape_config_set,
                           &domain::ShapeConfigSetTopic::Published, &shapes_,
                           &ShapeSetupPanel::ReceiveShapeConfigSet);
        },
        // The bars stand in for the page, which needs a GL context: the rest of
        // what it draws from are plain copies of the last value.
        [this] {
          QObject::connect(&bus_.date_categories,
                           &domain::DateCategoriesTopic::Published, &scope_,
                           [this](const std::vector<DateCategory>& value) {
                             bars_.ReceiveDateCategories(value);
                           });
          QObject::connect(&bus_.date_entries,
                           &domain::DateEntriesTopic::Published, &scope_,
                           [this](const std::vector<DateEntry>& value) {
                             bars_.ReceiveDateEntries(value);
                           });
        },
    };
    for (const std::size_t index : order) {
      connect.at(index)();
    }

    document_->DateCategories().ReceiveDateCategories(
        {DateCategory("Default"), DateCategory("Red"), DateCategory("Blue"),
         DateCategory("Green")});
    ShapeConfigSet set = document_->ShapeConfiguration().Get();
    set.SetCategoryColor(1, glm::vec3{1.0F, 0.0F, 0.0F});
    set.SetCategoryColor(2, glm::vec3{0.0F, 0.0F, 1.0F});
    set.SetCategoryColor(3, glm::vec3{0.0F, 1.0F, 0.0F});
    document_->ShapeConfiguration().ReceiveShapeConfigSet(set);
    document_->DateEntries().ReceiveDateEntries(
        {EntryIn(2001, 0), EntryIn(2002, 1), EntryIn(2003, 2),
         EntryIn(2004, 3)});
  }

  void InsertCategory(std::ptrdiff_t position) {
    std::vector<DateCategory> categories =
        document_->DateCategories().Get().Items();
    categories.insert(categories.begin() + position, DateCategory("New"));
    document_->DateCategories().ReceiveDateCategories(categories);
  }

  void DeleteCategory(std::ptrdiff_t position) {
    std::vector<DateCategory> categories =
        document_->DateCategories().Get().Items();
    categories.erase(categories.begin() + position);
    document_->DateCategories().ReceiveDateCategories(categories);
  }

  [[nodiscard]] std::vector<int> DrawnCategories() const {
    std::vector<int> categories;
    for (std::size_t bar = 0; bar < bars_.GetNumberBars(); ++bar) {
      categories.push_back(bars_.GetBar(bar).GetCategory());
    }
    return categories;
  }

  // Everything the consumers show, as text.
  [[nodiscard]] std::vector<std::string> Shown() const {
    std::vector<std::string> shown;
    for (const int category : DrawnCategories()) {
      shown.push_back("bar in " + std::to_string(category));
    }
    for (const auto* table : {table_.findChild<QTableWidget*>(),
                              categories_.findChild<QTableWidget*>()}) {
      for (int row = 0; row < table->rowCount(); ++row) {
        for (int column = 0; column < table->columnCount(); ++column) {
          const QTableWidgetItem* cell = table->item(row, column);
          shown.push_back(
              cell->text().toStdString() +
              cell->data(Qt::UserRole).value<QColor>().name().toStdString());
        }
      }
    }
    const auto* keys = shapes_.findChild<QListWidget*>();
    for (int row = 0; row < keys->count(); ++row) {
      shown.push_back(keys->item(row)->text().toStdString());
    }
    return shown;
  }

 private:
  EventBus bus_;
  LocaleFormatter locale_formatter_{"de_CH"};
  std::optional<application::ProjectDocument> document_;
  DateTablePanel table_{nullptr, locale_formatter_};
  DateCategoriesTablePanel categories_{nullptr};
  ShapeSetupPanel shapes_{nullptr};
  DateEntryBars bars_;
  QObject scope_;
};

struct ShownAfterEdits {
  std::vector<std::string> inserted;
  std::vector<std::string> deleted;

  friend bool operator==(const ShownAfterEdits&,
                         const ShownAfterEdits&) = default;
};

ShownAfterEdits EditCategories(const ConnectionOrder& order) {
  ConnectedInOrder project(order);
  ShownAfterEdits shown;
  project.InsertCategory(2);
  shown.inserted = project.Shown();
  project.DeleteCategory(1);
  shown.deleted = project.Shown();
  return shown;
}

}  // namespace

TEST(DeliveryOrderTest, EntriesAreDrawnInTheirCategoryAfterAnEdit) {
  ConnectedInOrder project({0, 1, 2, 3, 4});

  project.InsertCategory(2);
  EXPECT_EQ(project.DrawnCategories(), (std::vector<int>{0, 1, 3, 4}));
  project.DeleteCategory(1);
  EXPECT_EQ(project.DrawnCategories(), (std::vector<int>{0, 0, 2, 3}));
}

TEST(DeliveryOrderTest, EveryOrderOfConnectionsShowsTheSame) {
  ConnectionOrder order{0, 1, 2, 3, 4};
  const ShownAfterEdits expected = EditCategories(order);

  while (std::ranges::next_permutation(order).found) {
    ASSERT_EQ(EditCategories(order), expected)
        << "connected in the order " << order[0] << order[1] << order[2]
        << order[3] << order[4];
  }
}
