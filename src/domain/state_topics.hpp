#ifndef STATE_TOPICS_HPP
#define STATE_TOPICS_HPP

#include <QtCore/QObject>
#include <optional>
#include <string>
#include <vector>

#include "calendar_config.hpp"
#include "calendar_metrics.hpp"
#include "csv_import.hpp"
#include "date_category.hpp"
#include "date_entry.hpp"
#include "date_entry_preview.hpp"
#include "font_config.hpp"
#include "hovered_element.hpp"
#include "locale_config.hpp"
#include "page_setup_config.hpp"
#include "png_export_config.hpp"
#include "scene_snapshot.hpp"
#include "shape_configuration.hpp"
#include "text_edit_view.hpp"
#include "title_config.hpp"

namespace domain {

// The channels a store publishes its state on — the ports in the sense of ports
// and adapters. A store gets its topic injected by reference and publishes on
// it, instead of owning a signal of its own; who owns the topic is the outer
// layer's decision (the EventBus in the application, a local topic in a test).
//
// One class per value, not one template: moc cannot process class templates, so
// a Qt signal has to stand in a concrete QObject. Why that is worth QtCore in
// this layer: AGENTS.md, "Layers", and issue #86.
//
// Each carries the value and nothing else, so consumers keep working with
// copyable value objects. `Publish` exists because Qt asks that a signal be
// emitted by the class declaring it; the emit stays here, and the publisher
// calls a plain method.

class DateEntriesTopic : public QObject {
  Q_OBJECT

 public:
  void Publish(const std::vector<DateEntry>& date_entries);

 signals:
  void Published(const std::vector<DateEntry>& date_entries);
};

class DateCategoriesTopic : public QObject {
  Q_OBJECT

 public:
  void Publish(const std::vector<DateCategory>& date_categories);

 signals:
  void Published(const std::vector<DateCategory>& date_categories);
};

class PageSetupTopic : public QObject {
  Q_OBJECT

 public:
  void Publish(const PageSetupConfig& page_setup);

 signals:
  void Published(const PageSetupConfig& page_setup);
};

class PngExportConfigTopic : public QObject {
  Q_OBJECT

 public:
  void Publish(const PngExportConfig& png_export_config);

 signals:
  void Published(const PngExportConfig& png_export_config);
};

class FontConfigTopic : public QObject {
  Q_OBJECT

 public:
  void Publish(const FontConfig& font_config);

 signals:
  void Published(const FontConfig& font_config);
};

class LocaleConfigTopic : public QObject {
  Q_OBJECT

 public:
  void Publish(const LocaleConfig& locale_config);

 signals:
  void Published(const LocaleConfig& locale_config);
};

class PendingCsvImportTopic : public QObject {
  Q_OBJECT

 public:
  void Publish(const std::optional<PendingCsvImport>& pending);

 signals:
  void Published(const std::optional<PendingCsvImport>& pending);
};

class TitleConfigTopic : public QObject {
  Q_OBJECT

 public:
  void Publish(const TitleConfig& title_config);

 signals:
  void Published(const TitleConfig& title_config);
};

class ShapeConfigSetTopic : public QObject {
  Q_OBJECT

 public:
  void Publish(const ShapeConfigSet& shape_config_set);

 signals:
  void Published(const ShapeConfigSet& shape_config_set);
};

class CalendarConfigTopic : public QObject {
  Q_OBJECT

 public:
  void Publish(const CalendarConfig& calendar_config);

 signals:
  void Published(const CalendarConfig& calendar_config);
};

class CalendarMetricsTopic : public QObject {
  Q_OBJECT

 public:
  void Publish(const CalendarMetrics& calendar_metrics);

 signals:
  void Published(const CalendarMetrics& calendar_metrics);
};

class SceneSnapshotTopic : public QObject {
  Q_OBJECT

 public:
  void Publish(const SceneNodeSnapshot& scene_snapshot);

 signals:
  void Published(const SceneNodeSnapshot& scene_snapshot);
};

class FilePathTopic : public QObject {
  Q_OBJECT

 public:
  void Publish(const std::string& file_path);

 signals:
  void Published(const std::string& file_path);
};

// Whether the project holds changes no file holds yet.
class UnsavedChangesTopic : public QObject {
  Q_OBJECT

 public:
  void Publish(bool unsaved_changes);

 signals:
  void Published(bool unsaved_changes);
};

// What the pointer stands over; empty means nothing.
class HoveredElementTopic : public QObject {
  Q_OBJECT

 public:
  void Publish(const std::optional<HoveredElement>& hovered);

 signals:
  void Published(const std::optional<HoveredElement>& hovered);
};

// Everything drawn under the pointer, the hovered element first and the rest in
// the order they would take its place.
class ElementsAtPointerTopic : public QObject {
  Q_OBJECT

 public:
  void Publish(const std::vector<HoveredElement>& elements);

 signals:
  void Published(const std::vector<HoveredElement>& elements);
};

// The stable paths of the selected scene nodes; empty means nothing is
// selected.
class NodePathsTopic : public QObject {
  Q_OBJECT

 public:
  void Publish(const std::vector<std::string>& node_paths);

 signals:
  void Published(const std::vector<std::string>& node_paths);
};

// Where a dragged entry stands for now. The drag ends with the entries
// published anew, or with a preview of the period the entry still has.
class DateEntryPreviewTopic : public QObject {
  Q_OBJECT

 public:
  void Publish(const DateEntryPreview& preview);

 signals:
  void Published(const DateEntryPreview& preview);
};

// What is to be seen of a running edit; empty means none.
class TextEditTopic : public QObject {
  Q_OBJECT

 public:
  void Publish(const std::optional<TextEditView>& text_edit);

 signals:
  void Published(const std::optional<TextEditView>& text_edit);
};

// The one topic that carries no state but a bracket around it: true opens a
// burst of changes, false closes it.
class StateBurstTopic : public QObject {
  Q_OBJECT

 public:
  void Publish(bool open);

 signals:
  void Published(bool open);
};

}  // namespace domain

#endif  // STATE_TOPICS_HPP
