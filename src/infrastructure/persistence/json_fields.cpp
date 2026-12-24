#include "json_fields.hpp"

#include <QtCore/qstringfwd.h>
#include <QtCore/qtypes.h>

#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonValue>
#include <QtCore/QString>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace persistence::json_fields {
namespace {

[[noreturn]] void ThrowNot(QLatin1StringView key, std::string_view expected) {
  throw FormatError('"' + QString(key).toStdString() + "\" is not " +
                    std::string(expected));
}

float FloatFromJson(const QJsonValue& value, QLatin1StringView key) {
  const double number = value.toDouble();
  if (!value.isDouble() ||
      std::abs(number) >
          static_cast<double>(std::numeric_limits<float>::max())) {
    ThrowNot(key, "a number");
  }
  return static_cast<float>(number);
}

QJsonArray ReadArray(const QJsonObject& object, QLatin1StringView key) {
  const QJsonValue value = object.value(key);
  if (value.isUndefined()) {
    return {};
  }
  if (!value.isArray()) {
    ThrowNot(key, "a list");
  }
  return value.toArray();
}

}  // namespace

std::string ItemPlace(QLatin1StringView key, std::size_t index) {
  return QString(key).toStdString() + ", item " + std::to_string(index + 1);
}

int ReadInt(const QJsonObject& object, QLatin1StringView key, int fallback) {
  const QJsonValue value = object.value(key);
  if (value.isUndefined()) {
    return fallback;
  }
  const double number = value.toDouble();
  if (!value.isDouble() || std::trunc(number) != number ||
      number < std::numeric_limits<int>::min() ||
      number > std::numeric_limits<int>::max()) {
    ThrowNot(key, "a whole number");
  }
  return static_cast<int>(number);
}

float ReadFloat(const QJsonObject& object, QLatin1StringView key,
                float fallback) {
  const QJsonValue value = object.value(key);
  return value.isUndefined() ? fallback : FloatFromJson(value, key);
}

bool ReadBool(const QJsonObject& object, QLatin1StringView key, bool fallback) {
  const QJsonValue value = object.value(key);
  if (value.isUndefined()) {
    return fallback;
  }
  if (!value.isBool()) {
    ThrowNot(key, "true or false");
  }
  return value.toBool();
}

std::string ReadString(const QJsonObject& object, QLatin1StringView key,
                       const std::string& fallback) {
  const QJsonValue value = object.value(key);
  if (value.isUndefined()) {
    return fallback;
  }
  if (!value.isString()) {
    ThrowNot(key, "a text");
  }
  return value.toString().toStdString();
}

QJsonObject ReadObject(const QJsonObject& object, QLatin1StringView key) {
  const QJsonValue value = object.value(key);
  if (value.isUndefined()) {
    return {};
  }
  if (!value.isObject()) {
    ThrowNot(key, "an object");
  }
  return value.toObject();
}

std::vector<QJsonObject> ReadObjects(const QJsonObject& object,
                                     QLatin1StringView key) {
  const QJsonArray array = ReadArray(object, key);
  std::vector<QJsonObject> objects;
  objects.reserve(static_cast<std::size_t>(array.size()));
  for (const auto& value : array) {
    if (!value.isObject()) {
      ThrowNot(key, "a list of objects");
    }
    objects.push_back(value.toObject());
  }
  return objects;
}

void ReadFloatsInto(const QJsonObject& object, QLatin1StringView key,
                    std::span<float> floats) {
  if (!object.contains(key)) {
    return;
  }
  const QJsonArray array = ReadArray(object, key);
  if (static_cast<std::size_t>(array.size()) != floats.size()) {
    ThrowNot(key, "a list of " + std::to_string(floats.size()) + " numbers");
  }
  qsizetype index = 0;
  for (float& number : floats) {
    number = FloatFromJson(array.at(index), key);
    ++index;
  }
}

void Require(bool holds, QLatin1StringView key, std::string_view expected) {
  if (!holds) {
    ThrowNot(key, expected);
  }
}

void RequireField(const QJsonObject& object, QLatin1StringView key) {
  if (!object.contains(key)) {
    throw FormatError('"' + QString(key).toStdString() + "\" is missing");
  }
}

QJsonValue FloatToJson(float number) {
  constexpr std::size_t kLongestFloat = 32;
  std::array<char, kLongestFloat> text{};
  char* const begin = text.data();
  const char* const end = std::to_chars(begin, begin + text.size(), number).ptr;
  double shortest = 0.0;
  std::from_chars(begin, end, shortest);
  return shortest;
}

QJsonArray FloatsToJson(std::span<const float> floats) {
  QJsonArray array;
  for (const float number : floats) {
    array.append(FloatToJson(number));
  }
  return array;
}

}  // namespace persistence::json_fields
