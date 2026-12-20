# Shared text

A console-only AppTraverse example. The host owns the text field in a SharedNode.
Each line submitted with Enter appends the line and a newline by committing one
event. Leading spaces, trailing spaces and empty lines are retained. Clients
receive an initial snapshot and apply subsequent events to their local replica.

Build the Debug targets with the Aether link enabled.

```sh
cmake -S . -B build -DAPPTRAVERSE_BUILD_EXAMPLES=OFF -DAPPTRAVERSE_BUILD_AETHER_LINK=ON -DAPPTRAVERSE_SHARED_NODE_TESTS_ONLY=ON
cmake --build build --config Debug --target shared_text apptraverse_shared_chat_ram_test apptraverse_shared_text_profile_lease_test
ctest --test-dir build -C Debug -R '^apptraverse_shared_(chat_ram|text_profile_lease)_test$' --output-on-failure
```

For a single-configuration generator, also configure with
`-DCMAKE_BUILD_TYPE=Debug`. To test a separate SDK checkout, also pass
`-DAPPTRAVERSE_AETHER_USE_WORKSPACE_SOURCE=ON`,
`-DAPPTRAVERSE_AETHER_CLIENT_SOURCE=<sdk-path>` and, on Windows when the SDK
uses socket exceptions, `-DAPPTRAVERSE_AETHER_ENABLE_SDK_EXCEPTIONS=ON`.

The headless test uses an in-memory transport and
exercises named admission, multi-client delivery, snapshots, event timing,
removal, voluntary leave and restart. The profile lease test exercises exclusive
ownership and reacquisition after release without starting a transport.

Run the host and each client with a separate profile. Paste the printed UID into
the join command.

```text
shared_text host host-profile
shared_text join alice-profile HOST_UID Alice
shared_text join bob-profile HOST_UID Bob
```

In a separate terminal, use the profile of the running instance.

```text
shared_text list host-profile
shared_text disconnect host-profile CLIENT_UID
shared_text leave bob-profile
```

The host reports admission and client presence changes. Each client reports
the host’s initial presence and subsequent changes. Temporary offline peers remain
in the list. Removing a peer stops queued and future event delivery to that peer.
A client that leaves explicitly waits for the host to accept the leave.
Ctrl+C closes the process and preserves its replica for restart. A profile can
have one running replica. Stop any older copy before reusing its profile.
After an interrupted process exits, the next owner
reopens its saved replica and resets the transient control directory.

The shared document is USER. The endpoint identity, attachment and delivery
ledger belong to LOCAL. The private native checkpoint at
`PROFILE/replica/local/checkpoint/user.bin` commits both scoped partitions
together before delivery acknowledgement. A transfer uses the document's USER
layers and retains the destination's LOCAL layers. The headless fixture checks
this with two replicas of the same document.

The SDK identity under `PROFILE/aether` belongs to this installation. Reuse
a current profile with the same role and host. If startup reports an earlier
experimental profile, keep the files and choose a new profile. This example
has no managed update or rollback path.

Clients print historical lines as `SNAPSHOT` and live lines as `APPEND` with the
elapsed microseconds from event creation to local publication. This includes
transport and model processing. Between machines it also includes clock skew.
