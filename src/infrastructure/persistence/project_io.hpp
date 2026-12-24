#ifndef PROJECT_IO_HPP
#define PROJECT_IO_HPP

// JSON project-file persistence (Infrastructure). CSV import/export lives in
// csv_io.hpp, runtime diagnostics in runtime_info.hpp.

#include <expected>
#include <optional>
#include <string>

#include "../../domain/project_content.hpp"

namespace persistence {

// The error in both is display-ready. Neither lets an exception escape — the
// callers sit in Qt event handlers, where a throw would tear the application
// down.
[[nodiscard]] std::expected<ProjectContent, std::string> ReadProject(
    const std::string& file_path);

[[nodiscard]] std::optional<std::string> WriteProject(
    const std::string& file_path, const ProjectContent& content);

}  // namespace persistence

#endif  // PROJECT_IO_HPP
