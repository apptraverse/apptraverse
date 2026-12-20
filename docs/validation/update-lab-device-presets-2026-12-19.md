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

The publication checks used isolated local stores. No live publisher was
deployed for these checks. The GTK hardware path was unavailable under WSL/Xvfb,
so automatic Linux checks exercised the JPEG fallback and other tests selected
the BC1-capable fixture explicitly. Direct drawing of compressed textures is a
separate renderer integration from UpdateLab's native Bitmap preview.
