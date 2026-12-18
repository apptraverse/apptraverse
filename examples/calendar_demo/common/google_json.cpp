#include "google_json.h"

#include <charconv>
#include <utility>

namespace apptraverse::example::calendar {
namespace {

using Kind = GoogleJsonValue::Kind;

bool IsDigit(char value) { return value >= '0' && value <= '9'; }

int HexDigit(char value) {
  if (IsDigit(value)) return value - '0';
  if (value >= 'a' && value <= 'f') return value - 'a' + 10;
  if (value >= 'A' && value <= 'F') return value - 'A' + 10;
  return -1;
}

void AppendUtf8(std::string& output, unsigned codepoint) {
  if (codepoint <= 0x7f) {
    output += static_cast<char>(codepoint);
  } else if (codepoint <= 0x7ff) {
    output += static_cast<char>(0xc0 | (codepoint >> 6));
    output += static_cast<char>(0x80 | (codepoint & 0x3f));
  } else if (codepoint <= 0xffff) {
    output += static_cast<char>(0xe0 | (codepoint >> 12));
    output += static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f));
    output += static_cast<char>(0x80 | (codepoint & 0x3f));
  } else {
    output += static_cast<char>(0xf0 | (codepoint >> 18));
    output += static_cast<char>(0x80 | ((codepoint >> 12) & 0x3f));
    output += static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f));
    output += static_cast<char>(0x80 | (codepoint & 0x3f));
  }
}

class JsonReader {
 public:
  explicit JsonReader(std::string_view json) : remaining_(json) {}

  bool ReadDocument(GoogleJsonValue& result) {
    if (!ReadValue(result, 0)) return false;
    SkipWhitespace();
    return remaining_.empty();
  }

 private:
  char Peek() const { return remaining_.empty() ? '\0' : remaining_.front(); }

  bool Consume(char value) {
    if (remaining_.empty() || Peek() != value) return false;
    remaining_.remove_prefix(1);
    return true;
  }

  bool Consume(std::string_view value) {
    if (!remaining_.starts_with(value)) return false;
    remaining_.remove_prefix(value.size());
    return true;
  }

  void SkipWhitespace() {
    while (Consume(' ') || Consume('\t') || Consume('\r') || Consume('\n')) {
    }
  }

  bool ReadHexCodepoint(unsigned& codepoint) {
    if (remaining_.size() < 4) return false;
    codepoint = 0;
    for (char value : remaining_.substr(0, 4)) {
      int const digit = HexDigit(value);
      if (digit < 0) return false;
      codepoint = (codepoint << 4) | static_cast<unsigned>(digit);
    }
    remaining_.remove_prefix(4);
    return true;
  }

  bool ReadUnicodeEscape(std::string& output) {
    unsigned codepoint;
    if (!ReadHexCodepoint(codepoint)) return false;
    if (codepoint >= 0xdc00 && codepoint <= 0xdfff) return false;
    if (codepoint >= 0xd800 && codepoint <= 0xdbff) {
      unsigned low;
      if (!Consume("\\u") || !ReadHexCodepoint(low) || low < 0xdc00 || low > 0xdfff) {
        return false;
      }
      codepoint = 0x10000 + ((codepoint - 0xd800) << 10) + (low - 0xdc00);
    }
    AppendUtf8(output, codepoint);
    return true;
  }

  bool ReadEscape(std::string& output) {
    char const value = Peek();
    if (remaining_.empty()) return false;
    remaining_.remove_prefix(1);
    switch (value) {
      case '"': case '\\': case '/': output += value; break;
      case 'b': output += '\b'; break;
      case 'f': output += '\f'; break;
      case 'n': output += '\n'; break;
      case 'r': output += '\r'; break;
      case 't': output += '\t'; break;
      case 'u': return ReadUnicodeEscape(output);
      default: return false;
    }
    return true;
  }

  bool ReadRawUtf8(std::string& output) {
    unsigned const first = static_cast<unsigned char>(Peek());
    if (first < 0xc2 || first > 0xf4) return false;
    std::size_t const length = first < 0xe0 ? 2 : first < 0xf0 ? 3 : 4;
    if (remaining_.size() < length) return false;
    auto const bytes = remaining_.substr(0, length);
    unsigned const second = static_cast<unsigned char>(bytes[1]);
    if ((first == 0xe0 && second < 0xa0) || (first == 0xed && second >= 0xa0) ||
        (first == 0xf0 && second < 0x90) || (first == 0xf4 && second >= 0x90)) {
      return false;
    }
    for (unsigned char byte : bytes.substr(1)) {
      if ((byte & 0xc0) != 0x80) return false;
    }
    output.append(bytes);
    remaining_.remove_prefix(length);
    return true;
  }

