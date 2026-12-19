// This independent executable exercises the production adapter's callback
// and token parsing without launching a browser or contacting Google.
#include "linux/google_oauth.cpp"

#include <cstdlib>
#include <iostream>
#include <thread>

namespace {
using namespace apptraverse::example::calendar;

void Check(bool condition, char const* message) {
  if (condition) return;
  std::cerr << "google_oauth_linux_test: " << message << '\n';
  std::exit(EXIT_FAILURE);
}

void CheckPkce() {
  std::string const verifier = "dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk";
  Check(MakeChallenge(verifier) == "E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM",
        "S256 matches the RFC 7636 vector");
  auto const state = RandomKey();
  Check(state.size() == 43 && RandomKey() != state, "fresh 256-bit state");
  Check(Form({{"redirect_uri", "http://127.0.0.1:18/oauth2callback"}}) ==
        "redirect_uri=http%3A%2F%2F127.0.0.1%3A18%2Foauth2callback", "exact redirect encoding");
  auto const url = AuthorizationUrl("test-client", "http://127.0.0.1:18/oauth2callback", "challenge", "state");
  Check(url.starts_with("https://accounts.google.com/o/oauth2/v2/auth?") &&
        url.find("code_challenge_method=S256") != url.npos &&
        url.find("redirect_uri=http%3A%2F%2F127.0.0.1%3A18%2Foauth2callback") != url.npos &&
        url.find("calendar.events.readonly") != url.npos &&
        url.find("calendar.calendarlist.readonly") != url.npos &&
        url.ends_with("state=state"), "official desktop consent URL binds redirect, PKCE and read-only scopes");
}

void CheckCallback() {
  Check(ParseCallback("GET /oauth2callback?code=4%2Ftest&state=valid HTTP/1.1\r\n\r\n", "valid").code == "4/test",
        "matching state and code are decoded");
  for (auto const request : {
      "GET /oauth2callback?code=demo&state=wrong HTTP/1.1\r\n\r\n",
      "GET /oauth2callback?code=demo&state=valid&state=valid HTTP/1.1\r\n\r\n",
      "GET /oauth2callback?code=demo%0d%0a&state=valid HTTP/1.1\r\n\r\n",
      "GET /wrong?code=demo&state=valid HTTP/1.1\r\n\r\n",
      "POST /oauth2callback?code=demo&state=valid HTTP/1.1\r\n\r\n"}) {
    Check(ParseCallback(request, "valid").code.empty(), "invalid callback is ignored");
  }
  Check(ParseCallback("GET /oauth2callback?error=access_denied&state=valid HTTP/1.1\r\n\r\n", "valid").denied,
        "matching consent denial is reported");
}

void CheckLoopback() {
  SocketHandle listener{socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, IPPROTO_TCP)};
  Check(listener.get() >= 0, "create listener");
  auto const port = ListenOnLoopback(listener.get());
  Check(port != 0, "bind ephemeral listener");
  sockaddr_in bound{};
  socklen_t size = sizeof(bound);
  Check(getsockname(listener.get(), reinterpret_cast<sockaddr*>(&bound), &size) == 0 &&
            bound.sin_addr.s_addr == htonl(INADDR_LOOPBACK), "listener is loopback only");
  std::stop_source cancellation;
  std::jthread deadline{[&](std::stop_token done) {
    auto const limit = Clock::now() + 3s;
    while (!done.stop_requested() && Clock::now() < limit) std::this_thread::sleep_for(10ms);
    if (!done.stop_requested()) cancellation.request_stop();
  }};
  std::jthread browser{[port] {
    SocketHandle peer{socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, IPPROTO_TCP)};
    Check(peer.get() >= 0, "create browser socket");
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(port);
    Check(connect(peer.get(), reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0,
          "browser connects locally");
    constexpr std::string_view request =
        "GET /oauth2callback?code=4%2Flocal&state=valid HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n";
    Check(send(peer.get(), request.data(), request.size(), MSG_NOSIGNAL) == static_cast<ssize_t>(request.size()),
          "browser sends callback");
    timeval timeout{2, 0};
    Check(setsockopt(peer.get(), SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == 0,
          "bound response wait");
    std::array<char, 1024> reply{};
    auto const received = recv(peer.get(), reply.data(), reply.size(), 0);
    Check(received > 0 && std::string_view{reply.data(), static_cast<std::size_t>(received)}.starts_with("HTTP/1.1 200 OK"),
          "browser receives completion");
  }};
  auto const callback = WaitForCallback(listener.get(), "valid", cancellation.get_token());
  deadline.request_stop();
  Check(callback.code == "4/local", "real loopback receives matching code");
  cancellation.request_stop();
  Check(WaitForCallback(listener.get(), "valid", cancellation.get_token()).code.empty(),
        "cancelled callback returns immediately");
}

void CheckBoundaries() {
  std::stop_source stop;
  stop.request_stop();
  constexpr auto path = L"/calendar/v3/calendars/primary/events?singleEvents=true";
  Check(GetGoogleCalendar(path, "fixture", stop.get_token()).status == 0, "pre-cancelled HTTP stops");
  Check(GetGoogleCalendar(path, "x\r\nInjected: yes", {}).status == 0, "header control bytes rejected");
  Check(IsCalendarReadPath(L"/calendar/v3/users/me/calendarList?maxResults=250") &&
        IsCalendarReadPath(L"/calendar/v3/calendars/team%40example.com/events?singleEvents=true") &&
        !IsCalendarReadPath(L"/calendar/v3/calendars/team%2Fother/events?singleEvents=true"),
        "calendar paths preserve a single encoded calendar ID");
  Check(ReadToken({400, R"({"error":"invalid_grant"})"}, false, {}).reconnect,
        "invalid refresh grant requests new authorization");
  auto token = ReadToken({200, R"({"access_token":"fixture","token_type":"Bearer","expires_in":3600})"}, false, {});
  Check(token.access_token == "fixture" && token.expires_in == 3600, "valid refresh response");
  Check(RefreshGoogle({"bad client", {}}, "fixture", {}).reconnect, "invalid client has no HTTP side effect");
  Check(LoadGoogleRefreshToken("bad client").error &&
        !SaveGoogleRefreshToken("bad client", "fixture") && !DeleteGoogleRefreshToken("bad client"),
        "invalid keyring identity is rejected before Secret Service");
  CurlResponse response{{}, {}};
  char byte = 'x';
  Check(AppendResponse(&byte, kMaxResponseBytes + 1, 1, &response) == 0,
        "oversize response rejected before buffer access");
}
}  // namespace

int main() {
  CheckPkce();
  CheckCallback();
  CheckLoopback();
  CheckBoundaries();
  std::cout << "google_oauth_linux_test passed\n";
}
