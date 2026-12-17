"""Desktop system-browser Google authorization-code flow with PKCE.

The native caller supplies the authority-owned nonce and receives the ID token
through its private child-process stdout pipe. This helper never logs tokens,
authorization codes, callback URLs, passwords, the PKCE verifier or the optional
Desktop client secret.
"""
from __future__ import annotations

import argparse
import base64
import hashlib
import http.server
import json
import os
import secrets
import ssl
import sys
import time
import urllib.parse
import urllib.request
import webbrowser
from dataclasses import dataclass, field
from pathlib import Path

DISCOVERY = "https://accounts.google.com/.well-known/openid-configuration"
ISSUER = "https://accounts.google.com"
JWKS = "https://www.googleapis.com/oauth2/v3/certs"


class VerificationError(Exception):
    pass


def desktop_client_secret(credentials_file: str | None, client_id: str) -> str:
    if credentials_file is None:
        return ""
    path = Path(credentials_file)
    if not path.is_absolute() or not path.is_file():
        raise VerificationError("Google Desktop credentials require an absolute file path")
    maximum = 16 * 1024
    try:
        with path.open("rb") as source:
            contents = source.read(maximum + 1)
        if len(contents) > maximum:
            raise VerificationError("Google Desktop credentials file is too large")
        credentials = json.loads(contents)
    except (OSError, ValueError) as error:
        raise VerificationError("Could not read Google Desktop credentials") from error
    installed = credentials.get("installed") if isinstance(credentials, dict) else None
    if not isinstance(installed, dict) or installed.get("client_id") != client_id:
        raise VerificationError("Google Desktop credentials do not match the published client")
    value = installed.get("client_secret")
    if (not isinstance(value, str) or not 1 <= len(value) <= 1024 or
            any(not 33 <= ord(character) <= 126 for character in value)):
        raise VerificationError("Google Desktop credentials lack a valid client secret")
    return value


def trusted_json(url: str) -> dict:
    if url != DISCOVERY:
        raise VerificationError("Untrusted identity-provider URL")

    class NoRedirect(urllib.request.HTTPRedirectHandler):
        def redirect_request(self, *args):
            raise VerificationError("Unexpected identity-provider redirect")

    opener = urllib.request.build_opener(
        urllib.request.HTTPSHandler(context=ssl.create_default_context()), NoRedirect()
    )
    with opener.open(urllib.request.Request(url, headers={"Accept": "application/json"}), timeout=15) as response:
        if response.status != 200 or response.geturl() != url:
            raise VerificationError("Google configuration unavailable")
        payload = response.read(1024 * 1024 + 1)
    if len(payload) > 1024 * 1024:
        raise VerificationError("Google configuration too large")
    value = json.loads(payload)
    if not isinstance(value, dict):
        raise VerificationError("Invalid Google configuration")
    return value

AUTHORIZATION = "https://accounts.google.com/o/oauth2/v2/auth"
TOKEN = "https://oauth2.googleapis.com/token"
CALLBACK = "/oauth/callback"


def challenge(verifier: str) -> str:
    return base64.urlsafe_b64encode(hashlib.sha256(verifier.encode("ascii")).digest()).rstrip(b"=").decode("ascii")


@dataclass(frozen=True)
class Attempt:
    client_id: str
    nonce: str
    redirect_uri: str
    state: str
    verifier: str
    client_secret: str = field(default="", repr=False)

    def url(self) -> str:
        return AUTHORIZATION + "?" + urllib.parse.urlencode({
            "client_id": self.client_id, "redirect_uri": self.redirect_uri,
            "response_type": "code", "scope": "openid", "nonce": self.nonce,
            "state": self.state, "code_challenge": challenge(self.verifier),
            "code_challenge_method": "S256",
        })

    def callback(self, target: str) -> str | None:
        parts = urllib.parse.urlsplit(target)
        if parts.scheme or parts.netloc or parts.path != CALLBACK or parts.fragment:
            return None
        values = urllib.parse.parse_qs(parts.query, keep_blank_values=True)
        if (set(values) - {"code", "state", "scope", "authuser", "prompt", "hd", "iss"} or
                values.get("iss", [ISSUER]) != [ISSUER] or
                len(values.get("state", [])) != 1 or len(values.get("code", [])) != 1 or
                not secrets.compare_digest(values["state"][0], self.state)):
            return None
        code = values["code"][0]
        return code if code and len(code) <= 4096 else None


