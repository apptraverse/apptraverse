// Compile this fixture independently of the service's OAuth object. It
// exercises the same file-local PKCE and loopback code without Google credentials.
#include "windows/google_oauth.cpp"

#include <cstdlib>
#include <iostream>
#include <thread>

namespace {

using namespace apptraverse::example::calendar;

void Check(bool condition, char const* message) {
  if (!condition) {
    std::cerr << message << '\n';
    std::exit(1);
  }
}

void CheckPkce() {
  std::string verifier{"dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk"};
  Check(MakeChallenge(verifier) == "E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM",
        "PKCE must match the RFC 7636 S256 example");
  auto const state = RandomKey();
  Check(state.size() == 43 && RandomKey() != state,
        "BCrypt must generate a fresh base64url state");
  Check(Form({{"redirect_uri", "http://127.0.0.1:18/"}}) ==
        "redirect_uri=http%3A%2F%2F127.0.0.1%3A18%2F",
        "Form values must preserve the exact redirect URI");
}

void CheckCallback() {
  auto const accepted = ParseCallback(
      "GET /oauth2callback?code=4%2Fdemo&state=valid HTTP/1.1\r\n\r\n", "valid");
  Check(accepted.code == "4/demo" && !accepted.denied, "Callback must decode the code");
  Check(ParseCallback("GET /oauth2callback?code=demo&state=wrong HTTP/1.1\r\n\r\n",
                      "valid").code.empty(), "Callback must reject a mismatched state");
  Check(ParseCallback("GET /oauth2callback?code=demo&state=valid&state=valid HTTP/1.1\r\n\r\n",
                      "valid").code.empty(), "Callback must reject duplicate state");
  Check(ParseCallback("GET /oauth2callback?code=demo%0d%0a&state=valid HTTP/1.1\r\n\r\n",
                      "valid").code.empty(), "Callback must reject encoded control bytes");
  Check(ParseCallback("GET /oauth2callback?error=access_denied&state=valid HTTP/1.1\r\n\r\n",
                      "valid").denied, "Callback must report a matching consent denial");
  Check(!ParseCallback("GET /oauth2callback?error=access_denied&state=wrong HTTP/1.1\r\n\r\n",
                       "valid").denied, "Callback must ignore a denial for another attempt");
}

void CheckLoopback() {
  Winsock winsock;
  Check(winsock.active(), "Winsock must initialize");
  SocketHandle listener{socket(AF_INET, SOCK_STREAM, IPPROTO_TCP)};
  Check(listener.get() != INVALID_SOCKET, "Could not create OAuth test listener");
  auto const port = ListenOnLoopback(listener.get());
  Check(port != 0, "Could not bind the ephemeral OAuth listener");

  std::stop_source cancellation;
  std::jthread deadline{[&](std::stop_token done) {
    auto const limit = Clock::now() + 3s;
    while (!done.stop_requested() && Clock::now() < limit) std::this_thread::sleep_for(10ms);
    if (!done.stop_requested()) cancellation.request_stop();
  }};
  std::jthread browser{[port] {
    SocketHandle socket_handle{socket(AF_INET, SOCK_STREAM, IPPROTO_TCP)};
    Check(socket_handle.get() != INVALID_SOCKET, "Could not create test browser socket");
    sockaddr_in endpoint{};
    endpoint.sin_family = AF_INET;
    endpoint.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    endpoint.sin_port = htons(port);
    Check(connect(socket_handle.get(), reinterpret_cast<sockaddr*>(&endpoint),
                  sizeof(endpoint)) == 0, "Test browser must connect to loopback");
    constexpr std::string_view request =
        "GET /oauth2callback?code=4%2Floopback&state=valid HTTP/1.1\r\n"
        "Host: 127.0.0.1\r\nConnection: close\r\n\r\n";
    Check(send(socket_handle.get(), request.data(), static_cast<int>(request.size()), 0) ==
          static_cast<int>(request.size()), "Test browser must send the complete callback");
    constexpr DWORD timeout = 2000;
    Check(setsockopt(socket_handle.get(), SOL_SOCKET, SO_RCVTIMEO,
                     reinterpret_cast<char const*>(&timeout), sizeof(timeout)) == 0,
          "Could not set the test browser receive timeout");
    std::array<char, 512> response{};
    std::string reply;
    int count;
    while ((count = recv(socket_handle.get(), response.data(),
                        static_cast<int>(response.size()), 0)) > 0) {
      reply.append(response.data(), static_cast<std::size_t>(count));
    }
    Check(reply.starts_with("HTTP/1.1 200 OK\r\n") &&
          reply.find("Return to AppTraverse Calendar") != std::string::npos,
          "Test browser must receive the OAuth completion response");
  }};
  auto const callback = WaitForCallback(listener.get(), "valid", cancellation.get_token());
  deadline.request_stop();
  Check(callback.code == "4/loopback", "Loopback listener must accept the matching callback");

  cancellation.request_stop();
  Check(WaitForCallback(listener.get(), "valid", cancellation.get_token()).code.empty(),
        "A cancelled listener must return without accepting a callback");
}

void CheckTokens() {
  std::stop_source cancellation;
  cancellation.request_stop();
  constexpr std::wstring_view path = L"/calendar/v3/calendars/primary/events?singleEvents=true";
  Check(GetGoogleCalendar(path, "synthetic-token", cancellation.get_token()).status == 0,
        "Pre-cancelled Calendar call must stop");
  Check(GetGoogleCalendar(path, "x\r\nX-Test: injected", {}).status == 0,
        "Calendar bearer header must reject control bytes");
  Check(ReadToken({400, R"({"error":"invalid_grant"})"}, false, {}).reconnect,
        "Invalid refresh grant must require reconnecting");
  auto const token = ReadToken({200, R"({"access_token":"synthetic-token","token_type":"Bearer","expires_in":3600,"scope":"https://www.googleapis.com/auth/calendar.events.owned.readonly"})"},
                              false, {});
  Check(token.access_token == "synthetic-token" && token.expires_in == 3600,
        "Successful refresh must retain access token and expiry");
  Check(HasCalendarScope(kCalendarScopes), "Accept the new read-only events grant");
  Check(IsCalendarReadPath(L"/calendar/v3/calendars/group%40example.com/events?singleEvents=true") &&
            IsCalendarReadPath(L"/calendar/v3/users/me/calendarList?maxResults=250"),
        "Allow the calendar list and events on a secondary calendar");
  Check(!IsCalendarReadPath(L"/calendar/v3/calendars/group%2Fother/events?singleEvents=true"),
        "Reject a separator in the calendar ID segment");

  auto const id = "calendar-oauth-local-test-" + RandomKey();
  auto const missing = LoadGoogleRefreshToken(id);
  Check(!missing.error && missing.token.empty(), "Unique test credential must start absent");
  auto const saved = SaveGoogleRefreshToken(id, "synthetic-calendar-fixture");
  auto const loaded = LoadGoogleRefreshToken(id);
  auto const deleted = DeleteGoogleRefreshToken(id);
  Check(saved && !loaded.error && loaded.token == "synthetic-calendar-fixture" && deleted,
        "Credential Manager must save, load and delete the synthetic credential");
  auto const removed = LoadGoogleRefreshToken(id);
  Check(!removed.error && removed.token.empty(), "Deleted credential must be absent");
}

}  // namespace

int main() {
  CheckPkce();
  CheckCallback();
  CheckLoopback();
  CheckTokens();
}
