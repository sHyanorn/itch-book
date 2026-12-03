#include "itchbook/json.hpp"

namespace itchbook {

std::string json_escape(std::string_view s) {
  constexpr char kHex[] = "0123456789abcdef";
  std::string r = "\"";
  for (const char c : s) {
    const auto u = static_cast<unsigned char>(c);
    if (c == '"' || c == '\\') {
      r += '\\';
      r += c;
    } else if (u < 0x20) {  // JSON requires these escaped; UTF-8 bytes pass through
      r += "\\u00";
      r += kHex[u >> 4];
      r += kHex[u & 0xF];
    } else {
      r += c;
    }
  }
  return r + "\"";
}

void Json::key(std::string_view k) {
  if (!first_.empty()) {
    if (!first_.back()) out_ += ',';
    first_.back() = false;
  }
  if (!k.empty()) {
    out_ += json_escape(k);
    out_ += ':';
  }
}

Json& Json::begin_object(std::string_view k) {
  key(k);
  out_ += '{';
  first_.push_back(true);
  return *this;
}

Json& Json::end_object() {
  out_ += '}';
  first_.pop_back();
  return *this;
}

Json& Json::begin_array(std::string_view k) {
  key(k);
  out_ += '[';
  first_.push_back(true);
  return *this;
}

Json& Json::end_array() {
  out_ += ']';
  first_.pop_back();
  return *this;
}

Json& Json::value(std::string_view k, std::string_view s) {
  key(k);
  out_ += json_escape(s);
  return *this;
}

Json& Json::value(std::string_view k, std::uint64_t n) {
  key(k);
  out_ += std::to_string(n);
  return *this;
}

Json& Json::value(std::string_view k, bool b) {
  key(k);
  out_ += b ? "true" : "false";
  return *this;
}

Json& Json::null(std::string_view k) {
  key(k);
  out_ += "null";
  return *this;
}

}  // namespace itchbook
