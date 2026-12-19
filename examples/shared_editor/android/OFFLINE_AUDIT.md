# SharedEditor Android offline audit

Build the Android project with `-PeditorOfflineAudit=true -PeditorAbis=armeabi-v7a`.
This Gradle profile uses application ID `com.apptraverse.sharededitor.audit` and
removes the Internet permission from the merged manifest. Push cannot be
enabled in this profile.

Launch the app normally. It opens an empty, editable local document on a fresh
profile. The status says "Offline audit - local document". Edit, Undo and Redo
use the native document model. The document reopens from private storage after
closing the app. Account, collaboration, push, telemetry upload, and updates
are disabled. The audit APK does not open the regular app's private state.

Verify the packaged result with `aapt dump badging`, `aapt dump permissions`,
and `apksigner verify`. Use a separate application ID when launching or
inspecting the audit package with Android tooling.

## Hardware smoke

The Samsung Galaxy A01 smoke on 2026-12-19 used the ARM32 audit APK
SHA-256 `62D334CBDC07DBF7028851E88C55380B3B40B36716992CBA951B6AA54393EC67`.
The package installed, Android reported `MainActivity` `Status: ok`, and the
process remained alive. The screen was locked, so text entry and visual
restore were outside this hardware run. The Windows native session fixture
covered local editing, Undo/Redo and cold restore with transport construction
treated as a test failure.
