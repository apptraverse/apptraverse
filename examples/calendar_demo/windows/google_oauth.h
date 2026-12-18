#ifndef APPTRAVERSE_EXAMPLES_CALENDAR_DEMO_WINDOWS_GOOGLE_OAUTH_H_
#define APPTRAVERSE_EXAMPLES_CALENDAR_DEMO_WINDOWS_GOOGLE_OAUTH_H_

#include <stop_token>
#include <string>
#include <string_view>

namespace apptraverse::example::calendar {

struct GoogleCredentials {
  std::string client_id;
  std::string client_secret;
};

struct GoogleTokenResult {
  std::string access_token;
  std::string refresh_token;
  unsigned expires_in{};
  bool reconnect{};
  std::string error;
};

GoogleTokenResult AuthorizeGoogle(GoogleCredentials const& credentials, std::stop_token stop);
GoogleTokenResult RefreshGoogle(GoogleCredentials const& credentials,
                                std::string_view refresh_token, std::stop_token stop);
bool RevokeGoogle(std::string_view refresh_token, std::stop_token stop);

struct GoogleHttpResult {
  unsigned status{};
  std::string body;
};

GoogleHttpResult GetGoogleCalendar(std::wstring_view path, std::string_view access_token,
                                  std::stop_token stop);

struct StoredGoogleRefreshToken {
  std::string token;
  bool error{};
};

StoredGoogleRefreshToken LoadGoogleRefreshToken(std::string_view client_id);
bool SaveGoogleRefreshToken(std::string_view client_id, std::string_view refresh_token);
bool DeleteGoogleRefreshToken(std::string_view client_id);

}  // namespace apptraverse::example::calendar

#endif  // APPTRAVERSE_EXAMPLES_CALENDAR_DEMO_WINDOWS_GOOGLE_OAUTH_H_