def configuration(fetch=trusted_json) -> dict:
    value = fetch(DISCOVERY)
    if (value.get("issuer") != ISSUER or value.get("jwks_uri") != JWKS or
            value.get("authorization_endpoint") != AUTHORIZATION or
            value.get("token_endpoint") != TOKEN):
        raise VerificationError("Unexpected Google authorization metadata")
    return value


def exchange(attempt: Attempt, code: str, opener=None) -> str:
    parameters = {
        "client_id": attempt.client_id, "code": code, "code_verifier": attempt.verifier,
        "grant_type": "authorization_code", "redirect_uri": attempt.redirect_uri,
    }
    if attempt.client_secret:
        parameters["client_secret"] = attempt.client_secret
    payload = urllib.parse.urlencode(parameters).encode("ascii")
    request = urllib.request.Request(TOKEN, data=payload, method="POST", headers={
        "Content-Type": "application/x-www-form-urlencoded", "Accept": "application/json",
    })
    if opener is None:
        # Refuse redirects rather than forwarding a code/verifier to another URL.
        class NoRedirect(urllib.request.HTTPRedirectHandler):
            def redirect_request(self, *args):
                raise VerificationError("Unexpected token-endpoint redirect")
        opener = urllib.request.build_opener(
            urllib.request.HTTPSHandler(context=ssl.create_default_context()), NoRedirect()
        )
    with opener.open(request, timeout=20) as response:
        if response.status != 200 or response.geturl() != TOKEN:
            raise VerificationError("Google token exchange failed")
        body = response.read(65537)
    if len(body) > 65536:
        raise VerificationError("Google token response too large")
    token = json.loads(body).get("id_token")
    if not isinstance(token, str) or not token or len(token) > 32768:
        raise VerificationError("Google did not return an identity proof")
    return token


def login(client_id: str, nonce: str, open_browser=webbrowser.open, fetch=trusted_json,
          exchange_code=exchange, timeout=120, *, client_secret: str = "") -> str:
    if (not client_id or len(client_id) > 256 or not nonce or len(nonce) > 256):
        raise VerificationError("Google sign-in is not configured")
    configuration(fetch)
    result = {"code": None}

    class Callback(http.server.BaseHTTPRequestHandler):
        def log_message(self, *args):
            pass

        def do_GET(self):
            code = attempt.callback(self.path)
            if code:
                result["code"] = code
            self.send_response(200 if code else 400)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(b"<title>Editor sign-in</title><p>Return to the editor. You may close this tab.</p>")

    with http.server.HTTPServer(("127.0.0.1", 0), Callback) as listener:
        listener.timeout = 1
        attempt = Attempt(client_id, nonce,
                          f"http://127.0.0.1:{listener.server_port}{CALLBACK}",
                          secrets.token_urlsafe(32), secrets.token_urlsafe(64), client_secret)
        if not open_browser(attempt.url(), new=1, autoraise=True):
            raise VerificationError("Could not open the system browser")
        deadline = time.monotonic() + timeout
        while not result["code"] and time.monotonic() < deadline:
            listener.handle_request()
        if not result["code"]:
            raise VerificationError("Google sign-in timed out")
    return exchange_code(attempt, result["code"])


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--client-id", required=True)
    parser.add_argument("--nonce", required=True)
    parser.add_argument("--native-pipe", action="store_true")
    arguments = parser.parse_args()
    if not arguments.native_pipe or sys.stdout.isatty():
        print("A private native result pipe is required", file=sys.stderr)
        return 2
    try:
        client_secret = desktop_client_secret(os.environ.get("APPTRAVERSE_EDITOR_GOOGLE_CREDENTIALS"),
                                              arguments.client_id)
        token = login(arguments.client_id, arguments.nonce, client_secret=client_secret)
        sys.stdout.write(token)
        sys.stdout.flush()
        return 0
    except Exception:
        print("Google sign-in did not complete", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
