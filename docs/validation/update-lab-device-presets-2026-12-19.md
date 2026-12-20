# UpdateLab device presets and local rollback

UpdateLab is an explicitly scoped lifecycle experiment. Its complete images,
E0/E1 fixtures, S1 prefab effects, profiles, and launcher entry points belong to
the experiment. The main canon revision used for scope and storage ownership is
`16c18d55c71e931e13c3284232bc6da3bac9fee5`.

## Behaviour covered

- A first installation of R2 records its rollback floor. R2 can be restored
  locally after an update. R1 and releases only traversed by a delta are excluded
  from rollback. An intentional return preserves compatible current USER and
  LOCAL. A failed trial restores the pre-trial state and executable.
- The same R2/E0 selects full JPEG, compact JPEG, or prepared BC1 based on the
  device profile. A same-release preset change downloads only the chosen
  component. Compatible forward plans reuse unchanged variant identities.
- User detail changes through model Events. Local preparation and deferred
  preparation produce the appropriate cache result, including compiled BC1
  where requested. Win32 and GTK display the native Bitmap preview.
- Two isolated profiles on the same build transfer USER, including the detail
  preference and clone identities, without replacing the target device's LOCAL.
  Headless and native runs cover restart with the target supply and profile.
- The desktop publisher uploads over real loopback HTTPS. Bad authorization
  or input leaves the visible catalog intact. The test covers named application
  isolation, duplicate publication, and a catalog with preset packages.

## Repeat

Run from the repository root against incremental Debug binaries. Give each
process run a new evidence directory.

```text
ctest --test-dir build/win-canon -C Debug --output-on-failure -R "update_lab_(state|bitmap_cache)_test"
python tools/test_update_lab.py --windows-bin <bin> --store <classic-store> --run <result-dir>
python tools/test_bitmap_lifecycle.py --bin <bin> --run <result-dir>
python tools/test_update_lab_presets.py --bin <bin> --run <result-dir>
python tools/test_update_lifecycle.py --bin <bin> --seeds <preset-store> --store <preset-store> --app lifecycle-presets-test --run <result-dir> --preset-quality-only
python tools/test_update_lab_publish_https.py --publisher <update_lab_pack.exe> --powershell pwsh --device-presets
```

Linux uses the same process scripts with native binaries, `--linux-bin <bin>`
for the classic matrix, and Xvfb for the GTK interaction. For the TLS test use
`python3 tools/test_update_lab_publish_https.py --publisher <update_lab_pack> --device-presets`.

## Verification

| Check | Windows x64 Debug | Linux x64 Debug, Ubuntu WSL |
| --- | --- | --- |
| Classic lifecycle processes | 44/44 | 44/44 |
| Installed Bitmap processes | 16/16 | 16/16 |
| Device preset processes | 12/12 | 13/13, including automatic JPEG reselection after a change in capabilities |
| State and Bitmap unit binaries | 2/2 | 2/2 |
| Actual native interaction | Win32 language, pause and resume, EXE replacement, local return and the new detail button | GTK3/X11 under Xvfb, detail button, EXE replacement, local return and target-local frame after import and restart |
| HTTPS publication | PowerShell publisher, loopback TLS and Windows packer | Loopback TLS and Linux packer |

Windows also passed the four affected Shared Editor regression checks for
legacy release data, current releases, executable update state, and bitmap
helpers. The Windows R3/E1 launcher test selected prepared BC1 at 96 px using
the actual D3D11 probe. The same image chose compact JPEG at 96 px with an
explicit JPEG-only profile.

The cross-platform R2 round trip transferred USER Windows → Linux → Windows.
The note, clone identities, and High detail preference survived both imports.
Linux retained its own device name, rate, and effective 96 px output. Windows
retained its distinct LOCAL values and effective 240 px output.

Windows final process evidence is under `build/win-canon/wf/`, including
`preset/results.json` and the `cross2/` snapshots. Linux evidence is under
`~/update-lab-canon-evidence/device-presets.iSRhuI/`, including
`preset-final/results.json` and `gtk-final/results.json`.

The publication checks used isolated local stores. No live publisher was
deployed and the cloud transport was outside the isolated run. The GTK hardware path was unavailable under WSL/Xvfb,
so automatic Linux checks exercised the JPEG fallback and other tests selected
the BC1-capable fixture explicitly. Direct drawing of compressed textures is a
separate renderer integration from UpdateLab's native Bitmap preview.
One Windows bootstrap attempt with an unusually deep profile path reached
the legacy Win32 path limit when writing a preset artifact. The same bootstrap
passed in a shorter isolated directory.