  bool ReadString(std::string& output) {
    if (!Consume('"')) return false;
    while (!remaining_.empty()) {
      if (Consume('"')) return true;
      if (Consume('\\')) {
        if (!ReadEscape(output)) return false;
        continue;
      }
      unsigned char const value = static_cast<unsigned char>(Peek());
      if (value < 0x20) return false;
      if (value < 0x80) {
        output += Peek();
        remaining_.remove_prefix(1);
      } else if (!ReadRawUtf8(output)) {
        return false;
      }
    }
    return false;
  }

  bool ReadDigits() {
    if (!IsDigit(Peek())) return false;
    do {
      remaining_.remove_prefix(1);
    } while (IsDigit(Peek()));
    return true;
  }

  bool ReadNumber(GoogleJsonValue& result) {
    auto const literal = remaining_;
    Consume('-');
    if (!Consume('0') && !ReadDigits()) return false;
    if (Consume('.') && !ReadDigits()) return false;
    if (Consume('e') || Consume('E')) {
      if (!Consume('+')) Consume('-');
      if (!ReadDigits()) return false;
    }
    result.kind = Kind::kNumber;
    result.text = literal.substr(0, literal.size() - remaining_.size());
    return true;
  }

  bool ReadArray(GoogleJsonValue& result, unsigned depth) {
    result.kind = Kind::kArray;
    SkipWhitespace();
    if (Consume(']')) return true;
    do {
      GoogleJsonValue child;
      if (!ReadValue(child, depth + 1)) return false;
      result.array.push_back(std::move(child));
      SkipWhitespace();
      if (Consume(']')) return true;
    } while (Consume(','));
    return false;
  }

  bool ReadObject(GoogleJsonValue& result, unsigned depth) {
    result.kind = Kind::kObject;
    SkipWhitespace();
    if (Consume('}')) return true;
    do {
      SkipWhitespace();
      std::string name;
      if (!ReadString(name)) return false;
      SkipWhitespace();
      if (!Consume(':')) return false;
      GoogleJsonValue child;
      if (!ReadValue(child, depth + 1) ||
          !result.object.emplace(std::move(name), std::move(child)).second) {
        return false;
      }
      SkipWhitespace();
      if (Consume('}')) return true;
    } while (Consume(','));
    return false;
  }

  bool ReadValue(GoogleJsonValue& result, unsigned depth) {
    constexpr unsigned kMaximumNestingDepth = 64;
    if (depth > kMaximumNestingDepth) return false;
    SkipWhitespace();
    if (Consume('{')) return ReadObject(result, depth);
    if (Consume('[')) return ReadArray(result, depth);
    if (Peek() == '"') {
      result.kind = Kind::kString;
      return ReadString(result.text);
    }
    if (Peek() == 't' || Peek() == 'f') {
      std::string_view const literal = Peek() == 't' ? "true" : "false";
      if (!Consume(literal)) return false;
      result.kind = Kind::kBoolean;
      result.text = literal;
      return true;
    }
    if (Consume("null")) return true;
    return ReadNumber(result);
  }

  std::string_view remaining_;
};

bool ReadOptionalString(GoogleJsonValue const& object, std::string_view key,
                        std::string& result) {
  auto const* value = object.Find(key);
  if (!value) return true;
  if (value->kind != Kind::kString) return false;
  result = value->text;
  return true;
}

}  // namespace

GoogleJsonValue const* GoogleJsonValue::Find(std::string_view key) const {
  auto const field = object.find(key);
  return field == object.end() ? nullptr : &field->second;
}

bool ParseGoogleJson(std::string_view json, GoogleJsonValue& result) {
  GoogleJsonValue value;
  if (!JsonReader{json}.ReadDocument(value)) return false;
  result = std::move(value);
  return true;
}

bool ParseGoogleTokenResponse(std::string_view json, GoogleTokenResponse& result) {
  GoogleJsonValue object;
  if (!ParseGoogleJson(json, object) || object.kind != Kind::kObject) return false;
  GoogleTokenResponse response;
  if (object.Find("error")) {
    if (!ReadOptionalString(object, "error", response.error) || response.error.empty()) {
      return false;
    }
    result = std::move(response);
    return true;
  }

  auto const* expires = object.Find("expires_in");
  if (!expires || expires->kind != Kind::kNumber ||
      !ReadOptionalString(object, "access_token", response.access_token) ||
      !ReadOptionalString(object, "refresh_token", response.refresh_token) ||
      !ReadOptionalString(object, "scope", response.scope) ||
      !ReadOptionalString(object, "token_type", response.token_type) ||
      response.access_token.empty()) {
    return false;
  }
  char const* const end = expires->text.data() + expires->text.size();
  auto const parsed = std::from_chars(expires->text.data(), end, response.expires_in);
  if (parsed.ec != std::errc{} || parsed.ptr != end || response.expires_in <= 0) return false;
  result = std::move(response);
  return true;
}

}  // namespace apptraverse::example::calendar
