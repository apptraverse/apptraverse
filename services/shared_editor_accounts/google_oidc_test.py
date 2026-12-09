import dataclasses
import time
import unittest

import jwt
from cryptography.hazmat.primitives.asymmetric import rsa

from google_oidc import DISCOVERY, ISSUER, JWKS, GoogleVerifier, VerificationError


class GoogleVerificationTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.private = rsa.generate_private_key(public_exponent=65537, key_size=2048)
        cls.wrong_private = rsa.generate_private_key(public_exponent=65537, key_size=2048)
        cls.jwk = jwt.algorithms.RSAAlgorithm.to_jwk(cls.private.public_key(), as_dict=True)
        cls.jwk.update({"kid": "isolated-key", "use": "sig", "alg": "RS256"})

    def setUp(self):
        self.fetched = []
        self.discovery = {"issuer": ISSUER, "jwks_uri": JWKS}
        self.keys = {"keys": [dict(self.jwk)]}
        now = int(time.time())
        self.claims = {"iss": ISSUER, "sub": "verified-subject-123", "aud": "public-client-id",
                       "iat": now, "exp": now + 300, "nonce": "server-owned-challenge",
                       "email": "untrusted-as-account-binding@example.test"}
        self.verifier = GoogleVerifier("public-client-id", self.fetch)

    def fetch(self, url):
        self.fetched.append(url)
        if url == DISCOVERY:
            return self.discovery
        self.assertEqual(url, JWKS)
        return self.keys

    def token(self, claims=None, key=None, headers=None):
        return jwt.encode(claims or self.claims, key or self.private, algorithm="RS256",
                          headers=headers or {"kid": "isolated-key"})

    def reject(self, **changes):
        claims = dict(self.claims)
        claims.update(changes)
        with self.assertRaises(VerificationError):
            self.verifier.verify(self.token(claims), "server-owned-challenge")

    def test_verified_identity_is_issuer_and_subject_only(self):
        identity = self.verifier.verify(self.token(), "server-owned-challenge")
        self.assertEqual(dataclasses.asdict(identity),
                         {"issuer": ISSUER, "subject": "verified-subject-123"})
        self.assertEqual(self.fetched, [DISCOVERY, JWKS])

    def test_wrong_issuer_audience_nonce_expiry_or_subject_rejected(self):
        for change in [{"iss": "https://attacker.example"}, {"aud": "another-client"},
                       {"nonce": "another-nonce"}, {"exp": int(time.time()) - 60},
                       {"sub": ""}, {"iat": int(time.time()) + 120},
                       {"azp": "another-client"},
                       {"aud": ["public-client-id", "other-client"]}]:
            with self.subTest(change=change):
                self.reject(**change)

    def test_forged_signature_unknown_key_or_missing_claim_rejected(self):
        for token in [self.token(key=self.wrong_private),
                      self.token(headers={"kid": "unknown"}),
                      self.token({key: value for key, value in self.claims.items() if key != "nonce"}),
                      jwt.encode(self.claims, "isolated-hmac-secret-32-bytes-long", algorithm="HS256",
                                 headers={"kid": "isolated-key"})]:
            with self.subTest():
                with self.assertRaises(VerificationError):
                    self.verifier.verify(token, "server-owned-challenge")

    def test_discovery_never_directs_verification_to_another_origin(self):
        for url in ["http://www.googleapis.com/oauth2/v3/certs",
                    "https://attacker.example/certs", "https://www.googleapis.com/other"]:
            self.discovery["jwks_uri"] = url
            with self.assertRaises(VerificationError):
                self.verifier.verify(self.token(), "server-owned-challenge")
        self.assertNotIn("https://attacker.example/certs", self.fetched)

    def test_google_key_use_and_algorithm_are_constrained(self):
        for change in [{"use": "enc"}, {"alg": "HS256"}, {"kty": "EC"}]:
            self.keys = {"keys": [{**self.jwk, **change}]}
            with self.assertRaises(VerificationError):
                self.verifier.verify(self.token(), "server-owned-challenge")


if __name__ == "__main__":
    unittest.main()
