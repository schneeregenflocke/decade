#include "csv_exchange.hpp"

#include <algorithm>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "../domain/csv_options.hpp"
#include "../domain/locale_format.hpp"
#include "../domain/title_config.hpp"
#include "../infrastructure/persistence/csv_io.hpp"
#include "event_bus.hpp"
#include "project_document.hpp"
#include "state_burst.hpp"

namespace application {

namespace {

std::string RejectedRowsNotice(const std::vector<int>& rows) {
  constexpr std::size_t kListedRows = 10;
  std::string notice = "Rows without a valid period were left out: ";
  for (std::size_t index = 0; index < std::min(rows.size(), kListedRows);
       ++index) {
    notice += (index == 0 ? "" : ", ") + std::to_string(rows[index]);
  }
  if (rows.size() > kListedRows) {
    notice += " and " + std::to_string(rows.size() - kListedRows) + " more";
  }
  return notice;
}

}  // namespace

CsvExchange::CsvExchange(EventBus& bus, ProjectDocument& document,
                         LocaleFormatter& locale_formatter)
    : state_burst_topic_(bus.state_burst),
      document_(document),
      locale_formatter_(locale_formatter) {}

std::expected<std::optional<std::string>, std::string> CsvExchange::Import(
    const std::string& file_path) {
  const auto read =
      persistence::ReadDateEntriesFromCsv(file_path, locale_formatter_);
  if (!read) {
    return std::unexpected(read.error());
  }
  if (read->entries.empty()) {
    return std::unexpected("No row holds a valid period: " + file_path);
  }

  const StateBurst burst(state_burst_topic_);
  document_.DateEntries().ReceiveDateEntries(read->entries);

  if (options_.TitleFromFileName()) {
    TitleConfig title_config = document_.TitleConfiguration().Get();
    title_config.SetTitleText(std::filesystem::path(file_path).stem().string());
    document_.TitleConfiguration().ReceiveTitleConfig(title_config);
  }
  if (read->rejected_rows.empty()) {
    return std::nullopt;
  }
  return RejectedRowsNotice(read->rejected_rows);
}

void CsvExchange::ReceiveOptions(const CsvOptions& options) {
  options_ = options;
}

std::optional<std::string> CsvExchange::Export(
    const std::string& file_path) const {
  return persistence::WriteDateEntriesToCsv(
      file_path, document_.DateEntries().Get().Items(), locale_formatter_);
}

}  // namespace application
