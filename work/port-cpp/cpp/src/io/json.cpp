#include "vrp/io/json.hpp"

#include <cctype>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace vrp::io {
namespace {

struct Parser {
  const std::string& text;
  std::size_t pos = 0;

  explicit Parser(const std::string& source) : text(source) {}

  [[noreturn]] void fail(const std::string& message) const {
    std::size_t line = 1;
    std::size_t column = 1;
    for (std::size_t i = 0; i < pos && i < text.size(); ++i) {
      if (text[i] == '\n') {
        ++line;
        column = 1;
      } else {
        ++column;
      }
    }
    throw std::runtime_error("JSON " + message + " at line " + std::to_string(line) + ", column " +
                             std::to_string(column));
  }

  void skip_whitespace() {
    while (pos < text.size() && std::isspace(static_cast<unsigned char>(text[pos]))) ++pos;
  }

  char peek() {
    skip_whitespace();
    if (pos >= text.size()) fail("unexpected end of input");
    return text[pos];
  }

  JsonValue parse_value() {
    const char c = peek();
    if (c == '{') return parse_object();
    if (c == '[') return parse_array();
    if (c == '"') return parse_string();
    if (c == 't' || c == 'f') return parse_bool();
    if (c == 'n') {
      expect_literal("null");
      return JsonValue();
    }
    return parse_number();
  }

  void expect_literal(const char* literal) {
    const std::size_t length = std::string(literal).size();
    if (text.compare(pos, length, literal) != 0) fail(std::string("expected ") + literal);
    pos += length;
  }

  JsonValue parse_bool() {
    if (text[pos] == 't') {
      expect_literal("true");
      return JsonValue::make_bool(true);
    }
    expect_literal("false");
    return JsonValue::make_bool(false);
  }

  JsonValue parse_number() {
    skip_whitespace();
    const std::size_t start = pos;
    if (pos < text.size() && (text[pos] == '-' || text[pos] == '+')) ++pos;
    while (pos < text.size() && (std::isdigit(static_cast<unsigned char>(text[pos])) || text[pos] == '.' ||
                                 text[pos] == 'e' || text[pos] == 'E' || text[pos] == '-' || text[pos] == '+')) {
      ++pos;
    }
    if (start == pos) fail("expected a number");
    try {
      return JsonValue::make_number(std::stod(text.substr(start, pos - start)));
    } catch (const std::exception&) {
      fail("malformed number");
    }
  }

  JsonValue parse_string() {
    skip_whitespace();
    if (text[pos] != '"') fail("expected a string");
    ++pos;
    std::string value;
    while (pos < text.size() && text[pos] != '"') {
      if (text[pos] == '\\') {
        ++pos;
        if (pos >= text.size()) fail("unterminated escape");
        switch (text[pos]) {
          case 'n': value += '\n'; break;
          case 't': value += '\t'; break;
          case '"': value += '"'; break;
          case '\\': value += '\\'; break;
          case '/': value += '/'; break;
          default: value += text[pos]; break;
        }
      } else {
        value += text[pos];
      }
      ++pos;
    }
    if (pos >= text.size()) fail("unterminated string");
    ++pos;
    return JsonValue::make_string(value);
  }

  JsonValue parse_object() {
    ++pos;   // '{'
    std::vector<std::pair<std::string, JsonValue>> fields;
    if (peek() == '}') {
      ++pos;
      return JsonValue::make_object(fields);
    }
    while (true) {
      JsonValue key = parse_string();
      if (peek() != ':') fail("expected ':'");
      ++pos;
      fields.emplace_back(key.as_string(), parse_value());
      const char c = peek();
      if (c == ',') {
        ++pos;
        continue;
      }
      if (c == '}') {
        ++pos;
        break;
      }
      fail("expected ',' or '}'");
    }
    return JsonValue::make_object(fields);
  }

  JsonValue parse_array() {
    ++pos;   // '['
    std::vector<JsonValue> items;
    if (peek() == ']') {
      ++pos;
      return JsonValue::make_array(items);
    }
    while (true) {
      items.push_back(parse_value());
      const char c = peek();
      if (c == ',') {
        ++pos;
        continue;
      }
      if (c == ']') {
        ++pos;
        break;
      }
      fail("expected ',' or ']'");
    }
    return JsonValue::make_array(items);
  }
};

std::string escape(const std::string& value) {
  std::string out;
  out.reserve(value.size() + 2);
  for (const char c : value) {
    if (c == '"' || c == '\\') {
      out += '\\';
      out += c;
    } else if (c == '\n') {
      out += "\\n";
    } else {
      out += c;
    }
  }
  return out;
}

}  // namespace

