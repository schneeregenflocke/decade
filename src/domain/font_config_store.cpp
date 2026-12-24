#include "font_config_store.hpp"

#include <utility>

#include "detail/reentry_guard.hpp"
#include "font_config.hpp"
#include "state_topics.hpp"

FontConfigStore::FontConfigStore(domain::FontConfigTopic& topic,
                                 FontConfig initial)
    : font_config_(std::move(initial)), topic_(topic) {}

void FontConfigStore::ReceiveFontConfig(
    const FontConfig& incoming_font_config) {
  if (emitting_) {
    return;
  }
  const domain::detail::ScopedReentryFlag guard(emitting_);
  font_config_ = incoming_font_config;
  topic_.Publish(font_config_);
}

void FontConfigStore::SendFontConfig() { topic_.Publish(font_config_); }

const FontConfig& FontConfigStore::Get() const { return font_config_; }
