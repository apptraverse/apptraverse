#include "protocol.h"
#include <algorithm>

namespace note {
void Writer::Number(std::uint64_t value) {
  for (unsigned shift = 0; shift < 64; shift += 8)
    bytes.push_back(static_cast<std::uint8_t>(value >> shift));
}
void Writer::Blob(std::span<std::uint8_t const> value) {
  Number(value.size());
  bytes.insert(bytes.end(), value.begin(), value.end());
}
void Writer::Text(std::string_view value) {
  Blob({reinterpret_cast<std::uint8_t const*>(value.data()), value.size()});
}
std::uint64_t Reader::Number() {
  if (!valid_ || remaining_.size() < 8) { valid_ = false; return 0; }
  std::uint64_t value{};
  for (unsigned index = 0; index < 8; ++index)
    value |= std::uint64_t{remaining_[index]} << (index * 8);
  remaining_ = remaining_.subspan(8);
  return value;
}
Bytes Reader::Blob(std::size_t max) {
  auto size = Number();
  if (!valid_ || size > max || size > remaining_.size()) { valid_ = false; return {}; }
  auto data = remaining_.first(static_cast<std::size_t>(size));
  remaining_ = remaining_.subspan(data.size());
  return {data.begin(), data.end()};
}
std::string Reader::Text(std::size_t max) {
  auto data = Blob(max);
  return {data.begin(), data.end()};
}
bool Identifier(std::string_view value) {
  return !value.empty() && value.size() <= 64 &&
      std::all_of(value.begin(), value.end(), [](unsigned char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
      });
}
bool Utf8(std::string_view value) {
  for (std::size_t i = 0; i < value.size();) {
    unsigned first = static_cast<unsigned char>(value[i++]);
    if (!first) return false;
    if (first < 0x80) continue;
    unsigned length = first >= 0xf0 ? 4 : first >= 0xe0 ? 3 : first >= 0xc2 ? 2 : 0;
    if (!length || first > 0xf4 || value.size() - i < length - 1) return false;
    unsigned code = first & (0x7f >> length);
    for (unsigned j = 1; j < length; ++j) {
      unsigned tail = static_cast<unsigned char>(value[i++]);
      if ((tail & 0xc0) != 0x80) return false;
      code = (code << 6) | (tail & 0x3f);
    }
    if ((length == 2 && code < 0x80) || (length == 3 && code < 0x800) ||
        (length == 4 && code < 0x10000) || (code >= 0xd800 && code <= 0xdfff) ||
        code > 0x10ffff) return false;
  }
  return true;
}
namespace {
struct Edit { std::size_t begin, end; std::string_view insertion; };
bool Boundary(std::string_view s, std::size_t p) {
  return p == s.size() || (static_cast<unsigned char>(s[p]) & 0xc0) != 0x80;
}
Edit Difference(std::string_view base, std::string_view text) {
  auto limit = std::min(base.size(), text.size());
  std::size_t first = 0;
  while (first < limit && base[first] == text[first]) ++first;
  while (!Boundary(base, first) || !Boundary(text, first)) --first;
  auto end = base.size();
  auto tail = text.size();
  while (end > first && tail > first && base[end - 1] == text[tail - 1]) {
    --end; --tail;
  }
  while (!Boundary(base, end) || !Boundary(text, tail)) { ++end; ++tail; }
  return {first, end, text.substr(first, tail - first)};
}
}
std::string Merge(std::string_view base, std::string_view local, std::string_view remote) {
  if (local == base) return std::string{remote};
  if (remote == base || local == remote) return std::string{local};
  auto first = Difference(base, remote);
  auto second = Difference(base, local);
  if (second.begin < first.begin) std::swap(first, second);
  std::string result{base.substr(0, first.begin)};
  result += first.insertion;
  if (first.end <= second.begin) result += base.substr(first.end, second.begin - first.end);
  result += second.insertion;
  result += base.substr(std::max(first.end, second.end));
  return result;
}
}
