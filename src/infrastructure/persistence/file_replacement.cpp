#include "file_replacement.hpp"

#include <QtCore/QByteArray>
#include <QtCore/QIODevice>
#include <QtCore/QSaveFile>
#include <QtCore/QString>
#include <optional>
#include <string>

namespace persistence {

std::optional<std::string> ReplaceFile(const std::string& file_path,
                                       const QByteArray& content) {
  QSaveFile file(QString::fromStdString(file_path));
  if (!file.open(QIODevice::WriteOnly)) {
    return "Cannot open file for writing: " + file_path;
  }
  if (file.write(content) != content.size() || !file.commit()) {
    return "Writing to " + file_path + " failed.";
  }
  return std::nullopt;
}

}  // namespace persistence
