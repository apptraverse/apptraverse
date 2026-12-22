# UpdateLab – check placement and Bitmap cache

## Verifications carried out

| Wednesday | Observation |
|---|---|
| Windows x64, MSVC v143 Debug and Linux x64, Clang Debug/WSL | On both platforms have passed `update_lab_state_test`, `update_lab_bitmap_cache_test` and **15 out of 15** process-test `tools/test_bitmap_lifecycle.py`. Verified installation R0 and standalone installation immediately on R3, loading, deltas, pair replacement application / helper, rollback of faulty E2 and unconfirmed E1, regeneration of the remote cache. |
| Sections and key | Helper converted one JPEG on installation, another when choosing Russian. R1 had two cache hits; R2 and R3 had one hit and one conversion; when returning to R0, both previous files were reused. Two controls from different sections referred to the same Image and gave one conversion. |
| raster | The four original JPEGs have dimensions of 3,759, 3,668, 3,777 and 3,940 B. Each yields a BMP of 84,534 B, 240 × 88 pixels, BGRA32. The test compares sizes, channel order and pixel change between revisions. |
| Windows, the real window | `tools/test_update_lifecycle.py --bitmap-cache` check the number of visible Win32 controls `SS_BITMAP` result `STM_GETIMAGE`. When you partially load and pause in the window, one picture. After pumping Russian, two. The path and time of writing the old files are saved when you update EXE compatible and return to the old version. |
| Linux, GTK/X11 under Xvfb | Native smoke went through the selection of the list line, and the window showed the Russian text, both prepared pictures, and left a marker for successful completion. |
| USER between Windows and Linux | Verified circular transfer on the cache installations. Linux received the Russian language, note and original ObjId clones, created its Bitmap and saved its LOCAL. Windows took a modified note and reopened its Bitmap. The dimensions of the portable USER files in this run are 189 and 233 B. |
| Compatibility | The classic matrix has gone through 44 of the 44 process checks and both native smokes. It's followed by two separate edits to the final build. The historical named install restores the missing base with a download. The update replaces the differing inactive slot and saves bytes of the running EXE. On Linux, the execution bit recovery has been verified. |

For local repetition, transmit `tools/test_bitmap_lifecycle.py` binary catalogue `--bin` and a new catalogue of results through `--run`. On Linux, executable copies of Debug without debugging symbols were used for delivery. [Process verification scenario](../../tools/test_bitmap_lifecycle.py)

## Test server Æther

Nana `aether-test-server` a separate publisher has assembled for the application `lifecycle-artwork` four full Windows deliveries of R0-R3 and published a catalog of 22 components. The Bootstrap script was tested on the new device directory. At launch, it showed English text and one native Bitmap.

From a real Windows window, the client requested a Russian package sized 401,579 B. The pause and closure kept the first block of 65,536 B. The same profile continued from this shift and after receiving the entire package showed two pictures. The data update only went through three deltas of the base state and three deltas of the installed Russian package. On R3/E0, both images had a new revision. Through this identity, Windows artifacts are served. Linux Acceptance used the file directory and native Linux delivery.

Windows then received one component of the E1 and its helper, a total of 1,693,603 B. Launcher confirmed the launch of R3/E1. Both native controls showed Bitmap with the same paths and write times as before the replacement of the EXE. The first run of cloud checks with the old vendor binary ended with a response timeout `update_lab_provider` from the checked build and the former UID dedicated profile.

After disabling the diagnostic tracing and restarting the systemd service saved the UID. The tested R3/E1 device received the answer "0 B" and opened in Russian `enabled` and `active`.

## canon

GPT-6 Astra ultra checked the source in read mode. The area is UpdateLab change, build, publisher, helper, scripts and both desktop interfaces [30 mandatory rules](../architecture/AppTraverse_Architecture.md). For Rules 9, 12, 23, 24 and 28, there is an express order for UpdateLab in AGENTS.md.

| № | Original inference |
|---|---|
| 1 | The distiller provides a mandatory direct link `ImageControl.image`. Helper and session collect established sections before permission of the link. |
| 2 | The absence of a mandatory helper and a conversion error stop the preparation, and the finished view is published after its success. |
| 3 | Builder sets the audit, JPEG, reference, and domain. Load reads the object's permanent fields. |
| 4 | The missing option packet, background load, pause, and inactive locale are treated as execution states. |
| 5 | UI commands go through the proxy and the model. The model publishes the finished path. Helper writes the device's derivative files. |
| 6 | Restricted. BMP rendering belongs to backend. The lab saves handheld Win32 layout and GTK boxes. The general layout has not been tested here. |
| 7 | The library layer is independent of UpdateLab, using existing runtime, UI session and storage. |
| 8 | Classes are included in a single model registration for each executable process. |
| 9 | The explicit UpdateLab extension allows a permanent profile and continued download to Debug. |
| 10 | The publisher collects the original data. JPEG decoding is linked in helper. Release, its imports and link map in this section were not checked. |
| 11 | USER, LOCAL, and temporal partitions use regular RamDomainStorage. |
| 12 | The download and activation lifecycle allowed for UpdateLab is valid. Bitmap is outside the portable USER. |
| 13 | Layers, placement manifests, and a pair of executables use regular serialization. BMP is a derivative raster format. |
| 14 | Temporary domains live until the end of link circumvention. Native resources have a clear owner. |
| 15 | ObjId and scopes are saved. The link between the partitions is allowed by a common graph, a common Clone matrix outside the scope of the check. |
| 16 | Builder tags delivery areas: Image reading and BMP writing do not change the canonical JPEG. |
| 17 | The unspecified Russian package does not materialize; the temporary domain helper is released upon completion. |
| 18 | The existing story of Node and replay is preserved. Cache appeal does not add to the story's events. |
| 19 | The HBITMAP/GdkPixbuf lifetime refers to the presentation. |
| 20 | Preparation also covers established inactive languages, and the publication shows an image of the selected language. |
| 21 | The existing frame Event route is saved. Monitors, general geometry and mixed-DPI are not included in this test. |
| 22 | Windowless and native modes use a single Session and model publication. |
| 23 | S1/prefab is allowed by a separate task on UpdateLab. New Image and ImageControl are described in S0. |
| 24 | Preparation, error handling, pumping and rollback are mandated, and the results of actual operations are checked. |
| 25 | Both objects and the helper are used in a working example. |
| 26 | C++20 and no RTTI/exclusion policy are saved. Local paths and handles are separated from the portable state. Windows 7 launch has not been verified. |
| 27 | The assembly is incremental, Debug. |
| 28 | Resource placement, cache, and delivery are permitted for the example of UpdateLab. |
| 29 | The results of the launches are taken into account separately from the audit of the source. |
| 30 | The work is prepared in the feature branch, the publication of verified changes to the main is authorized by the user. |
