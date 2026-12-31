#include <gtest/gtest.h>

#include <QtCore/QObject>
#include <glm/vec2.hpp>
#include <optional>
#include <string>
#include <vector>

#include "application/calendar/interaction_controller.hpp"
#include "application/interaction_topics.hpp"
#include "domain/hovered_element.hpp"
#include "domain/state_topics.hpp"
#include "graphics/pick_id.hpp"

namespace {

using Gesture = InteractionController::Gesture;

// Two bars side by side on the x axis, a node of two cells beyond them,
// nothing elsewhere. A bar's path is "entry <index>", and
// the page lies behind it.
constexpr glm::vec2 kFirstBar{0.5F, 0.0F};
constexpr glm::vec2 kSecondBar{1.5F, 0.0F};
constexpr glm::vec2 kFirstCell{2.5F, 0.0F};
constexpr glm::vec2 kSecondCell{3.5F, 0.0F};
constexpr glm::vec2 kNothing{5.0F, 0.0F};

const HoveredElement kPage{.node_path = "page", .box = 0};

// The controller wired to its topics the way app_binder does it, the selection
// topic fed back into the controller included.
struct ControllerFixture {
  domain::HoveredElementTopic hovered_topic;
  domain::ElementsAtPointerTopic at_pointer_topic;
  domain::NodePathsTopic selected_topic;
  application::EditRequestTopic edit_topic;
  InteractionController controller{hovered_topic, at_pointer_topic,
                                   selected_topic, edit_topic};
  std::optional<std::vector<std::string>> published;
  std::vector<std::optional<HoveredElement>> hovers;
  std::vector<std::vector<HoveredElement>> at_pointer;

  ControllerFixture() {
    controller.SetPickSource([](glm::vec2 point) -> std::optional<PickId> {
      if (point.x >= 0.0F && point.x < 2.0F) {
        return PickId{.kind = PickId::Kind::kBar,
                      .index = static_cast<std::size_t>(point.x)};
      }
      return std::nullopt;
    });
    controller.SetElementSource(
        [](glm::vec2 point) -> std::vector<HoveredElement> {
          if (point == kNothing) {
            return {};
          }
          const auto index = static_cast<std::size_t>(point.x);
          if (index < 2) {
            return {
                HoveredElement{.node_path = "entry " + std::to_string(index),
                               .box = std::nullopt},
                kPage};
          }
          return {HoveredElement{.node_path = "cells", .box = index - 2}};
        });
    QObject::connect(&hovered_topic, &domain::HoveredElementTopic::Published,
                     [this](const std::optional<HoveredElement>& hovered) {
                       hovers.push_back(hovered);
                     });
    QObject::connect(&at_pointer_topic,
                     &domain::ElementsAtPointerTopic::Published,
                     [this](const std::vector<HoveredElement>& elements) {
                       at_pointer.push_back(elements);
                     });
    QObject::connect(&selected_topic, &domain::NodePathsTopic::Published,
                     [this](const std::vector<std::string>& paths) {
                       published = paths;
                       controller.ReceiveSelectedNodes(paths);
                     });
  }
};

using Paths = std::vector<std::string>;

}  // namespace

TEST(InteractionControllerTest, AClickSelectsTheHitBarAlone) {
  ControllerFixture fixture;
  fixture.controller.OnClick(kFirstBar, Gesture::kReplace);
  fixture.controller.OnClick(kSecondBar, Gesture::kReplace);

  EXPECT_EQ(fixture.published, Paths{"entry 1"});
}

TEST(InteractionControllerTest, AShiftClickAddsABarToTheSelection) {
  ControllerFixture fixture;
  fixture.controller.OnClick(kFirstBar, Gesture::kReplace);
  fixture.controller.OnClick(kSecondBar, Gesture::kExtend);

  EXPECT_EQ(fixture.published, (Paths{"entry 0", "entry 1"}));
}

TEST(InteractionControllerTest, AShiftClickOnASelectedBarTakesItOut) {
  ControllerFixture fixture;
  fixture.controller.OnClick(kFirstBar, Gesture::kReplace);
  fixture.controller.OnClick(kSecondBar, Gesture::kExtend);
  fixture.controller.OnClick(kFirstBar, Gesture::kExtend);

  EXPECT_EQ(fixture.published, Paths{"entry 1"});
}

TEST(InteractionControllerTest, AShiftClickStartsFromASelectionMadeElsewhere) {
  ControllerFixture fixture;
  fixture.selected_topic.Publish({"entry 0"});
  fixture.controller.OnClick(kSecondBar, Gesture::kExtend);

  EXPECT_EQ(fixture.published, (Paths{"entry 0", "entry 1"}));
}

