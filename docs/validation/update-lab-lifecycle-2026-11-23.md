# Windows Lifecycle Demo and Multi-Application Service – 2026-11-23

Build Windows x64 MSVC v143 Debug and Ubuntu x64/WSL Clang Debug `apptraverse-lifecycle` deployed on Google Cloud VM `aether-test-server`, zone `us-central1-a`. His UID Æther `a1ea11f9-68b5-4524-adbb-34ff05e595cb`.

| Verification | The result |
| --- | --- |
| Local Pass through Real Win32 Controls | PASS.Two languages.Progressbar changed in English text.Closing occurred after the first block 65,536 B of 399,280 B.Rerun continued with 65,536 B, then activated Russian. |
| Data only and EXE | PASS. R0 offered R3/E0 with data only and R3/E1 with EXE. The first mode downloaded the data chain without EXE. The second, launched after that, requested only E1 and kept Russian localization and ObjId. |
| Switching Version and Updating with a Single Action | PASS.The version list returned the device from R3/E1 to R1/E0.The app again suggested R3.The update button with EXE requested both neighboring deltas and E1 in a single action. |
| Compatibility | PASS. The state of intent in the journal keeps the format of the previous modes. The old LZMA1 v3 directory reads. Launcher rejected the image of another application. |
| Classic UpdateLab | PASS. 44 Windows/Linux process checks, including USER both ways and saving LOCAL, native Win32 and GTK/X11 smoke, state test on both OSes, four scenarios via real Æther on Windows, and separate delivery on Linux. |
| Cloud publication | PASS, the script uploaded `lifecycle-demo` and `lifecycle-demo-alt` after downloading R2–R3, Windows saw the main R3 and the alternative R1 via the same UID. The service's PID survived. On pure R0, the service estimated 556B for data and 1,379,154B for data with EXE. |

Through GCE progressed and pumped Russian, atomic language change, R0→R3 without replacing E0 and downloading E1. Trial E1 opened R3 with the Russian state. EXE transmission on the test route took a few minutes and exceeded the original limit of the verification script 240 s. Restart on the same device continued with a confirmed offset. the limit of the script increased to 600 s. then the selection of R1 switched the application to R1/E0 after downloading the reverse deltas and E0. Re-update with a single press of the verification script 240 s and the second received V1 direct application was already confirmed `active`, `enabled` and `NRestarts=0`.

A regular startup script opened a separate Windows R0/E0 window and showed both available update buttons after receiving the cloud directory.

The results of the local Windows verification are saved in `artifacts/update-lifecycle/acceptance-local-2/results.json`. The cloud run recorded in `artifacts/update-lifecycle/acceptance-cloud.log` and `artifacts/update-lifecycle/acceptance-cloud/continued-results.json`. Regression of the classical application - in `artifacts/update-lifecycle/classic-process/results.json`. [Launch and scenarios](../update_lab.md#simple-lifecycle-application-for-windows-and-linux).


## Pause and work with the window during loading

Corrected assembly published under ID `lifecycle-pause-demo` (R0–R3) on a former Æther client. A local test on real Win32 controls checked the availability of both lists, directory checks and both update buttons during active download. A separate test selected R1 when the Russian R0 was not finished. Progressbar saved 65,536 B of 399,285 B on pause. After closing and opening, the state remained on pause. Pressing Continue resumed loading from 65,536 B and activated Russian after receiving the package. A separate test selected R1 when the Russian R0 was not finished downloading. The version switched locally to R3 mode, and both switched to R0.

On GCE, Windows received R3 for `lifecycle-pause-demo` and R1 for `lifecycle-demo-alt`. Through Æther, progress, availability of controls, catalog check, pause through restart and switch localization after explicit continuation are retested `artifacts/update-lifecycle/acceptance-pause-local.log` and `artifacts/update-lifecycle/acceptance-pause-cloud.log`.

The classic UpdateLab passed the smoke on Win32 and GTK/X11, and the native state test took place on Windows and Linux.
