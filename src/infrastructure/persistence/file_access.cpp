#include "file_access.hpp"

#include <QtCore/QByteArray>
#include <QtCore/QFile>
#include <QtCore/QFileDevice>
#include <QtCore/QIODevice>
#include <QtCore/QSaveFile>
#include <QtCore/QString>
#include <expected>
#include <optional>
#include <string>

namespace persistence {

std::expected<QByteArray, std::string> ReadFile(const std::string& file_path) {
  QFile file(QString::fromStdString(file_path));
  QByteArray content;
  if (file.open(QIODevice::ReadOnly)) {
    content = file.readAll();
  }
  if (file.error() != QFileDevice::NoError) {
    return std::unexpected("Cannot read " + file_path + ": " +
                           file.errorString().toStdString());
  }
  return content;
}

std::optional<std::string> ReplaceFile(const std::string& file_path,
                                       const QByteArray& content) {
  QSaveFile file(QString::fromStdString(file_path));
  if (!file.open(QIODevice::WriteOnly) ||
      file.write(content) != content.size() || !file.commit()) {
    return "Cannot write " + file_path + ": " +
           file.errorString().toStdString();
  }
  return std::nullopt;
}

}  // namespace persistence
