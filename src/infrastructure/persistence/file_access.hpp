#ifndef FILE_ACCESS_HPP
#define FILE_ACCESS_HPP

#include <QtCore/QByteArray>
#include <expected>
#include <optional>
#include <string>

namespace persistence {

// The error in both is display-ready and names the file and the system's
// reason.
[[nodiscard]] std::expected<QByteArray, std::string> ReadFile(
    const std::string& file_path);

// Writes beside the target and replaces it once everything is on the disk, so a
// failed write leaves the previous file as it was.
[[nodiscard]] std::optional<std::string> ReplaceFile(
    const std::string& file_path, const QByteArray& content);

}  // namespace persistence

#endif  // FILE_ACCESS_HPP
