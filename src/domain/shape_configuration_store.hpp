#ifndef SHAPE_CONFIGURATION_STORE_HPP
#define SHAPE_CONFIGURATION_STORE_HPP

#include <vector>

#include "date_category.hpp"
#include "shape_configuration.hpp"
#include "state_topics.hpp"

// Owns a ShapeConfigSet value and publishes it on the injected topic. It has
// identity -> not copyable. The topic carries the value, so the store needs no
// query delegation.
class ShapeConfigurationStore {
 public:
  explicit ShapeConfigurationStore(domain::ShapeConfigSetTopic& topic);
  ~ShapeConfigurationStore() = default;
  ShapeConfigurationStore(const ShapeConfigurationStore&) = delete;
  ShapeConfigurationStore(ShapeConfigurationStore&&) = delete;
  ShapeConfigurationStore& operator=(const ShapeConfigurationStore&) = delete;
  ShapeConfigurationStore& operator=(ShapeConfigurationStore&&) = delete;

  // A set that knows fewer categories than there are, as a project file without
  // shapes holds it, gets the missing ones in the default colour.
  void ReceiveShapeConfigSet(const ShapeConfigSet& incoming_shape_config_set);

  // Moves the per-category configurations with their categories and publishes
  // the set anew. That is domain knowledge and therefore belongs in the store,
  // not in a panel.
  void ReceiveDateCategories(const std::vector<DateCategory>& date_categories);

  void SendShapeConfigSet();

  [[nodiscard]] const ShapeConfigSet& Get() const;

 private:
  ShapeConfigSet shape_config_set_;
  DateCategories date_categories_;
  domain::ShapeConfigSetTopic& topic_;
  bool emitting_{false};
};
#endif  // SHAPE_CONFIGURATION_STORE_HPP
