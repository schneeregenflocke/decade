#ifndef UNSAVED_CHANGES_HPP
#define UNSAVED_CHANGES_HPP

#include <cstdint>
#include <functional>

namespace application {

enum class UnsavedChangesAnswer : std::uint8_t { kSave, kDiscard, kCancel };

// Whether the open project may go, for another one or for good. It asks only
// when there is something to lose. `save` reports whether the project got
// saved: a cancelled file dialogue or a failed write keeps it open.
[[nodiscard]] bool MayLeaveProject(
    bool has_unsaved_changes, const std::function<UnsavedChangesAnswer()>& ask,
    const std::function<bool()>& save);

}  // namespace application

#endif  // UNSAVED_CHANGES_HPP
