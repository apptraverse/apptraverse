# UpdateLab – performed checks, 2026-11-22

Checked a separate opt-in `examples/update_lab` on top of the AppTraverse main
`4bd5f1d9`. Normal WindowCatalog and its Debug/S0 profiles have not changed.
This is a functional verification of this example, not a complete audit of Canon or all of them
appTraverse platforms, instructions: [UpdateLab](../update_lab.md).

## Environment and assembly

- Windows x64, Visual Studio 2022/v143, MSVC 19.44, Debug.
- Ubuntu in WSL2, clang 18, GTK 3, Debug.Native GTK window checked with
  `GDK_BACKEND=x11 xvfb-run`; It is a true Linux ELF/GTK, not Wine.
- SDK `4163a08ebf8a841bbb4f1f21319143e792b1399a`, separate assembly
  a copy and existing no-exceptions patch v2. The original SDK checkout did not change.
- TCP cloud route, the separate identities of the component provider and the bootloader.
  UpdateLab uses its own configuration, does not change the UDP configuration of the chat.
- zstd 1.5.7, application checksum/signature missing
  Zstandard frame is disabled. Bytes are directly compared when checking deltas.

On both platforms assembled `update_lab_pack`, `update_lab_provider`,
`update_lab_launcher`, `update_lab_e0/e1/e2`, `update_lab_state_test`.
Both build-scripts are complete: incremental build, state-test, and publication
Linux additionally creates copies of ELF without debug sections
`-LinuxBinaries` read the ELF from WSL UNC and published a general catalog of 23
components for two operating systems and four deliveries
the default byte coincided with the catalog used in the acceptance tests.

The audit revealed two problems with CMake: CRLF in the patch context of the common Windows/WSL
folders and the indirect dependence of runtime on telemetry include
`AE_OBJECTS_RAW_TELE=OFF`. The application of patch now allows for the distinction of gaps
runtime clearly links to the already used telemetry library.
The builds after the fixes went through. This isn't a change to the SDK network protocol.

## Native States and Packer – PASS on Windows and Linux

`update_lab_state_test` checks:

- A complete native graph with localization objects; R1 does change the translation
  R2 does contain a new Deutsch object.
- The exact equality of the native image to the result of successive application
  R0→R1→R2→R3 delta.
- Deleting objects, classes and S-layers, tombstones, empty maps,
  replace the tombstone with a conventional object and maintain the scope metadata.
- Deflection of the delta with another initial R without changing the active state.
- Download the new S1 through the native origin of the old clone, save ObjId, and
  inherited S1 is not assigned to the USER.
- Assembly of native transport Frame from rearranged and repeated parts,
  including overlapping parts with a changed partition size.

Separate Windows CLI pass `full`, `delta`, `apply`, `inspect` relative
the names of the output files passed; the resulting R1 byte is equal to the published
Native R1: Short names without a parental directory are supported.

## Native window – PASS on Windows and Linux

`--native-smoke` provides commands via Win32 controls/WM_COMMAND and GTK signals
then through ModelObjectProxy, model Events, publication, and a separate UI mirror.
Checked this text native label, selected line native language listbox,
creation of a third clone and a local speed limit of 65,536 B/s
Russian/R0, condition `activated`, And the process closes the window.

Final markers:

- `artifacts/update-lab/native-win-final/native-smoke.ok`.
- `artifacts/update-lab/native-linux-x11-final/native-smoke.ok`.

An additional GTK pass with automatic backend selection has also been completed
but issued GDK seat warnings in WSLg. Final certificate above uses
explicit X11/Xvfb. Manual desktop mouse/keyboard acceptance is not stated here.

## Process Matrix – 31/31 PASS

```powershell
python tools/test_update_lab.py --windows-bin build/win-update-lab/examples/update_lab/Debug --linux-bin /home/nickc/update-lab-build/examples/update_lab --store artifacts/update-lab/store-native-final --run artifacts/update-lab/process-native-final
```

