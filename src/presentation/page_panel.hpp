#ifndef PAGE_PANEL_HPP
#define PAGE_PANEL_HPP

#include <QtCore/QPointer>
#include <QtGui/QPageLayout>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QWidget>

#include "../domain/page_setup_config.hpp"

class PageSetupPanel : public QWidget {
  Q_OBJECT

 public:
  explicit PageSetupPanel(QWidget* parent);

  void SendPageSetup();

  void ReceivePageSetup(const PageSetupConfig& page_setup_config);

  void SendDefaultValues();

 signals:
  void PageSetupEdited(const PageSetupConfig& page_setup_config);

 private:
  // The orientation travels through the domain as a plain int and lands in the
  // project file that way (value_serialization.hpp). These two are the whole
  // vocabulary, taken from Qt's enum so there is no second numbering to keep in
  // step. Reading is total: anything that is not landscape counts as portrait,
  // which also makes a default-constructed PageSetupConfig portrait.
  static constexpr int kPortrait = static_cast<int>(QPageLayout::Portrait);
  static constexpr int kLandscape = static_cast<int>(QPageLayout::Landscape);

  static constexpr double kMinPageSizeMm = 1.0;
  static constexpr double kMaxPageSizeMm = 2000.0;

  static PageSetupConfig DefaultPageSetup();

  // The page as the dialogue takes it: QPageSize always reports the paper in
  // portrait, and the orientation is a separate flag.
  [[nodiscard]] QPageLayout PageLayout() const;

  // Takes over what the dialogue changed and nothing else: QPageSize turns a
  // size close to a standard paper into that paper.
  void TakeOverChanges(const QPageLayout& offered, const QPageLayout& accepted);

  void UpdateSpinControls();

  void OpenPageSetupDialog();

  void OnSpinChanged();

  PageSetupConfig page_setup_{DefaultPageSetup()};

  QPointer<QDoubleSpinBox> page_width_spin_;
  QPointer<QDoubleSpinBox> page_height_spin_;

  bool updating_{false};
};
#endif  // PAGE_PANEL_HPP
