#ifndef PROJECT_IO_HPP
#define PROJECT_IO_HPP

// JSON project-file persistence (Infrastructure). CSV import/export lives in
// csv_io.hpp, runtime diagnostics in runtime_info.hpp.

#include <expected>
#include <optional>
#include <string>

#include "../../domain/font_config.hpp"
#include "../../domain/project_content.hpp"

namespace persistence {

// The error in both is display-ready. Neither lets an exception escape — the
// callers sit in Qt event handlers, where a throw would tear the application
// down.
//
// `default_font` stands in where the file names none: the font of the desktop
// is nothing a value can hold as its default.
[[nodiscard]] std::expected<ProjectContent, std::string> ReadProject(
    const std::string& file_path, const FontConfig& default_font = {});

[[nodiscard]] std::optional<std::string> WriteProject(
    const std::string& file_path, const ProjectContent& content);

}  // namespace persistence

#endif  // PROJECT_IO_HPP