JsonValue JsonValue::make_number(double value) {
  JsonValue out;
  out.type_ = Type::Number;
  out.number_ = value;
  return out;
}

JsonValue JsonValue::make_bool(bool value) {
  JsonValue out;
  out.type_ = Type::Boolean;
  out.boolean_ = value;
  return out;
}

JsonValue JsonValue::make_string(std::string value) {
  JsonValue out;
  out.type_ = Type::String;
  out.string_ = std::move(value);
  return out;
}

JsonValue JsonValue::make_array(std::vector<JsonValue> values) {
  JsonValue out;
  out.type_ = Type::Array;
  out.array_ = std::move(values);
  return out;
}

JsonValue JsonValue::make_object(std::vector<std::pair<std::string, JsonValue>> fields) {
  JsonValue out;
  out.type_ = Type::Object;
  out.object_ = std::move(fields);
  return out;
}

bool JsonValue::contains(const std::string& key) const {
  for (const auto& field : object_) {
    if (field.first == key) return true;
  }
  return false;
}

const JsonValue& JsonValue::at(const std::string& key) const {
  for (const auto& field : object_) {
    if (field.first == key) return field.second;
  }
  static const JsonValue missing;
  return missing;
}

const std::vector<JsonValue>& JsonValue::items() const { return array_; }

double JsonValue::as_double(double fallback) const {
  return type_ == Type::Number ? number_ : fallback;
}

int JsonValue::as_int(int fallback) const {
  return type_ == Type::Number ? static_cast<int>(number_) : fallback;
}

bool JsonValue::as_bool(bool fallback) const { return type_ == Type::Boolean ? boolean_ : fallback; }

std::string JsonValue::as_string(const std::string& fallback) const {
  return type_ == Type::String ? string_ : fallback;
}

void JsonValue::write(std::ostream& out, int indent, int depth) const {
  const auto newline_indent = [&](int extra) {
    if (indent <= 0) return;
    out << '\n';
    for (int i = 0; i < indent * (depth + extra); ++i) out << ' ';
  };

  switch (type_) {
    case Type::Null: out << "null"; break;
    case Type::Boolean: out << (boolean_ ? "true" : "false"); break;
    case Type::Number: {
      std::ostringstream buffer;
      buffer.precision(17);
      buffer << number_;
      out << buffer.str();
      break;
    }
    case Type::String: out << '"' << escape(string_) << '"'; break;
    case Type::Array: {
      if (array_.empty()) {
        out << "[]";
        break;
      }
      out << '[';
      for (std::size_t i = 0; i < array_.size(); ++i) {
        if (i) out << ',';
        newline_indent(1);
        array_[i].write(out, indent, depth + 1);
      }
      newline_indent(0);
      out << ']';
      break;
    }
    case Type::Object: {
      if (object_.empty()) {
        out << "{}";
        break;
      }
      out << '{';
      for (std::size_t i = 0; i < object_.size(); ++i) {
        if (i) out << ',';
        newline_indent(1);
        out << '"' << escape(object_[i].first) << '"' << (indent > 0 ? ": " : ":");
        object_[i].second.write(out, indent, depth + 1);
      }
      newline_indent(0);
      out << '}';
      break;
    }
  }
}

JsonValue parse_json(const std::string& text) {
  Parser parser(text);
  JsonValue value = parser.parse_value();
  parser.skip_whitespace();
  if (parser.pos != text.size()) parser.fail("trailing content");
  return value;
}

JsonValue parse_json_file(const std::filesystem::path& path) {
  std::ifstream in(path);
  if (!in) throw std::runtime_error("cannot open " + path.string());
  std::stringstream buffer;
  buffer << in.rdbuf();
  return parse_json(buffer.str());
}

std::string render_json(const JsonValue& value, int indent) {
  std::ostringstream out;
  value.write(out, indent, 0);
  out << '\n';
  return out.str();
}

}  // namespace vrp::io
