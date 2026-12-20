# Native Google sign-in

The ordinary Google button (control 235) routes through the model action to
`EditorSession::LoginWithGoogle`. Client IDs are read from the application's
account authority (command 77); the same authority issues a one-use nonce (75)
and validates the returned ID token (76). Provider credentials, authorization
codes, verifier and ID token stay in the runtime adapter. They are excluded from
the document, UI publication, USER/LOCAL stores and diagnostic recordings.

## Android

The native adapter uses Android Credential Manager's explicit
`GetSignInWithGoogleOption`. It supplies the authority's **web/server** client ID
and exact nonce; this is the intended audience for backend ID-token validation,
not an Android client-ID substitution. No Firebase configuration is required.

The Google Cloud project must also contain an Android OAuth registration for
`com.apptraverse.sharededitor` and the actual signing certificate SHA-1. A Debug
certificate and a distribution certificate are separate registrations. The app
does not create a Cloud registration or invent a certificate binding.

Cancellation, activity destruction and session sign-out invalidate pending
callbacks. The private JNI byte buffer is erased after completion. Errors expose
only fixed categories, never provider exception text or token contents.

## iOS

The native adapter uses `ASWebAuthenticationSession` with PKCE S256. Provision an
actual **iOS** OAuth client for the built app's bundle ID through the existing
owner command:

```text
shared_editor_authority_cli --password-file PRIVATE_FILE AUTHORITY_UID PRIVATE_PROFILE shared-editor OWNER_EMAIL google-set ios IOS_CLIENT_ID
```

This is public deployment metadata, not a client secret. Existing desktop and web
configurations retain their own audiences and generations. An absent iOS entry
leaves the Google action unavailable with an explicit configuration message.

The redirect is the dot-reversed client-ID scheme followed by
`:/oauth2redirect` (one slash). The native session validates the exact scheme,
path, random state, single query keys and bounded code; fragments and foreign
hosts are rejected. The code is exchanged at Google's fixed HTTPS token endpoint
with the original verifier and redirect. HTTP redirects are rejected and the
exchange uses an ephemeral session without a cache, cookie jar or credential
store. The authority verifies the ID-token audience and nonce. Cancellation
invalidates both the browser and token exchange and ignores late completion.

The SwiftUI application starts its model once after configuration; sign-in is
launched only by the explicit Google action. The provider owns the system browser
boundary, while ordinary editor content and layout remain SwiftUI.

## Verification boundary

Android provider Java compiled against the actual API-34 `android.jar`,
Credential Manager 1.3.0 and Google ID 1.1.1 in an isolated temporary directory.
This checks the real provider API signatures; it does not prove a Google account
login. The complete armeabi-v7a Debug APK then built, passed manifest/signing
verification and was installed with existing app data retained on Android API31.
With the host-produced native supply, backing installation took 55ms and the
model's first publication arrived after 16.62s. The previous on-device Debug
distillation alone took 87.24s. Ordinary editor Debug startup consumes the
authored supply. The [standalone exporter](README.md#author-the-ui-supply)
and producer tests run separately.
The physical control smoke was blocked by an unrelated Jump overlay hiding the
editor; Unicode/Undo/Redo/cold restore of this APK are not claimed as PASS.
The reusable device test is `android/tests/native_google_startup.py` and never
invokes the Google action or enters credentials.

Native backend tests separately exercise iOS audience isolation and nonce
binding using an explicitly isolated verifier fixture. Apple compilation and
real interactive consent require the Apple build/registered client environment.

For acceptance, sign in with a consenting Google test account, cancel once and
retry, then cold reopen the native account session. Verify a late result after
sign-out cannot restore the prior account. Google subjects must first be linked
explicitly to the internal account, per the existing authority access policy.
Do not record token bodies or automate the system authentication dialog.

References: [Android Credential Manager](https://developer.android.com/identity/sign-in/credential-manager-siwg),
[Google native redirect and PKCE parameters](https://developers.google.com/identity/protocols/oauth2/native-app),
[Apple system authentication session](https://developer.apple.com/documentation/authenticationservices/aswebauthenticationsession).
