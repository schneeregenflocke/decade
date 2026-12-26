#include "csv_exchange.hpp"

#include <QtCore/QObject>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>

#include "../domain/csv_import.hpp"
#include "../domain/csv_options.hpp"
#include "../domain/locale_config.hpp"
#include "../domain/locale_format.hpp"
#include "../domain/state_topics.hpp"
#include "../domain/title_config.hpp"
#include "../infrastructure/persistence/csv_io.hpp"
#include "event_bus.hpp"
#include "project_document.hpp"
#include "state_burst.hpp"

namespace application {

CsvExchange::CsvExchange(EventBus& bus, ProjectDocument& document,
                         const LocaleFormatter& project_locale)
    : state_burst_topic_(bus.state_burst),
      pending_topic_(bus.pending_csv_import),
      document_(document),
      project_locale_(project_locale) {
  QObject::connect(&bus.locale_config, &domain::LocaleConfigTopic::Published,
                   &connection_scope_, [this](const LocaleConfig&) {
                     if (options_.LocaleName().empty()) {
                       ParsePending();
                     }
                   });
}

std::optional<std::string> CsvExchange::Read(const std::string& file_path) {
  auto text = persistence::ReadCsvText(file_path);
  if (!text) {
    return text.error();
  }
  pending_text_ = *std::move(text);
  pending_ = PendingCsvImport{.file_path = file_path, .content = {}};
  ParsePending();
  return std::nullopt;
}

const std::optional<PendingCsvImport>& CsvExchange::Pending() const {
  return pending_;
}

void CsvExchange::Transfer() {
  if (!pending_ || pending_->content.entries.empty()) {
    return;
  }
  {
    const StateBurst burst(state_burst_topic_);
    document_.DateEntries().ReceiveDateEntries(pending_->content.entries);
    if (const auto title = TitleAfterTransfer()) {
      TitleConfig title_config = document_.TitleConfiguration().Get();
      title_config.SetTitleText(*title);
      document_.TitleConfiguration().ReceiveTitleConfig(title_config);
    }
  }
  pending_.reset();
  pending_text_.clear();
  pending_topic_.Publish(pending_);
}

void CsvExchange::ReceiveOptions(const CsvOptions& options) {
  const bool other_locale = options.LocaleName() != options_.LocaleName();
  options_ = options;
  if (other_locale) {
    ParsePending();
  }
}

const CsvOptions& CsvExchange::Options() const { return options_; }

std::optional<std::string> CsvExchange::TitleAfterTransfer() const {
  if (!pending_ || !options_.TitleFromFileName()) {
    return std::nullopt;
  }
  return std::filesystem::path(pending_->file_path).stem().string();
}

std::optional<std::string> CsvExchange::Export(
    const std::string& file_path) const {
  return persistence::WriteDateEntriesToCsv(
      file_path, document_.DateEntries().Get().Items(), FileLocale());
}

LocaleFormatter CsvExchange::FileLocale() const {
  return LocaleFormatter(options_.LocaleName().empty()
                             ? project_locale_.LocaleName()
                             : options_.LocaleName());
}

void CsvExchange::ParsePending() {
  if (!pending_) {
    return;
  }
  LocaleFormatter file_locale = FileLocale();
  pending_->content = persistence::ParseDateEntries(pending_text_, file_locale);
  pending_topic_.Publish(pending_);
}

}  // namespace application
