"""Trusted Google ID-token verifier for the optional account-service adapter.

Deployment dependency: PyJWT[crypto] 2.15.1. The account service must supply its
configured public client ID and its endpoint-bound, one-use challenge nonce.
Only issuer/sub are returned; email is deliberately not an account binding.
"""
from __future__ import annotations

import argparse
import json
import secrets
import ssl
import sys
import urllib.request
from dataclasses import dataclass
from typing import Callable

import jwt

DISCOVERY = "https://accounts.google.com/.well-known/openid-configuration"
ISSUER = "https://accounts.google.com"
JWKS = "https://www.googleapis.com/oauth2/v3/certs"


class VerificationError(Exception):
    pass


class _NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, request, fp, code, message, headers, new_url):
        raise VerificationError("Unexpected identity-provider redirect")


def trusted_json(url: str) -> dict:
    if url not in (DISCOVERY, JWKS):
        raise VerificationError("Untrusted identity-provider URL")
    context = ssl.create_default_context()
    opener = urllib.request.build_opener(
        urllib.request.HTTPSHandler(context=context), _NoRedirect()
    )
    request = urllib.request.Request(url, headers={"Accept": "application/json"})
    with opener.open(request, timeout=15) as response:
        if response.status != 200 or response.geturl() != url:
            raise VerificationError("Identity-provider metadata unavailable")
        payload = response.read(1024 * 1024 + 1)
    if len(payload) > 1024 * 1024:
        raise VerificationError("Identity-provider metadata too large")
    value = json.loads(payload)
    if not isinstance(value, dict):
        raise VerificationError("Invalid identity-provider metadata")
    return value


@dataclass(frozen=True)
class VerifiedSubject:
    issuer: str
    subject: str


class GoogleVerifier:
    def __init__(self, client_id: str, fetch: Callable[[str], dict] = trusted_json):
        if not client_id or len(client_id) > 256:
            raise VerificationError("Google client ID is not configured")
        self.client_id = client_id
        self._fetch = fetch

    def configuration(self) -> tuple[dict, dict]:
        discovery = self._fetch(DISCOVERY)
        if discovery.get("issuer") != ISSUER or discovery.get("jwks_uri") != JWKS:
            raise VerificationError("Unexpected Google discovery metadata")
        keys = self._fetch(JWKS)
        if not isinstance(keys.get("keys"), list) or not keys["keys"]:
            raise VerificationError("Google verification keys unavailable")
        return discovery, keys

    def verify(self, token: str, nonce: str) -> VerifiedSubject:
        if not token or len(token) > 32768 or not nonce or len(nonce) > 256:
            raise VerificationError("Invalid identity proof")
        try:
            header = jwt.get_unverified_header(token)
            if header.get("alg") != "RS256" or not isinstance(header.get("kid"), str):
                raise VerificationError("Unsupported identity-proof signing key")
            _, document = self.configuration()
            candidates = [key for key in document["keys"]
                          if isinstance(key, dict) and key.get("kid") == header["kid"]]
            if len(candidates) != 1:
                raise VerificationError("Unknown identity-proof signing key")
            key = candidates[0]
            if (key.get("kty") != "RSA" or key.get("use", "sig") != "sig" or
                    key.get("alg", "RS256") != "RS256"):
                raise VerificationError("Unsupported identity-proof signing key")
            public_key = jwt.PyJWK.from_dict(key, algorithm="RS256").key
            claims = jwt.decode(
                token, public_key, algorithms=["RS256"], audience=self.client_id,
                issuer=[ISSUER, "accounts.google.com"], leeway=30,
                options={"require": ["iss", "sub", "aud", "exp", "iat", "nonce"]},
            )
            if (not isinstance(claims["nonce"], str) or
                    not secrets.compare_digest(claims["nonce"], nonce)):
                raise VerificationError("Identity-proof challenge mismatch")
            audience = claims["aud"]
            if ((isinstance(audience, list) and len(audience) > 1 and
                 claims.get("azp") != self.client_id) or
                    ("azp" in claims and claims["azp"] != self.client_id)):
                raise VerificationError("Identity-proof authorized party mismatch")
            subject = claims["sub"]
            if (not isinstance(subject, str) or not subject or len(subject) > 255 or
                    any(ord(character) < 33 or ord(character) > 126 for character in subject)):
                raise VerificationError("Invalid Google subject")
            return VerifiedSubject(ISSUER, subject)
        except VerificationError:
            raise
        except Exception as error:
            # Third-party exceptions may contain input. Do not relay them to
            # service logs or CLI output, including during token rejection.
            raise VerificationError("Google identity verification failed") from None


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--client-id", required=True)
    parser.add_argument("--nonce")
    parser.add_argument("--check-config", action="store_true")
    parser.add_argument("--claims-lines", action="store_true")
    arguments = parser.parse_args()
    try:
        verifier = GoogleVerifier(arguments.client_id)
        if arguments.check_config:
            discovery, keys = verifier.configuration()
            print(json.dumps({"issuer": discovery["issuer"], "jwks_uri": discovery["jwks_uri"],
                              "keys": len(keys["keys"])}))
            return 0
        token = sys.stdin.read(32769).strip()
        result = verifier.verify(token, arguments.nonce or "")
        if arguments.claims_lines:
            print(result.issuer)
            print(result.subject)
        else:
            print(json.dumps({"issuer": result.issuer, "subject": result.subject}))
        return 0
    except Exception:
        print("Google identity verification failed", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
