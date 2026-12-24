#ifndef FONT_CONFIG_STORE_HPP
#define FONT_CONFIG_STORE_HPP

#include "font_config.hpp"
#include "state_topics.hpp"

// Owns a FontConfig value and publishes it on the injected topic. Not copyable,
// no serialisation code (that sits non-intrusively in the infrastructure).
class FontConfigStore {
 public:
  FontConfigStore(domain::FontConfigTopic& topic, FontConfig initial);
  ~FontConfigStore() = default;
  FontConfigStore(const FontConfigStore&) = delete;
  FontConfigStore& operator=(const FontConfigStore&) = delete;
  FontConfigStore(FontConfigStore&&) = delete;
  FontConfigStore& operator=(FontConfigStore&&) = delete;

  void ReceiveFontConfig(const FontConfig& incoming_font_config);

  void SendFontConfig();

  [[nodiscard]] const FontConfig& Get() const;

 private:
  FontConfig font_config_;
  domain::FontConfigTopic& topic_;
  bool emitting_{false};
};
#endif  // FONT_CONFIG_STORE_HPP
