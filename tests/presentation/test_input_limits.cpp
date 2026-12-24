#include <gtest/gtest.h>

#include <QtCore/QObject>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QWidget>

#include "domain/calendar_config.hpp"
#include "domain/page_setup_config.hpp"
#include "domain/shape_configuration.hpp"
#include "domain/title_config.hpp"
#include "infrastructure/persistence/value_serialization.hpp"
#include "presentation/calendar_panel.hpp"
#include "presentation/page_panel.hpp"
#include "presentation/shape_panel.hpp"
#include "presentation/title_panel.hpp"

// The project file refuses values that cannot be right. A panel that allowed
// one would save a project nobody can open again, so every number field gets
// driven to its limits here, and whatever the panel makes of it has to survive
// the file.
namespace {

template <typename Value>
void ExpectReadable(const Value& value) {
  Value read;
  EXPECT_NO_THROW(persistence::FromJson(persistence::ToJson(value), read));
  EXPECT_EQ(read, value);
}

template <typename Field>
void EnterLimits(const QWidget& panel) {
  for (auto* field : panel.findChildren<Field*>()) {
    field->setValue(field->minimum());
  }
  for (auto* field : panel.findChildren<Field*>()) {
    field->setValue(field->maximum());
  }
}

template <typename Panel, typename Value>
void ExpectReadableLimits(const Panel& panel,
                          void (Panel::*edited)(const Value& value)) {
  int edits = 0;
  const QObject scope;
  QObject::connect(&panel, edited, &scope, [&edits](const Value& value) {
    ++edits;
    ExpectReadable(value);
  });
  EnterLimits<QDoubleSpinBox>(panel);
  EnterLimits<QSpinBox>(panel);
  EXPECT_GT(edits, 0);
}

}  // namespace

TEST(InputLimitsTest, PageSetup) {
  ExpectReadableLimits(PageSetupPanel(nullptr),
                       &PageSetupPanel::PageSetupEdited);
}

TEST(InputLimitsTest, Title) {
  ExpectReadableLimits(TitleSetupPanel(nullptr),
                       &TitleSetupPanel::TitleConfigEdited);
}

TEST(InputLimitsTest, Shapes) {
  ShapeSetupPanel panel(nullptr);
  panel.ReceiveShapeConfigSet(ShapeConfigSet());
  auto* shapes = panel.findChild<QListWidget*>();
  ASSERT_NE(shapes, nullptr);
  shapes->setCurrentRow(0);

  ExpectReadableLimits(panel, &ShapeSetupPanel::ShapeConfigSetEdited);
}

TEST(InputLimitsTest, Calendar) {
  ExpectReadableLimits(CalendarSetupPanel(nullptr),
                       &CalendarSetupPanel::CalendarConfigEdited);
}