Data: `artifacts/update-lab/process-native-final/results.json` singular
Snapshot/log of each run. The file source is explicitly selected here.

Cold USER/LOCAL recovery, translation replacement, language addition
getting a nearby native delta, forced kill in the middle `.part` and the pump.
Until the packet is ready, the old R/language is stored; after the packet is ready, it is changed together.

Real E0→E1 process tested, S1 in old and new prefab clones, unchanged
ObjId, S0 override, custom S1 override and saving it to the old E0
during R3→R0→R3, updates do not replace custom clones with new ones.

Real E2 ended before health recognition; launcher restored USER/LOCAL
and he launched E1. He took a separate health timeout. Another launcher was forced
killed during live unconfirmed E1: lock held profile until exit
the next launch rolled back the trial and restored the previous state.

The unavailable source error became persistent DownloadNode/error Event
retained the same language; after a restart with a working source, the intention was terminated.

USER exports - one compressed `.ats`. Windows→Linux import saved ObjId, note,
the language, R and S1 overrides, downloaded the Linux E1, saved the Linux device/rate.
Windows port saved the same ObjId and Windows LOCAL, transferring
installations/SDK identities/cache were not portable.

## Real client Æther - 4/4 PASS

```powershell
python tools/test_update_lab_cloud.py --bin build/win-update-lab/examples/update_lab/Debug --provider CLIENT_UID --run artifacts/update-lab/cloud-native-final
```

Separate `update_lab_provider` served `store-native-final`; file source
both sides are real SDK clients over the cloud route.
Outcome: `artifacts/update-lab/cloud-native-final/results.json`; requests/blocks
fixed in `artifacts/update-lab/provider-native-final/provider.log`.

1. The bootloader process is actually killed after the first accepted Deutsch block
   the publication is still R0/English.
2. The new process restores DownloadNode and `.part`, I finished the remaining blocks,
   one commit included R2/Deutsch, saved the portable note.
3. Through the same client received R3, its language and the real Windows E1 component
   2,074,655 B. Launcher launches E1, receives health confirmation
   old clones showed S1 prefab.
4. Through the same download supplier, the real E2 component 12,001 B. E2 dropped to a low of
   the launcher has restored the E1 and user state.

Cached Startup Candidate Does Not Create an SDK Client Unnecessarily: Complete Set
it is already ready before the trial, so health does not depend on the second registration / download.
Repeats of parts of the SDK are collected by offset/request ID; no application checksum.

Additionally, the vendor was stopped and launched with the previous SDK profile:
the same UID is saved, and then a separate native Linux process is saved through its own UID
sDK-client downloaded Russian package 393 671 B from Windows-supplier and
atomically turned it on. `cloud-linux-native-final.json` containing `activated/ru`,
a saved note and a Linux device `artifacts/update-lab/` near
with him `provider-native-final/provider-restart.log`.

## Compression

[Methodology, numerical results and codec selection](../update_lab_compression.md).
Canonical full imagery includes localizations Demonstration 384 KiB
language delivery envelopes are not included in native corpus and do not improve statistics.

## Deletion of file signatures

After clarifying the prohibition of file signatures deleted field/value `ATSTATE1`;
the codec is switched to Zstd magicless, without the standard magic and checksum.
The metadata packet takes up 24 B. `state_test` checks for the lack of a magic field
Magicless frame header, deactivated checksum and previous full/delta/S1 scenarios.
Windows/Linux incremental Debug builds and these state-test PASS; native controls
Smoke PASS on Windows and GTK/X11, new PASS 31/31 process matrix:
`artifacts/update-lab/process-no-signature/results.json`. Including repeated
USER round-trip, partial resume, native E0/E1, E2 rollback and interrupted trial.
New complete images, delta, language and EXE were used from `store-no-signature`.
Previous profiles and historical evidence preserved; old experimental
The delivery format does not load automatically. the Native USER/LOCAL format has not changed.

