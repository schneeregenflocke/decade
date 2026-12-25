#ifndef INTERACTION_TOPICS_HPP
#define INTERACTION_TOPICS_HPP

#include <QtCore/QObject>

#include "graphics/pick_id.hpp"

namespace application {

// A double click on an element: please edit this one. It stands here rather
// than beside the state topics in the domain because it carries a PickId — an
// infrastructure type the domain may not know. Producer and consumer both sit
// in this layer, so nothing is lost by it.
class EditRequestTopic : public QObject {
  Q_OBJECT

 public:
  void Publish(const PickId& picked);

 signals:
  void Published(const PickId& picked);
};

}  // namespace application

#endif  // INTERACTION_TOPICS_HPP