TEST(InteractionControllerTest, AClickOnASelectedBarTakesThatOneOut) {
  ControllerFixture fixture;
  fixture.selected_topic.Publish({"entry 0", "entry 1"});
  fixture.controller.OnClick(kFirstBar, Gesture::kReplace);
  EXPECT_EQ(fixture.published, Paths{"entry 1"});

  fixture.controller.OnClick(kSecondBar, Gesture::kReplace);
  EXPECT_EQ(fixture.published, Paths{});
}

// The selection knows nodes, not their boxes.
TEST(InteractionControllerTest, AClickOnACellSelectsItsNode) {
  ControllerFixture fixture;
  fixture.controller.OnClick(kFirstCell, Gesture::kReplace);
  EXPECT_EQ(fixture.published, Paths{"cells"});

  fixture.controller.OnClick(kSecondCell, Gesture::kReplace);
  EXPECT_EQ(fixture.published, Paths{});
}

TEST(InteractionControllerTest, AClickNamesWhatItSelected) {
  ControllerFixture fixture;

  EXPECT_EQ(fixture.controller.OnClick(kSecondBar, Gesture::kReplace),
            "entry 1");
  EXPECT_EQ(fixture.controller.OnClick(kSecondBar, Gesture::kReplace),
            std::nullopt);
  EXPECT_EQ(fixture.controller.OnClick(kNothing, Gesture::kReplace),
            std::nullopt);
}

TEST(InteractionControllerTest, ADoubleClickOnABarIsLeftOver) {
  ControllerFixture fixture;

  EXPECT_FALSE(fixture.controller.OnDoubleClick(kFirstBar));
}

TEST(InteractionControllerTest, AClickOnNothingClearsTheSelection) {
  ControllerFixture fixture;
  fixture.controller.OnClick(kFirstBar, Gesture::kReplace);
  fixture.controller.OnClick(kNothing, Gesture::kReplace);

  EXPECT_EQ(fixture.published, Paths{});
}

TEST(InteractionControllerTest, AShiftClickOnNothingKeepsTheSelection) {
  ControllerFixture fixture;
  fixture.controller.OnClick(kFirstBar, Gesture::kReplace);
  fixture.controller.OnClick(kNothing, Gesture::kExtend);

  EXPECT_EQ(fixture.published, Paths{"entry 0"});
}

// Regression: the last bar stayed highlighted once the pointer had left the
// canvas.
TEST(InteractionControllerTest, LeavingTheCanvasEndsTheHover) {
  ControllerFixture fixture;
  fixture.controller.OnPointerMove(kFirstBar);
  fixture.controller.OnPointerLeave();
  fixture.controller.OnPointerMove(kFirstBar);

  const HoveredElement bar{.node_path = "entry 0", .box = std::nullopt};
  EXPECT_EQ(fixture.hovers, (std::vector<std::optional<HoveredElement>>{
                                bar, std::nullopt, bar}));
}

TEST(InteractionControllerTest, EveryBoxOfANodeIsAHoverOfItsOwn) {
  ControllerFixture fixture;
  fixture.controller.OnPointerMove({2.2F, 0.0F});
  fixture.controller.OnPointerMove({2.8F, 0.0F});
  fixture.controller.OnPointerMove(kSecondCell);

  EXPECT_EQ(fixture.hovers,
            (std::vector<std::optional<HoveredElement>>{
                HoveredElement{.node_path = "cells", .box = 0},
                HoveredElement{.node_path = "cells", .box = 1}}));
}

TEST(InteractionControllerTest, EverythingUnderThePointerIsReportedInOrder) {
  ControllerFixture fixture;
  fixture.controller.OnPointerMove(kFirstBar);
  fixture.controller.OnPointerMove(kFirstBar);
  fixture.controller.OnPointerLeave();

  const HoveredElement bar{.node_path = "entry 0", .box = std::nullopt};
  EXPECT_EQ(fixture.at_pointer,
            (std::vector<std::vector<HoveredElement>>{{bar, kPage}, {}}));
}

TEST(InteractionControllerTest, WhatChangesBehindTheHoverLeavesTheHoverAlone) {
  ControllerFixture fixture;
  std::vector<HoveredElement> drawn{kPage};
  fixture.controller.SetElementSource([&drawn](glm::vec2) { return drawn; });
  fixture.controller.OnPointerMove(kNothing);
  drawn.push_back({.node_path = "behind", .box = 0});
  fixture.controller.OnPointerMove(kNothing);

  EXPECT_EQ(fixture.at_pointer.size(), 2U);
  EXPECT_EQ(fixture.hovers, std::vector<std::optional<HoveredElement>>{kPage});
}

TEST(InteractionControllerTest, LeavingWithoutAHoverPublishesNothing) {
  ControllerFixture fixture;
  fixture.controller.OnPointerMove(kNothing);
  fixture.controller.OnPointerLeave();

  EXPECT_TRUE(fixture.hovers.empty());
}
