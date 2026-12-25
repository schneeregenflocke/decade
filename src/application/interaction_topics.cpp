#include "interaction_topics.hpp"

#include <QtCore/qtmetamacros.h>

#include "graphics/pick_id.hpp"

namespace application {

void EditRequestTopic::Publish(const PickId& picked) { emit Published(picked); }

}  // namespace application
