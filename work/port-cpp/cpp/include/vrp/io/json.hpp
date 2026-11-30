#pragma once

#include <filesystem>
#include <map>
#include <memory>
#include <ostream>
#include <string>
#include <vector>

namespace vrp::io {

// Small JSON reader/writer for config files and result artifacts. The port pulls in no third-party
// JSON dependency; the supported subset is exactly what these files use: objects, arrays, numbers,
// strings, true/false, and nesting.
class JsonValue {
 public:
  enum class Type { Null, Boolean, Number, String, Array, Object };

  JsonValue() = default;
  static JsonValue make_number(double value);
  static JsonValue make_bool(bool value);
  static JsonValue make_string(std::string value);
  static JsonValue make_array(std::vector<JsonValue> values);
  static JsonValue make_object(std::vector<std::pair<std::string, JsonValue>> fields);

  Type type() const { return type_; }
  bool is_object() const { return type_ == Type::Object; }
  bool is_array() const { return type_ == Type::Array; }

  bool contains(const std::string& key) const;
  const JsonValue& at(const std::string& key) const;                 // Null when absent
  const std::vector<JsonValue>& items() const;
  const std::vector<std::pair<std::string, JsonValue>>& fields() const { return object_; }

  double as_double(double fallback = 0.0) const;
  int as_int(int fallback = 0) const;
  bool as_bool(bool fallback = false) const;
  std::string as_string(const std::string& fallback = "") const;

  std::string dump(int indent = 2) const;

  void write(std::ostream& out, int indent, int depth) const;

 private:
  Type type_ = Type::Null;
  bool boolean_ = false;
  double number_ = 0.0;
  std::string string_;
  std::vector<JsonValue> array_;
  std::vector<std::pair<std::string, JsonValue>> object_;
};

// Throws std::runtime_error with a line/column hint on malformed input.
JsonValue parse_json(const std::string& text);
JsonValue parse_json_file(const std::filesystem::path& path);

std::string render_json(const JsonValue& value, int indent = 2);

}  // namespace vrp::io
