# UpdateLab

UpdateLab is a standalone example of the AppTraverse for Windows x64 and Linux x64. One native window shows the translation, list of languages, available versions, user note, prefab clones and download progress. A separate Æther client is responsible for delivering state, translations and executable file.

It's a separate stand from [canon](architecture/DistributionCanon.md).
Its own launch points and isolated profiles demonstrate conditional
E0/E1, S1 layer, trial launch and local return points
AppTraverse follows the S0 contract with appropriate delivery and its
separate roots of USER and LOCAL.

## Simple Lifecycle Application for Windows and Linux

The window contains two languages and a list of versions. English is included in R0. When selecting Russian, the client receives the real package via Æther and adds an artificial delay at 64 KB/s. During downloading, English remains active. After using the entire package, the text, signatures and selected language are switched simultaneously. When the window is closed, progress is saved and active loading continues from the next block after launch. The pause button saves the confirmed blocks and changes to Continue.

While downloading, language selection, version listing, and update verification are available; directory verification goes parallel; selecting another language or version sets a new download target, and the received blocks of the first target remain in the cache.

The life cycle panel is opened for the named application (`--app`). On both platforms, it shows the installed version, languages and releases, check and offer updates, actions for data and executable file, pause progress and status. Classic mode also shows portable note, prefab clones, connection speed, import and export of USER, trial failure.

```powershell
./tools/build_update_lab.ps1 -BuildDirectory build/win-lifecycle -BuildOnly
./tools/start_update_lifecycle.ps1 -Provider $ProviderUid -App lifecycle-pause-demo
```

The script sets a full local R0/E0 on the first run. The next run opens the state of the same device `-DeviceRoot` for a separate installation or `-App lifecycle-demo-alt` for the second annex.

- **Version** it switches to a new release via direct deltas, and the list also shows the available local return points, and if the release needs a different EXE, the application restarts through the launcher.
- **Check for updates** in R0, the main directory offers R3/E1 and shows the remaining volume for each mode.
- **Update only .bin** it uses a chain of native states and a delta of already established languages, keeping E0 running. After R0→R3, the window displays R3/E0. The data from all four demo releases are compatible with E0 and E1.
- **Update with EXE** it uses the same target state and replaces the application through a trial run. If it fails, the previous operating system is saved. If the state is already R3, this mode receives only E1.

Parameter `-Provider` receives the UID Æther, which informs the service operator, the request includes the application ID and the component ID. [Results of the inspection on November 23](validation/update-lab-lifecycle-2026-11-23.md).

## Status placement and Bitmap cache

Example `lifecycle-artwork` it shows two pictures. The first one is available immediately after installation. The second one appears along with the Russian translation after pumping. The pixels can be restored on the device without reference to the service, while the corresponding source codes are installed.

| Distillation solution | What the device gets |
| --- | --- |
| `Embedded` | The layers of the selected root are incorporated into the application and its cache preparation tool, and in the example, this is a small, immutable initial delivery object. |
| `InstallFile` | Compulsory layers `images/Rn/supply.bin`. This is the default placement in the cache version. There's the English text, the main control, and its JPEG. |
| `Download` | The layers fall into the named component. In the Russian package, the second control and its JPEG come along with the translation. The already installed package is updated by neighboring deltas. |

The rule is assigned to the root of ownership by ObjId. The objects of its area and all their layers of ClassId/S retain their addresses — `ImageControl.image` pointer `Image`. The publisher maintains a table of the placement of the roots of the output in `placement.bin`. [Distillation of an example](../examples/update_lab/supply_builder.cpp)

