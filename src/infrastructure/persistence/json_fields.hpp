#ifndef JSON_FIELDS_HPP
#define JSON_FIELDS_HPP

#include <QtCore/qstringfwd.h>

#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonValue>
#include <array>
#include <cstddef>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

// Reading and writing single JSON fields. A field the object does not carry
// yields the fallback, so a file from another version stays readable; a field
// of the wrong type throws, because its value would otherwise get lost with the
// next save.
namespace persistence::json_fields {

class FormatError : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

// Runs `read` and puts `place` in front of what it complains about, so whoever
// edited the file by hand finds the spot.
template <typename Read>
void ReadAt(const std::string& place, Read read) {
  try {
    read();
  } catch (const FormatError& error) {
    throw FormatError(place + ": " + error.what());
  }
}

// The entries of a list count from 1.
[[nodiscard]] std::string ItemPlace(QLatin1StringView key, std::size_t index);

[[nodiscard]] int ReadInt(const QJsonObject& object, QLatin1StringView key,
                          int fallback);

[[nodiscard]] float ReadFloat(const QJsonObject& object, QLatin1StringView key,
                              float fallback);

[[nodiscard]] bool ReadBool(const QJsonObject& object, QLatin1StringView key,
                            bool fallback);

[[nodiscard]] std::string ReadString(const QJsonObject& object,
                                     QLatin1StringView key,
                                     const std::string& fallback);

[[nodiscard]] QJsonObject ReadObject(const QJsonObject& object,
                                     QLatin1StringView key);

[[nodiscard]] std::vector<QJsonObject> ReadObjects(const QJsonObject& object,
                                                   QLatin1StringView key);

// Fills `floats` in place and leaves it alone when the field is absent. The
// count has to match.
void ReadFloatsInto(const QJsonObject& object, QLatin1StringView key,
                    std::span<float> floats);

template <std::size_t kCount>
[[nodiscard]] std::array<float, kCount> ReadFloats(
    const QJsonObject& object, QLatin1StringView key,
    std::array<float, kCount> fallback) {
  ReadFloatsInto(object, key, fallback);
  return fallback;
}

// Throws that `key` is not what was `expected`, unless `holds`.
void Require(bool holds, QLatin1StringView key, std::string_view expected);

// For a field no fallback can stand in for.
void RequireField(const QJsonObject& object, QLatin1StringView key);

// The shortest decimal that reads back as the same float: 0.7, where the plain
// widening to double would write 0.699999988079071.
[[nodiscard]] QJsonValue FloatToJson(float number);

[[nodiscard]] QJsonArray FloatsToJson(std::span<const float> floats);

}  // namespace persistence::json_fields

#endif  // JSON_FIELDS_HPP
