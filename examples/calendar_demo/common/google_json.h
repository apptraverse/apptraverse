#ifndef APPTRAVERSE_EXAMPLES_CALENDAR_DEMO_GOOGLE_JSON_H_
#define APPTRAVERSE_EXAMPLES_CALENDAR_DEMO_GOOGLE_JSON_H_

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace apptraverse::example::calendar {

// Google OAuth and Calendar share this reader at their external JSON boundary.
// Number literals are kept as text so integer conversion remains exact.
struct GoogleJsonValue {
  enum class Kind { kNull, kBoolean, kNumber, kString, kArray, kObject };

  Kind kind{Kind::kNull};
  std::string text;
  std::vector<GoogleJsonValue> array;
  std::map<std::string, GoogleJsonValue, std::less<>> object;

  [[nodiscard]] GoogleJsonValue const* Find(std::string_view key) const;
};

// The output changes only after a complete, valid document has been read.
[[nodiscard]] bool ParseGoogleJson(std::string_view json, GoogleJsonValue& result);

struct GoogleTokenResponse {
  std::string access_token;
  std::string refresh_token;
  std::string error;
  std::string scope;
  std::string token_type;
  std::int64_t expires_in{};
};

// A valid Google OAuth error is returned in result.error.
[[nodiscard]] bool ParseGoogleTokenResponse(std::string_view json,
                                             GoogleTokenResponse& result);

}  // namespace apptraverse::example::calendar

#endif  // APPTRAVERSE_EXAMPLES_CALENDAR_DEMO_GOOGLE_JSON_H_
