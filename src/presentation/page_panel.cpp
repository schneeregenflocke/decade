#include "page_panel.hpp"

#include <QtCore/qtmetamacros.h>

#include <QtCore/QMarginsF>
#include <QtCore/QPointer>
#include <QtCore/QSizeF>
#include <QtCore/QtTypes>
#include <QtGui/QPageLayout>
#include <QtGui/QPageSize>
#include <QtPrintSupport/QPageSetupDialog>
#include <QtPrintSupport/QPrinter>
#include <QtWidgets/QDialog>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>
#include <array>

#include "../domain/page_setup_config.hpp"
#include "make_owned.hpp"

PageSetupPanel::PageSetupPanel(QWidget* parent) : QWidget(parent) {
  constexpr int kBorderPx = 5;

  auto* page_setup_button = MakeOwned<QPushButton>("Page Setup...", this);

  page_width_spin_ = MakeOwned<QDoubleSpinBox>(this);
  page_width_spin_->setRange(kMinPageSizeMm, kMaxPageSizeMm);
  page_height_spin_ = MakeOwned<QDoubleSpinBox>(this);
  page_height_spin_->setRange(kMinPageSizeMm, kMaxPageSizeMm);

  auto* form_layout = MakeOwned<QFormLayout>();
  form_layout->addRow("Width", page_width_spin_.data());
  form_layout->addRow("Height", page_height_spin_.data());

  auto* vertical_layout = MakeOwned<QVBoxLayout>();
  vertical_layout->setContentsMargins(kBorderPx, kBorderPx, kBorderPx,
                                      kBorderPx);
  vertical_layout->addWidget(page_setup_button);
  vertical_layout->addLayout(form_layout);
  setLayout(vertical_layout);

  UpdateSpinControls();

  connect(page_setup_button, &QPushButton::clicked, this,
          [this] { OpenPageSetupDialog(); });
  connect(page_width_spin_.data(), &QDoubleSpinBox::valueChanged, this,
          [this](double) { OnSpinChanged(); });
  connect(page_height_spin_.data(), &QDoubleSpinBox::valueChanged, this,
          [this](double) { OnSpinChanged(); });
}

void PageSetupPanel::SendPageSetup() { emit PageSetupEdited(page_setup_); }

void PageSetupPanel::ReceivePageSetup(
    const PageSetupConfig& page_setup_config) {
  page_setup_ = page_setup_config;
  UpdateSpinControls();
}

void PageSetupPanel::SendDefaultValues() { SendPageSetup(); }

PageSetupConfig PageSetupPanel::DefaultPageSetup() {
  constexpr std::array<float, 2> kLandscapeA4Mm{297.0F, 210.0F};
  constexpr float kMarginMm = 15.0F;

  PageSetupConfig page_setup;
  page_setup.SetSize(kLandscapeA4Mm);
  page_setup.SetMargins({kMarginMm, kMarginMm, kMarginMm, kMarginMm});
  page_setup.SetOrientation(kLandscape);
  return page_setup;
}

QPageLayout PageSetupPanel::PageLayout() const {
  const bool landscape = page_setup_.Orientation() == kLandscape;
  const auto [width, height] = page_setup_.Size();
  const QSizeF size(static_cast<qreal>(width), static_cast<qreal>(height));
  const auto [left, bottom, right, top] = page_setup_.Margins();
  return {QPageSize(landscape ? size.transposed() : size, QPageSize::Millimeter,
                    {}, QPageSize::ExactMatch),
          landscape ? QPageLayout::Landscape : QPageLayout::Portrait,
          QMarginsF(static_cast<qreal>(left), static_cast<qreal>(top),
                    static_cast<qreal>(right), static_cast<qreal>(bottom)),
          QPageLayout::Millimeter};
}

void PageSetupPanel::TakeOverChanges(const QPageLayout& offered,
                                     const QPageLayout& accepted) {
  if (accepted.pageSize() != offered.pageSize()) {
    // The full rectangle has the orientation applied.
    const QSizeF size = accepted.fullRect(QPageLayout::Millimeter).size();
    page_setup_.SetSize(
        {static_cast<float>(size.width()), static_cast<float>(size.height())});
  } else if (accepted.orientation() != offered.orientation()) {
    const auto [width, height] = page_setup_.Size();
    page_setup_.SetSize({height, width});
  }
  page_setup_.SetOrientation(accepted.orientation() == QPageLayout::Landscape
                                 ? kLandscape
                                 : kPortrait);
  const QMarginsF margins = accepted.margins(QPageLayout::Millimeter);
  if (margins != offered.margins(QPageLayout::Millimeter)) {
    page_setup_.SetMargins({
        static_cast<float>(margins.left()),
        static_cast<float>(margins.bottom()),
        static_cast<float>(margins.right()),
        static_cast<float>(margins.top()),
    });
  }
}

void PageSetupPanel::UpdateSpinControls() {
  const auto [width, height] = page_setup_.Size();

  updating_ = true;
  page_width_spin_->setValue(static_cast<double>(width));
  page_height_spin_->setValue(static_cast<double>(height));
  updating_ = false;
}

void PageSetupPanel::OpenPageSetupDialog() {
  // The printer exists for the dialogue alone: QPageSetupDialog takes one,
  // while the panel's state is the page setup. Constructing it on demand
  // keeps the printing subsystem out of the startup path. As a PDF printer it
  // takes every paper and margin; the default printer of the machine would cut
  // the page down to what it can print.
  QPrinter printer(QPrinter::HighResolution);
  printer.setOutputFormat(QPrinter::PdfFormat);
  const QPageLayout offered = PageLayout();
  printer.setPageLayout(offered);

  QPageSetupDialog dialog(&printer, this);
  if (dialog.exec() != QDialog::Accepted) {
    return;
  }
  TakeOverChanges(offered, printer.pageLayout());
  UpdateSpinControls();
  SendPageSetup();
}

void PageSetupPanel::OnSpinChanged() {
  if (updating_) {
    return;
  }
  page_setup_.SetSize({
      static_cast<float>(page_width_spin_->value()),
      static_cast<float>(page_height_spin_->value()),
  });
  SendPageSetup();
}
