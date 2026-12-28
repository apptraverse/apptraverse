# Offline mailbox client

Configure the service UID with `APPTRAVERSE_MAILBOX_SERVICE_UID` and the lifetime with `APPTRAVERSE_MAILBOX_TTL_SECONDS`. The client uses the ordinary transport when the UID is empty.

## Protocol

| Command | Meaning |
| --- | --- |
| `STORE(messageId, recipient, expiresUtcMs, blob)` | Idempotent insert, scoped by authenticated sender + recipient + ID. |
| `STORED(messageId, sequence, expiresUtcMs)` | Sent only after WAL-synchronous, atomic commit of body, counter and dedup receipt. It confirms service storage, not recipient delivery. |
| `FETCH` | Return the authenticated caller's oldest unacknowledged entries, in increasing sequence order. Reading does not delete. |
| `BATCH(entries)` | At most 32 entries and less than one MiB per frame. Expired entries are omitted. |
| `ACK_THROUGH(sequence)` | Delete all entries with sequence **less than or equal** to this value in the caller's mailbox. |
| `ACKED(sequence)` | Durable cumulative deletion cursor; stale ACKs cannot move it backwards. |

The sender's message ID is a random process epoch plus a counter. Repeating an
internal STORE reuses that ID and deadline. The recipient's `sequence` is a
different, persistent uint64 counter assigned by the service. It is never reset
when a queue becomes empty, entries expire or the service restarts. Different
recipients have independent counters. Gaps after TTL expiry are legitimate.
ACKs beyond the highest sequence actually offered to that recipient are rejected.

The sender always attempts direct delivery and service storage, independently
of presence. Lost STORED/FETCH/ACKED replies are retried. The stored message body
is removed by cumulative ACK; its small dedup receipt stays until the original
deadline, preventing a delayed STORE from resurrecting acknowledged data.
Deadlines are absolute UTC milliseconds; retries never renew an existing record.
Clients and the service need usable UTC clocks. TTL is 1 second to 7 days.
Reproducible native SharedSync ACKs use the transient direct path; they do not
create storage obligations or fill the auxiliary queue during a service outage.

SharedSync's existing immutable node/packet identity is propagated through
ChatLink and ConnectionHub. Native packet retries reuse their transport ID and
do not enqueue another service record. Completing the native obligation releases
the transport hint. New byte-identical calls to ordinary `Send` are distinct
messages. The mailbox never interprets the blob's contents.

Delivery to AppTraverse is **at least once**. Repeated native packets reach
SharedSync so it can regenerate a lost ACK; native Event identities prevent
applying an Event twice. Mailbox ACK means the complete batch was handed to the
registered receive callback, not that an application persisted its model. In
particular, this does not change the chat's existing RAM-only history policy.
Sender retry state is also runtime-only: STORED is the boundary after which the
service retains data independently of the sender process.

Runtime admission is bounded: 128 unconfirmed writes / 16 MiB, 4096 outstanding
native packet hints / 16 MiB. A full queue refuses admission so SharedSync can
retry. Blob size is at most 900 KiB to leave room for transport metadata inside
the SDK's one-MiB message limit. Expired service records are excluded immediately
and physically removed in bounded sweeps (up to 256 records per second).
