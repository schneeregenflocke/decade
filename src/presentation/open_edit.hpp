#ifndef OPEN_EDIT_HPP
#define OPEN_EDIT_HPP

#include <QtWidgets/QWidget>

// Takes over what stands typed but unconfirmed in the focused field of the
// window — a table cell, a spin box, a line edit — as leaving the field would.
// A menu shortcut leaves the focus where it is, so the edit would miss the
// save.
void CommitOpenEdit(const QWidget& window);

#endif  // OPEN_EDIT_HPP
