#include "unsaved_changes.hpp"

#include <functional>

namespace application {

bool MayLeaveProject(bool has_unsaved_changes,
                     const std::function<UnsavedChangesAnswer()>& ask,
                     const std::function<bool()>& save) {
  if (!has_unsaved_changes) {
    return true;
  }
  switch (ask()) {
    case UnsavedChangesAnswer::kSave:
      return save();
    case UnsavedChangesAnswer::kDiscard:
      return true;
    case UnsavedChangesAnswer::kCancel:
      return false;
  }
  return false;
}

}  // namespace application
