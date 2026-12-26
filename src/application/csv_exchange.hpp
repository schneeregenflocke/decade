#ifndef CSV_EXCHANGE_HPP
#define CSV_EXCHANGE_HPP

#include <expected>
#include <optional>
#include <string>

#include "../domain/csv_options.hpp"
#include "../domain/locale_format.hpp"
#include "../domain/state_topics.hpp"
#include "event_bus.hpp"
#include "project_document.hpp"

namespace application {

// Carries the entries of the open project into CSV files and back.
class CsvExchange {
 public:
  CsvExchange(EventBus& bus, ProjectDocument& document,
              LocaleFormatter& locale_formatter);

  // Replaces the entries. The error: why the file was not imported, and the
  // document stays as it was — also for a file without a single entry, because
  // clearing the calendar is nothing an import gets asked for. The value: a
  // notice about rows that were left out, if there were any. Both are
  // display-ready.
  [[nodiscard]] std::expected<std::optional<std::string>, std::string> Import(
      const std::string& file_path);

  void ReceiveOptions(const CsvOptions& options);

  [[nodiscard]] std::optional<std::string> Export(
      const std::string& file_path) const;

 private:
  domain::StateBurstTopic& state_burst_topic_;
  ProjectDocument& document_;
  LocaleFormatter& locale_formatter_;
  CsvOptions options_;
};

}  // namespace application

#endif  // CSV_EXCHANGE_HPP
