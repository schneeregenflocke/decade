#include "burst_recorder.hpp"

#include <QtCore/QObject>
#include <string>
#include <vector>

#include "application/event_bus.hpp"
#include "domain/calendar_config.hpp"
#include "domain/date_category.hpp"
#include "domain/date_entry.hpp"
#include "domain/font_config.hpp"
#include "domain/locale_config.hpp"
#include "domain/page_setup_config.hpp"
#include "domain/png_export_config.hpp"
#include "domain/shape_configuration.hpp"
#include "domain/state_topics.hpp"
#include "domain/title_config.hpp"

BurstRecorder::BurstRecorder(EventBus& bus) {
  QObject::connect(
      &bus.state_burst, &domain::StateBurstTopic::Published,
      [this](bool open) { events.emplace_back(open ? "open" : "close"); });
  QObject::connect(&bus.date_categories,
                   &domain::DateCategoriesTopic::Published,
                   [this](const std::vector<DateCategory>&) {
                     events.emplace_back("store");
                   });
  QObject::connect(
      &bus.date_entries, &domain::DateEntriesTopic::Published,
      [this](const std::vector<DateEntry>&) { events.emplace_back("store"); });
  QObject::connect(
      &bus.page_setup, &domain::PageSetupTopic::Published,
      [this](const PageSetupConfig&) { events.emplace_back("store"); });
  QObject::connect(&bus.font_config, &domain::FontConfigTopic::Published,
                   [this](const FontConfig&) { events.emplace_back("store"); });
  QObject::connect(
      &bus.locale_config, &domain::LocaleConfigTopic::Published,
      [this](const LocaleConfig&) { events.emplace_back("store"); });
  QObject::connect(
      &bus.title_config, &domain::TitleConfigTopic::Published,
      [this](const TitleConfig&) { events.emplace_back("store"); });
  QObject::connect(
      &bus.shape_config_set, &domain::ShapeConfigSetTopic::Published,
      [this](const ShapeConfigSet&) { events.emplace_back("store"); });
  QObject::connect(
      &bus.calendar_config, &domain::CalendarConfigTopic::Published,
      [this](const CalendarConfig&) { events.emplace_back("store"); });
  QObject::connect(
      &bus.png_export_config, &domain::PngExportConfigTopic::Published,
      [this](const PngExportConfig&) { events.emplace_back("store"); });
}

bool BurstRecorder::EveryStoreInsideOneBracket() const {
  int depth = 0;
  int stores = 0;
  for (const std::string& event : events) {
    if (event == "open") {
      ++depth;
    } else if (event == "close") {
      --depth;
    } else if (depth != 1) {
      return false;
    } else {
      ++stores;
    }
    if (depth < 0) {
      return false;
    }
  }
  return depth == 0 && stores > 0;
}
