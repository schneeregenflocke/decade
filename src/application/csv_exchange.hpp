#ifndef CSV_EXCHANGE_HPP
#define CSV_EXCHANGE_HPP

#include <QtCore/QObject>
#include <optional>
#include <string>

#include "../domain/csv_import.hpp"
#include "../domain/csv_options.hpp"
#include "../domain/locale_format.hpp"
#include "../domain/state_topics.hpp"
#include "event_bus.hpp"
#include "project_document.hpp"

namespace application {

// Carries the entries of the open project into CSV files and back. An import
// takes two steps: reading a file changes nothing in the project, so what got
// read can be looked at before it replaces the entries.
class CsvExchange {
 public:
  CsvExchange(EventBus& bus, ProjectDocument& document,
              const LocaleFormatter& project_locale);

  ~CsvExchange() = default;
  CsvExchange(const CsvExchange&) = delete;
  CsvExchange& operator=(const CsvExchange&) = delete;
  CsvExchange(CsvExchange&&) = delete;
  CsvExchange& operator=(CsvExchange&&) = delete;

  // The error, display-ready: why the file could not be read. An import that
  // waits then goes on waiting.
  [[nodiscard]] std::optional<std::string> Read(const std::string& file_path);

  // Empty when no file waits.
  [[nodiscard]] const std::optional<PendingCsvImport>& Pending() const;

  // Replaces the entries of the project by the ones that wait. Without any it
  // does nothing: an import is not asked to clear the calendar.
  void Transfer();

  // Another locale reads the waiting file anew.
  void ReceiveOptions(const CsvOptions& options);
  [[nodiscard]] const CsvOptions& Options() const;

  // The title the transfer gives the calendar; empty when it keeps its own.
  [[nodiscard]] std::optional<std::string> TitleAfterTransfer() const;

  [[nodiscard]] std::optional<std::string> Export(
      const std::string& file_path) const;

 private:
  [[nodiscard]] LocaleFormatter FileLocale() const;

  void ParsePending();

  domain::StateBurstTopic& state_burst_topic_;
  domain::PendingCsvImportTopic& pending_topic_;
  ProjectDocument& document_;
  const LocaleFormatter& project_locale_;
  CsvOptions options_;
  // Kept, so that another locale shows the same file and not what became of it
  // on disk.
  std::string pending_text_;
  std::optional<PendingCsvImport> pending_;

  // Declared last, so the connection goes before what it reaches.
  QObject connection_scope_;
};

}  // namespace application

#endif  // CSV_EXCHANGE_HPP
