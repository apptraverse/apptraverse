# UpdateLab LZMA1 — 2026-11-23

Windows x64 (MSVC v143 Debug) and Ubuntu x64 in WSL (Clang Debug) are incrementally assembled. Linux used ELF copies after strip and individual characters. Service client local command `update_lab_provider publish` released R0-R3 with 24 components in the common Windows/Linux directory. Profiles and deliveries of the previous format are saved.

| Verification | Executed scenario and outcome |
| --- | --- |
| Native state test, both OS | Full native states and deltas, layer and deletion changes, S1/origin, empty and single-byte inputs, 8192 repeat bytes, deviation of the trimmed completion of LZMA1 |
| Process matrix | Clean installation of each Windows R and Linux R3, announcement of the latest version, accurate evaluation of bytes, deltas in both directions, kill/resume, atomic language change, USER Windows→Linux→Windows, saving LOCAL, ObjId and S1 override, changing and rolling back executable file |
| Independent reading of delivery | Python/liblzma decoded all 28 files in images via FILTER_LZMA1 to the end marker. Dimensions matched. Unpacked PE and ELF bytes matched neighboring executables |
| UI | Native Win32 and GTK/X11 under Xvfb went native-smoke.Both processes recorded native-smoke.ok |
| The real Æther | 4/4 Windows: process stop in the middle of the boot, continue from the confirmed position, activate E1/S1, crash E2 with state return. Separate Linux E0 received R0→R1 and the full Russian package from the Windows vendor via Æther |
| Migration of the previous codec | A new launcher with a new E0 and a separate installation opened a copy of the former native-profile R3. Base, Russian, German and E1 were derived from the new directory. Comparison confirmed the identity of ObjId, notes, S1, inventory, language and bytes of LOCAL. The converter of the former portable USER gave byte the same unpacked data (2321 B), then the application successfully imported the new file |

On the route R0/E0→R3/E1 for installed inactive Russian, the three base and two language deltas totaled 751 B. Including compressed EXE, the plan required 1,344,030 B on Windows and 1,748,773 B on Linux. [Comparison at identical inputs](../update_lab_compression.md#lzma1-delivery-files).

Local results in `artifacts/update-lab/`: `lzma1-process/results.json`, `lzma1-cloud/results.json`, `lzma1-linux-cloud.json`, `lzma1-win32/`, `lzma1-gtk/`, `lzma1-legacy-check/`, `lzma1-packet-comparison.json`. The new launcher has been checked manually. The old protocol 1 client requires a separate bootstrap delivery to fully automatically transition to protocol 2 [protocol](../update_lab.md#publication).
