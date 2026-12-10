import json
import threading
import unittest
import urllib.parse
import urllib.request

from google_login import AUTHORIZATION, TOKEN, Attempt, challenge, exchange, login
from google_oidc import DISCOVERY, ISSUER, JWKS, VerificationError


class BrowserPkceTests(unittest.TestCase):
    def test_rfc7636_s256_and_no_verifier_in_authorization_url(self):
        verifier = "dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk"
        self.assertEqual(challenge(verifier), "E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM")
        attempt = Attempt("client", "server-nonce", "http://127.0.0.1:1234/oauth/callback", "state", verifier)
        parameters = urllib.parse.parse_qs(urllib.parse.urlsplit(attempt.url()).query)
        self.assertEqual(parameters["code_challenge_method"], ["S256"])
        self.assertEqual(parameters["nonce"], ["server-nonce"])
        self.assertNotIn(verifier, attempt.url())

    def test_state_path_duplicate_or_missing_code_rejected(self):
        attempt = Attempt("client", "nonce", "redirect", "state", "verifier")
        for target in ["/other?state=state&code=code", "/oauth/callback?state=wrong&code=code",
                       "/oauth/callback?state=state&code=a&code=b", "/oauth/callback?state=state",
                       "https://attacker.example/oauth/callback?state=state&code=code"]:
            self.assertIsNone(attempt.callback(target))
        self.assertEqual(attempt.callback("/oauth/callback?state=state&code=accepted"), "accepted")

    def test_actual_loopback_listener_and_system_browser_capability(self):
        threads = []

        def browser(url, **options):
            self.assertTrue(url.startswith(AUTHORIZATION + "?"))
            values = urllib.parse.parse_qs(urllib.parse.urlsplit(url).query)
            redirect = values["redirect_uri"][0]
            self.assertTrue(redirect.startswith("http://127.0.0.1:"))
            callback = redirect + "?" + urllib.parse.urlencode({"state": values["state"][0], "code": "one-use-code"})
            thread = threading.Thread(target=lambda: urllib.request.urlopen(callback, timeout=5).read())
            thread.start()
            threads.append(thread)
            return True

        def fetch(url):
            self.assertEqual(url, DISCOVERY)
            return {"issuer": ISSUER, "jwks_uri": JWKS,
                    "authorization_endpoint": AUTHORIZATION, "token_endpoint": TOKEN}

        def swap(attempt, code):
            self.assertEqual(code, "one-use-code")
            self.assertEqual(attempt.nonce, "authority-nonce")
            self.assertGreaterEqual(len(attempt.verifier), 43)
            return "opaque-id-proof"

        self.assertEqual(login("public-client", "authority-nonce", browser, fetch, swap, timeout=5),
                         "opaque-id-proof")
        for thread in threads:
            thread.join(5)
            self.assertFalse(thread.is_alive())

    def test_exchange_uses_only_official_tls_token_endpoint_and_pkce(self):
        attempt = Attempt("public-client", "nonce", "http://127.0.0.1:100/oauth/callback", "state", "verifier")
        outer = self

        class Response:
            status = 200
            def __enter__(self): return self
            def __exit__(self, *args): pass
            def geturl(self): return TOKEN
            def read(self, maximum): return json.dumps({"id_token": "proof", "access_token": "discarded"}).encode()

        class Opener:
            def open(self, request, timeout):
                outer.assertEqual(request.full_url, TOKEN)
                values = urllib.parse.parse_qs(request.data.decode())
                outer.assertEqual(values["code_verifier"], ["verifier"])
                outer.assertEqual(values["code"], ["code"])
                outer.assertEqual(values["grant_type"], ["authorization_code"])
                return Response()

        self.assertEqual(exchange(attempt, "code", Opener()), "proof")


if __name__ == "__main__":
    unittest.main()
