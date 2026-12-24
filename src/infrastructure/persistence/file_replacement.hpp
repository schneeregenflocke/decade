#ifndef FILE_REPLACEMENT_HPP
#define FILE_REPLACEMENT_HPP

#include <QtCore/QByteArray>
#include <optional>
#include <string>

namespace persistence {

// Writes beside the target and replaces it once everything is on the disk, so a
// failed write leaves the previous file as it was. The return: empty on
// success, otherwise the display-ready error message.
[[nodiscard]] std::optional<std::string> ReplaceFile(
    const std::string& file_path, const QByteArray& content);

}  // namespace persistence

#endif  // FILE_REPLACEMENT_HPP