A separate E is provided for each E `update_lab_bitmap_cache` (`.exe` it opens the model with the same set of classes, gets the exact inventory of the version it installs, goes through the objects of the installed part of the graph and allows links to images. On Windows, JPEG reads WIC, on Linux, GdkPixbuf. The window gets to the finished Bitmap through the publication of the model. The same helper can be called manually to reassemble the cache of a specific profile.

```powershell
./tools/build_update_lab.ps1 -BuildDirectory build/win-lifecycle -BuildOnly
./tools/start_update_lifecycle.ps1 -App lifecycle-artwork -BitmapCache -Provider $ProviderUid
# For the installed E0
$device = Join-Path $env:LOCALAPPDATA 'AppTraverse/LifecycleDemo/app-lifecycle-artwork-bitmap-cache'
$installation = Join-Path $device 'installation'
$deviceProfile = Join-Path $device 'profile'
& "$installation/slots/E0/update_lab_bitmap_cache.exe" --profile $deviceProfile --descriptor "$deviceProfile/local/installed.bin"
```

The key consists of the ObjId of the original image, its revision, the recipe version and the result profile. In this example, the profile is the BGRA32 platform and format `profile/local/bitmap-cache-v1/<platform>/bgra32-native/<ObjId>-r<revision>.bmp`. When you change a recipe, the converter and the application get a new version of the key. Changing the translation or switching to another E with the same recipe allows you to use the old Bitmap. USER transfers the selected language and user data. The target device prepares its own cache.

| Action | Expected result with an initially empty cache |
| --- | --- |
| Install R0 | One Bitmap is ready for the main picture. |
| Download Russian on R0 | One Bitmap is added, and the window simultaneously publishes Russian text and a picture. |
| Go to R1 | The text changes. Both previously assembled Bitmaps are reused. |
| Go to R2 | The JPEG of the main image changes. The next revision is created. |
| Switch to R3 with Russian installed | The JPEG of the Russian package is updated, including when English is selected. |
| Return to R0 | The window uses Bitmap again from previous revisions. |

The pair E0 and E1 in the example uses a single recipe. The publisher checks that for compatible releases, the Embedded section matches the EXE build input `supply.bin` if you change a common built-in object, you need to reassemble the result profile and the version of the recipe [cache](../examples/update_lab/bitmap_cache.h). [Results of the audits](validation/update-lab-bitmap-2026-11-28.md)

## The launch of the classic UpdateLab

On Windows from the root of the repository, Visual Studio 2022/v143, Debug.

```powershell
./tools/build_update_lab.ps1
./tools/start_update_lab.ps1 -InitialRelease 1
```

The first launch puts the selected delivery from the full image. The next launches use the active slot of the same setup. By default, the client reads the catalog and components from the same setup `-StoreDirectory`. Indicate `-Provider <UID_Æther>` for network delivery `-Profile` and `-Installation` it allows you to create a separate device.

For general delivery, first assemble the Linux binaries in WSL, then hand them over to the Windows packer.

```sh
bash tools/build_update_lab_linux.sh /home/nickc/update-lab-build
```

```powershell
./tools/build_update_lab.ps1 -LinuxBinaries '\\wsl.localhost\Ubuntu\home\nickc\update-lab-build\update-lab-package'
```

One client serves both platforms. Windows script writes to `artifacts/update-lab/lzma1-releases`, Linux script - in `artifacts/update-lab/lzma1-releases-linux`. The Windows script has parameters `-Store` and `-Through`, In a Linux script, the path is overridden by a variable `UPDATE_LAB_STORE`. Component names are linked to versions. For a reassembled prototype with different content under the same numbers, enter a new catalog.

An example of installation directly on R3 followed by operation via Æther.

```sh
./artifacts/update-lab/lzma1-releases-linux/images/R3/linux-x64/update_lab_launcher \
  --image ./artifacts/update-lab/lzma1-releases-linux/images/R3 \
  --install /tmp/lab-install --profile /tmp/lab-profile --provider PROVIDER_UID
```

To check for updates and add-ons from the local directory, replace `--provider PROVIDER_UID` on `--store ./artifacts/update-lab/lzma1-releases-linux`. To install the image directory, the launcher and the full executable file of your platform are enough. When transferring Linux binaries through Windows, reserve the right to launch the launcher (`chmod +x`). Launcher grants rights to the installed application.

To manually check, start with R0 in a fresh profile. Select Russian, wait for the switch, and go back to English. Now select R3. After the restart, the old clones will have S1. Re-select Russian will work without download. The crash check button launches the E2 candidate and returns the working E1. To check the pump, select a slow connection, start the first Deutsch download, and close the window as you progress. Launch the application with the same profile.

To reproduce the appearance of the update after a while, publish the same set of binaries with `-Through 1`, install R1 and close the application. Repeat the publication in the same `-Store` on `-Through 3`. At the next start, R1 will receive an R3/E1 offer from the service running and the remaining download volume.

## Releases and composition of distillation

| Delivery | Change of change | Executable file |
| --- | --- | --- |
| R0 | English built-in. Russian available on request | E0 |
| R1 | English and Russian greetings changed | E0 |
| R2 | Added downloadable Deutsch | E0 |
| R3 | Prefab receives TextObject/S1, updated Russian line of readiness | E1 |

E2 is a separate intentionally faulty candidate for rollback testing. When selecting R0/R1 with active Deutsch, English is turned on. Unmodified user clones receive S1 as a normal download via Deutsch `Obj::origin_id()`. Their ObjId, custom S0, and explicit S1 override are saved as you go back and forth.

`DistillRelease` into `supply_builder.cpp` it gives you a list of downloadable roots `LocalizationState` stores code and links to individual `LocalizedString` the distiller puts the root and the objects of its domain in one partition. All the roots unmarked remain in full built-in state. The address of the object and its layers are the same in both cases. For visible progress, the downloaded languages in the demo graph have a stable 384 KiB of data. Changing one line generates a delta of the corresponding layer.

An example of a service directory reduced to one version.

```text
catalog.bin
images/
  R3/
    release.bin
    full.ats
    full/<ObjId>/<ClassId>/<S>
    full/<ObjId>/.scope
    downloads/
      ru.ats
      de.ats
    windows-x64/
      update_lab.exe
      update_lab_launcher.exe
      update.ats
      telemetry/
    linux-x64/
      update_lab
      update_lab_launcher
      update.ats
      telemetry/
    deltas/from-R2/
      state.ats
      state/<ObjId>/<ClassId>/<S>
      state/operations.bin
      downloads/ru.ats
fixtures/<platform>/broken.ats
```

Every day `images/Rn` self-sufficient for the new installation `full/` file on the S-layer, in `full.ats` — - the same basic state for single file delivery `downloads/` it contains a full copy of every optional package of this version. In the normal installation, these files remain with the vendor `deltas/from-Rm/` neighboring direct transitions are placed in Rn. `operations.bin` describes deletions, tombstones, and domains for an unpacked view. A packaged delta contains all of that data within a single file.

The full PE or ELF lies next to the launcher `update.ats` it's designed for network updates `telemetry/` the packer puts the symbols and the SDK decoding directories provided by the assembly `--<platform>-e<N>-symbols` and `--<platform>-e<N>-telemetry`. These files remain with the publisher during network updates.

`release.bin` describes a specific image, its E, language roots, revisions and packet IDs `catalog.bin` it's built by the packer and published atomically after the files are written, the customer gets a response to the service request, the service re-reads the directory when the request is made, so the already running vendor sees the pre-published versions.

## What the application requests from the service

At a normal start, the device sends `resolve-update` the query contains the platform and resource profile, the current R and E, the exact ID of the installed variant, the purpose (last or specific R), the selected language, the optional packages with revisions installed and the components bytes already received. The answer contains the available versions for this platform, the target R / E, the ID of the executable file when replaced, the status and resource chains, the size of components, the amount and the balance of bytes of the payload.

For example, on R0/E0, the user downloaded Russian and returned to English. When R3 is published, the plan includes the following components.

1. Three adjacent deltas of the base state R0→R1→R2→R3.
2. Two deltas of the installed Russian. The first changes the greeting at the transition R0→R1. The second changes the readiness bar at the transition R2→R3. On R2, the Russian data retains the revision 1.
3. One full E1 target platform Deutsch will remain available for a separate query.

When you first select a new language, the service includes the full package of the target version. When you transition the installed resource to the embedded state, a new base is used. When you skip the mandatory delta, you miss its ID. The response when you launch shows the sentence in the window. The choice of the version line applies the update `--latest` it uses the last version available from the command line, and once it's resolved, the target is fixed for upload time.

## Status of device

| Pathway | Owner and contents |
| --- | --- |
| `profile/user.bin` | Native USER, active R and language, note, ObjId clones and user layers |
| `profile/local/user.bin` | Native LOCAL, device name, position and size of window, speed limit |
| `profile/local/installed.bin` | Identified image and audit of all identified optional resources |
| `profile/local/transfer/user.bin` | Native DownloadNode, Intent, Progress, Readiness, and Error |
| `profile/local/packages-lzma1/` | Received packets, restored native states (`*.native`), incomplete files `.part` |
| `profile/local/packages-lzma1/prepared-plan.bin` | A fixed plan to complete activation and standalone trial run |
| `profile/local/download-identity/` | Client Identity of Æther Device |
| `installation/` | Launcher magazine, EXE slots and rollback snapshot |

The download is in the workflow. Progress, readiness and error enter the model as Events of the DownloadNode object. The block is first written and reset to the disk, then progress is saved. When the startup is restarted, the bootloader truncates the uncommitted tail and continues from the confirmed position. The old text remains visible during the loading. Once the base, all installed resources and the executable file is ready, the model stores the language and R with one UserChanged and publishes the finished interface. When interrupted between replacements USER files and local inventory, the application completes the prepared activation before the first publication of the interface.

When replaced, the EXE launcher stores the USER, LOCAL and the list of installed resources. The candidate is launched from another slot and confirms serviceability after applying the state and consumption of the UI publication. Failure, timeout or interrupted trial restores the snapshot and the previous slot. The cache of downloaded bytes remains on the device. For manual return, the launcher stores the first release ID and the composition of previously confirmed local installations in the installation/release-history/. The return applies the stored delivery and transfers the compatible current USER and LOCAL. Intermediate releases do not start the return on the old release chain with the conservative release.

Export and Import carry a single compressed USER file. The target setup stores its own settings, identity, platform executable, and resource inventory. If the imported R and language require components, the client receives them on the target device.

## Packer and inspections

```text
update_lab_pack full user.bin 0 R0.full.ats
update_lab_pack delta before.bin after.bin 0 1 R0-R1.delta.ats
update_lab_pack apply before.bin R0-R1.delta.ats 0 after.bin
update_lab_pack inspect R0-R1.delta.ats
```

Team team `update_lab_pack publish` it collects catalogs of layers, calculates straight deltas between neighboring Rs, compresses contents, and writes down `catalog.bin`. Both assembly commands from the launch section invoke this mode.

All full states, deltas, languages and EXE updates use a single-threaded LZMA1 encoder from a 7-Zip SDK. Maximum level 9 is selected and maximum length of fast search is 273 bytes. Encoder reduces the vocabulary to the input size. After the previous 24 bytes of metadata, 5 bytes of decoder parameters and one raw stream of LZMA1 with an end marker. The package has no magic and checksum. The client applies the delta chain to the native state and saves the result in the local cache. After the previous 24 byte metadata, only the explicit export of the USER requires. [Compressor analysis and decoder size](update_lab_compression.md).

**Stand compatibility.** The publication uses a 5 format directory and protocol
former LZMA1 directories and customers without presets are served through
the declared path of compatibility. [Historic transition stand with Zstd](validation/update-lab-lzma1-2026-11-23.md).

```powershell
python tools/convert_update_lab_user.py old-user.ats new-user.ats --packer build/win-update-lab/examples/update_lab/Debug/update_lab_pack.exe
```

`update_lab_state_test` checks the native layers, the compliance of deltas to the full image, the behavior of S1/origin, typed lazy links, replay and resolution of chains. `tools/test_update_lab.py` it runs the full script on Windows and when you run from Linux. To check the exchange of USER from Windows, specify the catalog of already assembled Linux binaries through `--linux-bin`. `tools/test_update_lab_cloud.py` verifies delivery through a real Æther client `--native-smoke` exercise real Win32/GTK controls and UI mirror. [Audit and repetition commands](validation/update-lab-distribution-canon-2026-12-19.md)

[Check LZMA1 on Windows/Linux](validation/update-lab-lzma1-2026-11-23.md). [Results of previous delivery](validation/update-lab-2026-11-22.md).


## Presets of one version

Option `--device-presets true` adds variants to named images with
Bitmap-helper in full image next to `release.bin` lay `presets.bin`.
The packages are under `presets/<name>/texture.ats`. The usual reference is retained
`ImageControl.image` identity `Image`. The main JPEG is placed in one of the
the image of the Russian translation remains part of the language package.

| preset | Entrance on the device | Available detail of the example |
| --- | --- | --- |
| `full-source` | Original JPEG | Up to 240 px |
| `compact-source` | JPEG with reduced resolution | To 96 px |
| `ready-bc1` | Ready-made BC1 sRGB blocks with mip levels | To 96 px |

The v3 protocol transmits formats, size limit, preference for the finished result, and
the directory returns the variant and the effective parameters.
During pumping, the device holds a fixed plan between variants of one R
the texture component changes. EXE and languages keep their revisions
the same line can be updated with a direct delta from the exact base.

Detail button changes USER preference through Event.Decreased detail
from the available data is prepared in the background
the client requests a compatible version. The old image remains
visible before the publication of the new `--texture-on-demand`, so that at the remote
open the window and prepare it in the working stream
the usual preparation for installation uses one EXE assistant.

On Windows, capabilities are determined through D3D11, on Linux, through available options
eGL/OpenGL context: In the absence of available hardware context, the client
if the BC1 is selected, the assistant either takes the ready-made JPEG
blocks from the installed component, or prepares a local state with blocks
updateLab Win32 and GTK show native Bitmap
which the assistant prepares for the preview.
In order to check the different profiles `--texture-formats jpeg` or
`--texture-formats jpeg,bc1`, `--texture-max-size`, `--texture-budget portable|prepared`
and `--texture-quality auto|low|medium|high`.

## Publication

Publisher script transmits assemblies via authenticated HTTPS. Commands and format
requests are described in [integrationist](../services/update_lifecycle/README.md).

[Results of preset checks and local returns](validation/update-lab-device-presets-2026-12-19.md).
