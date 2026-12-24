#include "open_edit.hpp"

#include <QtCore/Qt>
#include <QtWidgets/QWidget>

void CommitOpenEdit(const QWidget& window) {
  QWidget* field = window.focusWidget();
  if (field == nullptr) {
    return;
  }
  field->clearFocus();
  // A cell editor is gone by now, and the focus goes back to its table.
  while (field != nullptr &&
         (!field->isVisible() || field->focusPolicy() == Qt::NoFocus)) {
    field = field->parentWidget();
  }
  if (field != nullptr) {
    field->setFocus();
  }
}