In addition, the new magicless language package has passed a real cloud-delivery
through a separate Æther supplier: `cloud-no-signature.json` containing
`activated/ru`, component size 393,639 B, original English remained active
before `ready`. Logs: `cloud-no-signature.log`, `provider-no-signature/provider.log`.

## Boundaries

Physical Linux computer, actual Windows 7, Release, Apple/Android/Web
The OS-image upgrades and the full accessibility/DPI matrix did not start.
Prototype assumes correct delivery. Damage to packages, validation
authenticity, cryptographic digest and production hardening were not added.
Numbers and IDs of published components are considered immutable; reassembly
Fixture under the same ID requires a new test store / profile.

## Version Delivery and Update Resolution Service

Rerun is performed in Windows x64/v143 Debug and Ubuntu/WSL2 clang Debug based `c7e14794`. Both `update_lab_state_test` the tests cover, among other things, future E3 in the service response, platform availability restriction, part-boot byte residue, transition of the optional root to the built-in state, and an error with the missing edge of the chain.

Windows-packer `-LinuxBinaries` published four full deliveries for the two platforms and a shared directory of 24 different components. All eight R/platform combinations tested full executable, launcher, debugging characters and SDK dictionaries with build.json. 400 general state files, descriptions, layers, languages and deltas in independent Windows and Linux publications matched by byte `artifacts/update-lab/device-releases`.

| Verification | The result achieved |
| --- | --- |
| Clean installation | Windows directly from images R0, R1, R2 and R3. Linux from R3. First UI is ready, English is built in, component traffic is zero |
| Detection | Publication from R1 expanded to R3 in the same directory. The next start of the previous installation saw R3/E1 |
| Leap R0→R3 | Three neighboring deltas of the base (183, 137 and 172 B), two deltas of inactive Russian (172 and 143 B), Windows E1 (2,036,733 B). Total 2,037,540 B, exact match with the service response. After activation, Russian is selected without a block request. On R3, the next request announces the remainder 0 B |
| Activation and recovery | Prepared candidate E1 runs autonomously. Played the boundary of failure after writing installed.bin with the previous USER and stored intent. Already the first publication contains the agreed R3, Russian, user note and the old ObjId |
| Process matrix | 43/43 Includes kill/resume, E0/E1, S1 at clones, go back, save S1 override to old E0, crash E2, timeout and interrupted trial, Windows→Linux→Windows USER with saving LOCAL |
| Native windows | Win32 and GTK/X11 went native-smoke via Xvfb `shipping-win32` and `shipping-gtk`. Two successive runs of a regular PowerShell script opened the native R3/E1 window with health confirmation and vendor reuse |
| The Real Æther on Windows | 4/4 Supplier's separate UID, Deutsch cliff and pump, E1 delivery with health check, faulty E2 delivery and rollback |
| The real Æther between the OS | Linux received from a Windows vendor `delta/0/1`, `delta/1/2` and `language/1/ru`. The application activated R2/Russian. The file source was not transmitted to this client |

Reproducing process checks from the root of the repository:

```powershell
python tools/test_update_lab.py --windows-bin build/win-update-lab/examples/update_lab/Debug --linux-bin /home/nickc/update-lab-build/examples/update_lab --store artifacts/update-lab/device-releases --run artifacts/update-lab/process-new-run
python tools/test_update_lab_cloud.py --bin build/win-update-lab/examples/update_lab/Debug --provider CLIENT_UID --run artifacts/update-lab/cloud-new-run
```

The results of the final run are in `artifacts/update-lab/shipping-process/results.json`, `verified-cloud/results.json`, `shipping-cloud-linux.json` logs of relevant processes within `artifacts/update-lab/`. In an intermediate Linux build, one object file contained the previous definition of Catalog. This was confirmed by GDB for different sizeof in caller and caller code. The final run was performed after recompilation of dependent targets on both OSes. The physical Linux computer and Windows 7 remain outside the executed matrix.
