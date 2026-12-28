#pragma once
#include "protocol.h"

namespace note {
struct DocumentValue {
  std::uint64_t revision{};
  std::string text;
};
bool DecodeDocument(Bytes const& bytes, DocumentValue& out);
bool UpdateDocument(Bytes const& previous, std::string const& text, Bytes& next);
}
