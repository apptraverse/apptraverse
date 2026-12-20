The desktop release commands are in [tools/shared_editor_release.md](../../tools/shared_editor_release.md).

The common UI uses native control IDs across Win32, GTK, Android and Web:

| ID | Action |
|---|---|
| 206 | Document editor |
| 204 / 205 | Undo / Redo |
| 218 / 222 | Bounded language / release lists from the actual catalog |
| 220 | Use language; selecting an absent language also starts its durable download |
| 225 / 226 | Pause / Resume |
| 224 / 227 | Atomic data activation / launcher restart activation |
| 232 / 233 | Personal native USER clone label / inherited prefab badge |
| 229 | Deliberate local Document Apply fault |
| 230 | Deliberate UI-logic Event fault, conditioned on the observed viewport width |
| 231 | Replay the last local fault in an isolated native runtime |
| 234 | Separate deliberate malformed UI-publication decoder fault |
| 235 | Sign in with Google or link a Google identity to the signed-in account |

The primary document precedes the optional lifecycle controls. Use the host's
native overflow scroller to reach the diagnostic and personal-control rows.

The status area shows the signed-in editor account. The document owner has
an Invitee email field for the guest's editor account. A failed submission
clears the copyable invitation and reports the error. After a successful
submission, wait for Invitation ready, then use Copy invitation. The guest
pastes the entire invitation into the join field and selects Join.

For the USER clone acceptance, launch a packaged R0 image with a private profile,
edit control 232, close and reopen the same profile, then install R2. The same
typed clone retains its own S0 label and inherits `S1 / R2` in control 233. A
compatible data downgrade to R1 removes the inherited badge and keeps the label.
The native preference root lives in `<profile>/ui/user.bin`; its exported graph
excludes the projected document/UI root and the supplied prefab source. LOCAL
placement/settings remain in `<profile>/ui/local/user.bin`.

For faults, first edit an owned document and let its native command finish. Each
fault checkpoints normal state before the failing Apply. Restart the same profile
and verify the document and personal label. The deliberate fault Event never
enters SharedSync or the portable document journal. Replay without starting a GUI:

```text
shared_editor_debug_replay <profile>/local/debug/last-fault.atd
```

The command intentionally aborts again at the captured native boundary. Model
records contain a native pre-Apply Document snapshot and actual Event; UI-logic
records contain the initial native UI snapshot and actual Event; decoder records
contain the native UI checkpoint and exact malformed structural ingress. These
are distinct scenarios. Native views remain unmounted in standalone replay.

In a regular S0 profile the document and its edits belong to USER. Endpoint
state, delivery journals and device UI state belong to LOCAL. The private
replica checkpoint commits the two scoped partitions together, and the USER
export contains the portable document graph. Open a new profile for this S0
shape and keep previous experiment files intact.

In the managed acceptance run, four noncompacted native ingress envelopes retain
a bounded recent history
(`ingress-0.atd` through `ingress-3.atd`, at most 2 MiB each). The latest failing
input is separate and limited to 16 MiB. The sequence resumes from existing
records on cold launch. Passwords, account tokens, invitation bearers, OAuth
proofs and push addresses never enter these graphs. No full heap dump is taken.
Web waits for the IDBFS completion before applying a deliberately failing input.

Cold startup enqueues the unreceipted fault once. The account worker waits for
validated identity and retries by its service deadline while the document and UI
are idle. Only an authenticated same-ID immutable Finish receipt permits writing
`delivered.atr`; chunk acceptance is insufficient. Upload carries the latest fault
envelope; the recent ingress ring remains local.

The executed Windows headless checks include actual process abort, native cold
checkpoint and exact replay abort for all three scenarios (52.52s), and native
USER clone edit/cold R2 upgrade/R1 rollback with UI-mirror badge projection
(79.06s). These tests do not certify physical native controls, live Google/APNs
credentials, or a live backend upload. The real Web lost-USER regression is
[web/tests/cold_reopen.py](web/tests/cold_reopen.py).

The Web Google runtime uses the provider's [GIS JavaScript API](https://developers.google.com/identity/gsi/web/reference/js-reference)
and [FedCM button flow](https://developers.google.com/identity/gsi/web/guides/get-google-api-clientid#cross_origin_opener_policy),
preserving the editor's COOP/COEP worker policy. Its isolated bridge test checks
authority nonce propagation, private native completion, buffer wiping, cancellation
and rejection; this is not evidence of a successful real Google login.

Desktop Win32, GTK and macOS use the existing system-browser authorization-code
flow with PKCE. Configure absolute `--google-python` and `--google-helper` paths
(the helper is `services/shared_editor_accounts/google_login.py`), or the matching
`APPTRAVERSE_EDITOR_GOOGLE_PYTHON` / `APPTRAVERSE_EDITOR_GOOGLE_HELPER` environment
variables. The launcher script accepts `-GooglePython` and `-GoogleHelper` too.
The actual desktop client ID is fetched through public account command 77; the
operator does not supply an arbitrary audience. Web uses command 77 for `web`,
binds command 75 to that type and the real sender, then returns the transient GIS
proof through the same native command 76. There is no JavaScript account/merge
model, and the editor remains event-driven while the provider UI is open.

For a new Google linkage, first sign in with the editor account password. Choose
**Link Google account**, complete consent in the browser, and check **Google
account linked** in the status. Sign out and use **Sign in with Google** to
verify the linkage. Linking requires the account session even when the two
email addresses match. On desktop, **Google browser helper is not configured**
means the two local paths are missing. **Google sign-in is not configured for
this platform by the application owner** means the service has no usable
published OAuth configuration for that client type.

Android now uses native Credential Manager's explicit Google button flow with
the authority's server/web client ID and nonce. The Debug APK built with the
real provider dependencies and passed APK/manifest/signing verification. Physical
control interaction on this APK remains blocked by a foreign foreground overlay
on the API31 device; native model startup/publication was observed. iOS
has an Apple-only system `ASWebAuthenticationSession` + PKCE adapter using a
separately provisioned authority `ios` client ID and a validated reverse-CID
redirect. Native account-wire tests and the isolated production backend tests
pass for the iOS type, nonce and audience separation. This source addition has
its own Apple CI boundary; the earlier Apple base startup/projection PASS does
not prove Google consent. Actual Android/iOS Google consent remains NOT RUN
without the corresponding registered app client/certificate and consenting
account. See [native mobile setup and evidence](GOOGLE_MOBILE.md). APNs/FCM/Web
Push remain separate runtime token callbacks.
