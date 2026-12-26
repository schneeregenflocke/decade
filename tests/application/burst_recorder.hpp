#ifndef BURST_RECORDER_HPP
#define BURST_RECORDER_HPP

#include <string>
#include <vector>

#include "application/event_bus.hpp"

// Records the burst bracket together with the store publishes it encloses, in
// the order they arrive. That order is the whole point: a consumer may only
// see the stores inside one open bracket.
struct BurstRecorder {
  std::vector<std::string> events;

  explicit BurstRecorder(EventBus& bus);

  [[nodiscard]] bool EveryStoreInsideOneBracket() const;
};

#endif  // BURST_RECORDER_HPP
