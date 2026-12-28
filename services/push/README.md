# Push client protocol

The Java codecs and CLI are in `src/main/java/io/apptraverse/push`. The C++ codec is in [push_protocol.h](../../include/apptraverse/push_protocol.h).

## Binary contract v1

All integers are unsigned, big-endian. UTF-8 strings have a u16 byte length.
No host struct layouts, native UUID encodings or Java serialization.

| Bytes | Meaning |
| --- | --- |
| 0..3 | ASCII `ATPN` |
| 4..5 | Total frame length, including header, at most 4096 |
| 6 | Version, currently 1 |
| 7 | Method: 1 FCM Register, 2 Notify, 3 APNs Register, 4 Web Push Register; high bit denotes response |
| 8..15 | Request ID, u64; echoed in response |
| 16.. | Request: u16 length + string (max 2048 bytes); response: one status byte |

Method 1's string is the FCM token; method 3's string is the APNs address
described below; method 4's string is the HTTPS Web Push endpoint. The
authenticated sender UID owns each registration.
Notify's string is the target UID in canonical UUID text. Responses: 0 means
registration stored or the configured push provider accepted the signal,
1 rejected/target missing,
2 provider/storage failure or temporary service overload. Success does **not**
confirm display or reading. Both codecs reject malformed UTF-8 and unknown v1
methods/status values; truncated stream frames wait for their remaining bytes.

Existing methods/fields are frozen. New methods get new IDs. Incompatible
changes require a new wire version and explicit support; no negotiation is
claimed. This small contract is manually encoded in C++ and Java, not generated
by ADSL. Both codecs check the same golden binary fixture. The service endpoint
bypasses the SharedNode fragment envelope over the existing TCP P2pStream;
ordinary chat replication stays unchanged. Do not enable UDP for this raw stream.
