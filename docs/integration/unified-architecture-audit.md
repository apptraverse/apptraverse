# U4 – Audit of Unified Architecture (`integration/unified-application`)

**Status:** U4 PASS (audit-only). **Base:** `53245f0` (after U3). Production code, tests, CMake and formats did not change; assembly did not start.

**Sources:** only the source lines of the branch (files/functions are specified in each paragraph `53245f0`.

**Related documents:** [PLAN §P0–P6](../versioning/PLAN.md#active-multiplatform-windowcatalog-plan-p0p6), [architectural canon](../architecture/AppTraverse_Architecture.md), [PROGRESS](../versioning/PROGRESS.md), [I0 ledger](./I0_cleanup_ledger.md).

> **Execution (P0, 2026-10-27):** U4 — **historical** audit-only slice `53245f0`. **U5.2–U5.6**, **U6**, optional SharedNode (**U4-08**) **not** active queue. **U5.1** (`8c863bc`) — completed; do not roll back the code. **SharedNode** — **complete removal** (**P1.1**), not OFF. Active order - PLAN **P0–P6**; the meaning of points D/U5 moved to **P2** (See the correspondence table in PLAN).

---

## A. Current Architecture

### A.1 Object Core

| Component | Files | Role |
| --- | --- | --- |
| Object model Æther | `aether-objects` @ `79283b6` + 9 patches (`cmake/patches/`) | `Domain`, `DomainGraph`, `ObjPtr`, `IDomainStorage`, `Version<S>` Load/Save, `GraphSerializationScope::{LocalPersistent, MaterializedPublication}`, `force_materialize`, origin facet |
| Class macros | `include/apptraverse/object_macros.h` | `APPTRAVERSE_NAMED_OBJECT` / `APPTRAVERSE_OBJECT` (ClassId = CRC32 name), `APPTRAVERSE_REGISTER` into `.cpp`, `EnsureObjectRegistration()` |
| Node | `include/apptraverse/node.h`, `node_for.h` | `base` (Historical snapshot, `SharedPtr<Node>`), `journal` (`EventRecord`), `Commit` → `CommitInto` → `InsertEvent` → `TryInsertEvent` (demands `base.is_valid() && base.is_loaded()`), `CaptureBaseStateInto`, `CompactJournalInto` guard `CanCompactStoredObjectVersions` + `Event::CanCompactStoredState` (**11B.2**), `AdoptMaterializedPersistentCheckpointJournal` |
| Runtime Node | `include/apptraverse/runtime_node.h`, `distill.h` | `InitializeRuntimeNode` (creating base), `FinalizeDistilledGraph`, `StabilizeDistilledPersistentSnapshot` (build-time normalization) |
| Serialization | `src/object_serialization.cpp`, `src/publication_serialization_scope.cpp` | publication (initial/structural), persistent snapshot / checkpoint |
| Clone (13.2) | `include/apptraverse/object_clone.h`, `src/object_clone.cpp` | `CloneCanonicalRoot`: one object without `ObjPtr`, originating through `Obj::SetOriginId`; only compatibility **13.2** |
| SharedNode | `src/shared_node.cpp`, `shared_sync_runtime.cpp`, `link.cpp`, `sync_frame.cpp`, `memory_transport.cpp`, `shared_network_graph.cpp`; `#if APPTRAVERSE_ENABLE_SHARED_NODE` into `node.h:216,552,606`, `node_for.h:24,60` | compiled to the core; tests - only under `APPTRAVERSE_BUILD_LEGACY_EXAMPLES` (`tests/CMakeLists.txt:703+`) |

### A.2 Persistence

| Mechanism | Files/functions | What you keep |
| --- | --- | --- |
| Domain layers | `src/directory_domain_storage.cpp` (`DirectoryDomainStorage`, `CompareOnCloseDirectoryStorageWriter::CommitIfNeeded`, `ReplaceLayerFile` tmp+rename) | file-wise `(ObjId, ClassId, S)`; Errors commit `failed_` + `RecordLayerCommit(kFailed)`; visible only through `BeginSaveSession` / `SaveSessionHadFailure` |
| Overlay | `src/overlay_domain_storage.cpp` | USER on top of BACKING; write only if bytes differ from BACKING; supply-constant layers are not written; write errors `std::abort` |
| Partitioned | `src/partitioned_model_domain_storage.cpp` | it is used only for tests (`model_persistence_test`, `partitioned_model_domain_storage_test`) |
| Checkpoint | `SerializePersistentModelSnapshot` (`object_serialization.cpp:1407`), `LoadPersistentModelSnapshot` (`:1467`), `SavePersistentModelSnapshotToStorage` (`:1676`), `TryLoadPersistedModelFromStorageSidecar` (`:1688`, only `PartitionedModelDomainStorage&`) | `persistent_model_checkpoint.bin`: root id, all achievable layers, generations Node, Node bindings → base |
| Lazy link repair | `SanitizeLoadedPersistentObjPtrs` (`src/model_persistence.cpp`) | cleanup `ObjPtr` loading |

### A.3 Application Runtime (model thread)

`ApplicationModelRuntime::Run` (`src/application_model_runtime.cpp:30`): `BindReachableNodesMaterializedChangeNotifier` → `SerializeInitialPublication` The cycle of work (`Post`) → `SerializeStructuralNodePublication` posture `PendingDirtyNodes` → `ClearLiveReachableNodesMaterializedChangeNotifier` (`:107`). Annexes: `WindowCatalogModelSession::Run` (`examples/window_catalog/common/window_catalog_lifecycle.cpp`), `RunMinimalApplicationModel` (`examples/minimal_app/common/minimal_app_lifecycle.cpp`).

### A.4 UI Runtime

`ApplicationUiSession` (`src/application_ui_session.cpp`): own UI-mirror Domain, `ApplyStructural` → `ApplyStructuralPublicationAndUpdatePresenters`. GUI teams `ModelObjectProxy::Invoke` → `ApplicationModelRuntime::Post` (UI-mirror doesn't write a persistent model.

### A.5 Platform Host (Windows)

`WinApplicationHost` (`src/platform/windows/win_application_host.cpp`): loading window, message host, model thread; `OnInitialPublished` / `OnIncrementalPublished`; `Run()` (`:60`) is completed `JoinModelThread()` (`:75`) — Shutdown-save models guaranteed to be completed before returning from `host.Run()`. Appendice callbacks: `window_catalog_main.cpp` (`run_model`, `request_stop`, `on_desktop_window_close`, `take_incremental_sidecar`, `after_incremental`), `minimal_app_main.cpp`.

### A.6 Build-time distillation (temporary bootstrap up to 9D/9E)

Underneath `APPTRAVERSE_ENABLE_DISTILLATION` (stated in `examples/window_catalog/windows/CMakeLists.txt:10,74`, `examples/minimal_app/windows/CMakeLists.txt:28`): in the absence of a profile - — `Build*Graph` → `FinalizeDistilledGraph` → `SaveDistilledRoot` into `DirectoryDomainStorage`. Separately — export tools (`minimal_app_export.cpp:72`, `export_surfaces_distilled_graph.cpp:48`) c `StabilizeDistilledPersistentSnapshot`.

### A.7 Future Release R/E/B/S

It's not integrated in applications. The mechanisms are in Object Core and fixtures: `OverlayDomainStorage` (USER/BACKING), embedded/supply (`embedded_distilled_domain.cpp`, `distilled_supply_package.cpp`, `distilled_domain_export.cpp`), `ShouldSaveVersion`, Translation of Windows apps to embedded BACKING + USER — **9D/9E**.

### A.8 Storage Chain → ... → Persistence (WindowCatalog; MinimalApp similarly)

1. **Storage:** `DirectoryDomainStorage durable_storage{state_dir}`; If there is no profile, distill bootstrap (A.6).
2. **Domain:** `ae::Domain domain{durable_storage}`; `LoadApplication<WindowCatalog>(domain, CatalogRootId())`.
3. **Checkpoint replay:** line-reading `persistent_model_checkpoint.bin` (`window_catalog_lifecycle.cpp:65-87`) → `LoadPersistentModelSnapshot`: inject layers into storage, hydrate, `AdoptPublishedGeneration`, `RestorePersistedNodeBaseBindings`, `SanitizeLoadedPersistentObjPtrs`, journal, `AdoptMaterializedPersistentCheckpointJournal`.
4. **Model (required references):** `ui::LoadPresentedWindow(main_window)`, `list/locale/presenters/buttons/texts.Load()` fail-fast (I0.3A–I0.3B2c2); `MaterializeCatalogStrings`, `MaterializeHolderListText`, `RefreshChromeButtonEnabledState`, `RestoreLoadedCatalogWindows`.
5. **Events:** GUI → `ModelObjectProxy` → `WindowCatalog::{AddWindow, DeleteSelected, OpenHolderWindow, CloseHolderWindow, UserCloseWindow}` → `Node::Commit` (`AddWindowCatalogEntryEvent`, selection, open events) → `Apply`.
6. **Publication:** `ApplicationModelRuntime::Run` Structural publication on dirty node.
7. **UI:** `ApplicationUiSession::ApplyStructural` → presenters → Win32.
8. **Shutdown:** `RequestStop` exit `runtime.Run`; `SaveWindowCatalogPersistentSnapshot` (`window_catalog_model.cpp:90-106`: `SavePresentedWindow`, `primary_text.Save()/Reset()`, `catalog.Save()`).
9. **Persistence:** `SavePersistentModelSnapshotToStorage(*catalog, durable_storage)` (`window_catalog_lifecycle.cpp:157`): serialize → sidecar (`WritePersistentModelCheckpointSidecar`, `ofstream trunc`) → inject the same layers into storage. **The result is unverified.**

MinimalApp differs in step 8: `StabilizeDistilledPersistentSnapshot(*application)` → `SavePresentedWindow` → `Save()` (`minimal_app_lifecycle.cpp:89-92`) — - see. **U4-02**.

### A.9 Replies to persistence/checkpoint

1. **Why `persistent_model_checkpoint.bin`.** Node layers are written in storage **without** `base`: `SerializePersistentModelSnapshot` trigger `ClearReachableNodeBaseForCheckpointSave` beforehand `SaveObjectGraphToScratch` (introduced `9093467`). Node→base bindings, generations and journals with a sign of materialization exist only in the envelope (`WritePersistentCheckpointNodeBaseBindings`, `WritePersistentCheckpointScratchLayers`). Checkpoint is the only carrier of these runtime Node invariants between launches.
2. **Where is it.** Domain layers: state of objects `(ObjId, ClassId, S)`; Node layers after checkpoint-save - no base. Checkpoint: a copy of all achievable layers (loaded + `AppendUnloadedCheckpointTargets`), generations, base bindings. Base objects: `EnsurePersistentCheckpointBaseObjectsInScratch` + `CaptureBaseStateInto` (Writes base directly to persistent storage via scratch).
3. **Why `LoadApplication` beforehand `Commit`.** After `LoadApplication` node doesn't have valid `base` → `TryInsertEvent` returns the false `InsertEvent` assert (`node.h:519-523`); in NDEBUG, the Event is silently lost. Base recovers only `RestorePersistedNodeBaseBindings` from checkpoint (confirmed by U1: assert `InsertEvent invariant broken` at reload without checkpoint.
4. **Duplication of data.** Yes: all achievable layers lie in both storage and sidecar; when loaded, sidecar layers are re-injected into storage (`object_serialization.cpp:1490`). Before checkpoint WindowCatalog does `catalog.Save()` — The same layers are written twice (the second time without a base: `Save()`/`Reset()` required for unloaded purposes (`primary_text`, presented windows), which checkpoint reads from storage (see C.2).
5. **Duplication of download code.** Yes, 4 copies of sidecar inline reading: `window_catalog_lifecycle.cpp:65-87`, `minimal_app_lifecycle.cpp:61-83`, `tests/window_catalog_model_test.cpp` (`LoadPersistentCheckpointIntoCatalog`), `tests/minimal_app_win32_acceptance_test.cpp:397-415`. The library `TryLoadPersistedModelFromStorageSidecar` there are checks, but only for `PartitionedModelDomainStorage&` and is used only by the test (`model_persistence_test.cpp:412`) — **U4-05**.
6. **Mistakes.** Layer recording: `DirectoryDomainStorage` detects failures commit in save session; WindowCatalog/MinimalApp session does not open or check.Sidecar: bool, ignored.Sidecar reads in apps: `exists` Error is ignored, `ifstream` untested (unchecked (`tellg()==-1` It's a giant allocation). `LoadPersistentModelSnapshot`: the format is only checked `assert` (`:1471-1557`); missing objects and failure `LoadExistingObject` — fatal + abort.
7. **Inconsistency after a failed save.** Possible: `catalog.Save()` have already recorded new layers → recording sidecar failed → **old-school** Sidecar at the next start `LoadPersistentModelSnapshot` inject-it old layers on top of new ones and restores old bindings/journal; the last session is silently rolled back (partially - objects that are not in the old sidecar remain new (`ofstream trunc`) → Debug assert/release UB at the next launch — **U4-01, U4-03, U4-04**.
8. **Temporary vs finite.** Temporarily up to 9D/9E: distill bootstrap in lifecycle, `DirectoryDomainStorage` the final fate of checkpoint is the 9D solution (I0 ledger, "Persistent checkpoint": "embedded startup (9D) must define whether checkpoint remains"). The final: Node base/journal contract, fail-fast mandatory links, lazy-materialization of strings/windows, publication pipeline.

---

## B. Architectural Issues

| ID | Severity | File / Function | Problem | Evidence | Proposed Action |
| --- | --- | --- | --- | --- | --- |
| U4-01 | **Critical** | `window_catalog_lifecycle.cpp:156-157` `WindowCatalogModelSession::Run`; `minimal_app_lifecycle.cpp:89-92` `RunMinimalApplicationModel`; `tests/window_catalog_model_test.cpp:67` | Shutdown-save does not check the results `SavePersistentModelSnapshotToStorage`, no failures commit layers; if the condition fails, it can silently roll back to the old sidecar (A.9 p.7) | `SavePersistentModelSnapshotToStorageImpl` (`object_serialization.cpp:1657-1672`) returns false; commit failures `DirectoryDomainStorage` you can only see through `SaveSessionHadFailure` (`directory_domain_storage.cpp:239-301, 417` `surfaces_lifecycle.cpp:255-263` it's already in use | **FIX U5.1**: clear error to the calling code (stderr + non-zero exit code), no transaction/recovery |
| U4-02 | **Critical** | `minimal_app_lifecycle.cpp:89` → `StabilizeDistilledPersistentSnapshot` (`distill.h:34-44`) | Runtime-shutdown causes build-time normalization: `journal.clear()` + `CaptureBaseState()` + generation=1 bypassing compact guard **11B.2** (`CompactJournalInto`: `CanCompactStoredState` `node.h:401`, `CanCompactStoredObjectVersions` `node.h:417-422`) | Frame-events of the desktop window are journaled in runtime (`ui_desktop_window.cpp:53,69`); WindowCatalog does not; the function is intended for export tools (`minimal_app_export.cpp:72`, `export_surfaces_distilled_graph.cpp:48`); introduced in `09dd220` (MinimalApp template) | **FIX U5.2** (after user confirmation): Remove the call from runtime-shutdown |
| U4-03 | Major | `LoadPersistentModelSnapshot` (`object_serialization.cpp:1467-1557`) | Validation of the checkpoint format only `assert`; in NDEBUG truncated file → reading the buffer abroad (`in.data + in.pos, size` on `:1490`); Inject layers in storage until fully validated | `assert(in.ok && in.pos + size <= in.size)` `:1489`; the validation option already exists - — `InjectPersistentModelSnapshotToStorage` (`:1585-1633`, bool) | **FIX U5.3**: replace assert with fail-fast (`WriteFatalStderr` + `abort`, how `:1509-1514`); recovery — stage 22 |
| U4-04 | Major | `WritePersistentModelCheckpointSidecar` (`object_serialization.cpp:1645-1655`) | Sidecar spelled `ofstream trunc` directly; layers via tmp+rename (`ReplaceLayerFile`, `directory_domain_storage.cpp:103-165`). Failure in the middle → truncated sidecar | code | **Question to the user**: per-file tmp+rename for sidecar in U5 or step 22 (not file-to-file transaction) |
| U4-05 | Major | 4 inline copies of reading sidecar (A.9 p.5); `TryLoadPersistedModelFromStorageSidecar` (`:1688`) only for `PartitionedModelDomainStorage&` | Duplication of the download mechanism; copies without error checks; library version returns false and with "no file", and with "not read" | grep | **FIX U5.4**: one library function of reading sidecar by directory (overload for `DirectoryDomainStorage&`, modeled after Save-overloads in `object_serialization.h`), replacement of 4 copies |
| U4-06 | Major | `build/win64-ninja-msvc-release/CMakeCache.txt`; `cmake/apptraverse_compile_policy.cmake`; `node.h:519-523` | Release directory assembled without `/O2 /DNDEBUG` (`CMAKE_CXX_FLAGS_RELEASE` empty: U1/U2 actually checked with active assert; this release crashes `InsertEvent` silently loses Event, and affirm-only checks (U4-03) disappear | `CMAKE_BUILD_TYPE=Release`, `CMAKE_CXX_FLAGS_RELEASE:STRING=` (empty); the cause of empty flags is not established (probably bypassing toolchain in an early session) | **U6**: Check in the directory with the correct Release flags (user permission is required; no existing ones are clean) |
| U4-07 | Major | `CMakeLists.txt:64-81` (CPM `PATCHES`), `cmake/patches/*.patch` | 9 patches form an ordered stack: `domain.h` touch 6, `domain.cpp` — 5; CPM applies patches only on populate. Fresh populate after editing headers (U1) is not checked; previously patches were manually applied in cache | `+++`Patch titles; history of U1 | **U6**: fresh configure in a separate catalogue`CPM_SOURCE_CACHE` (without deleting the existing one `CMakeLists.txt` change |
| U4-08 | Minor | `CMakeLists.txt:98-99, 141-146, 161-162` | `APPTRAVERSE_ENABLE_SHARED_NODE ON` sharedNode is the source in the core, although I0 ledger (B, string SharedNode: "`.cpp` removed I0.2; `=0`and `AGENTS.md` (“SharedNode is out of scope” says the opposite; the comment “part of the object core and its tests” is inaccurate (`tests/CMakeLists.txt:703+`) | merge `4848402` | **Question to the user** (options in D.2); PUBLIC for this define is correct - it changes the vtable `Node` |
| U4-09 | Minor | `CMakeLists.txt:161-162` | `AE_DISTILLATION=1 AE_FILTRATION=1` PUBLIC on core `apptraverse`, Only aether-client demos are used | `aether_presence_monitor/main.cpp:245`, `chat_aether_runtime.cpp:86`, `chat_ui_runtime_demo/windows/aether_runtime.cpp:106`; Aether-objects are not used | DEFER (only affects legacy/aether builds) |
| U4-10 | Minor | `CMakeLists.txt:174` | `NOMINMAX WIN32_LEAN_AND_MEAN` PUBLIC on platform-neutral `apptraverse` instead `apptraverse_ui_windows` | code | DEFER (harmless; transfer can reveal implicit ones `windows.h` include) |
| U4-11 | Minor | `src/model_persistence.cpp:106-143` `PersistentSnapshotPatchSession`; `include/apptraverse/model_persistence.h:49-66` `PersistentSnapshotPatchGuard` | Patch records in `SanitizeLoadedPersistentObjPtrs` not used; `PersistentSnapshotPatchGuard` not used anywhere | grep | FIX U5.5 (optional) or Defer |
| U4-12 | Minor | `CMakeLists.txt:268, 276`; `examples/window_catalog/CMakeLists.txt:114` | `BUILD_TESTING` pre-read `include(CTest)`; in the first configure is not defined (masked `APPTRAVERSE_BUILD_EXAMPLES=ON` by default) | code | DEFER |
| U4-13 | Minor | `object_clone.cpp:14-34` `InjectLayerBytes`/`InjectClassData`; `object_serialization.cpp` `InjectObjectBytes`; `node.h:317` `CaptureBaseStateInto` | Multiple copies of raw-inject layers (scratch save + `Store`/`Write`) | code | DEFER to **13.3** (Clone Counts will touch this path) |
| U4-14 | Deferred | `window_catalog_lifecycle.cpp:39-59`, `minimal_app_lifecycle.cpp:33-53` | Duplicate distill bootstrap blocks | `#ifdef APPTRAVERSE_ENABLE_DISTILLATION` | DEFER **9D/9E** (replaced by embedded startup) |
| U4-15 | Deferred | `AppendUnloadedCheckpointTargets` (`object_serialization.cpp:1377-1405`) | Checkpoint is not self-sufficient: only unloaded root edges and their closure are planned; unloaded edges inside the loaded subgraph (see below (`holder->primary_text` afterward `Reset()`, `window_catalog_model.cpp:100`) are taken from storage; missing targets are passed silently (`:1399`). Right now, because the storage is the same | code | DEFER **9D** (Backing+USER check the test) |
| U4-16 | Deferred | `WindowCatalogModelSession::Run` | Node magazines grow between sessions: `CompactJournal` applications are not called (only `main_window_runtime_demo/common/main_window_lifecycle.cpp:161`) | grep | DEFER (retention/compaction policy — **11/14**) |
| U4-17 | Deferred | `SerializePersistentModelSnapshot` / `LoadPersistentModelSnapshot` | Envelope without magic/format version (starts with root id) | `:1469-1472` | DEFER (format change is prohibited in U4/U5; **9D**/stage 22) |

**Total:** Critical — 2, Major — 5, Minor — 6, Deferred — 4.

---

## C. KEEP / FIX U5 / DEFER

### C.1 KEEP

- **Node base/journal contract** and `TryInsertEvent`-invariant (`node.h`); compact guard **11B.2**.
- **Fail-fast mandatory links** in lifecycle (I0.3A–I0.3B3b) – conscious decision, not duplication.
- **Publication pipeline**: `ApplicationModelRuntime` → `ApplicationUiSession` → presenters; `ModelObjectProxy` it is the only way to GUI → model.
- **`DirectoryDomainStorage`** (per-layer tmp+rename, compare-on-close, save session stats) - the error policy does not change to a single task.
- **`OverlayDomainStorage`** (12B, versioning tests) - not duplicated, fixtures/embedded are used.
- **`CloneCanonicalRoot`** — - only 13.2 compatibility.
- **CMake separation**: core / `apptraverse_ui_windows` / `*_extended` (EXCLUDE_FROM_ALL) / legacy and aether options; order 9 patches.
- **Differences between MinimalApp vs WindowCatalog** as part of the graph, mandatory links and callbacks host - on the case; it is not necessary to combine classes.

### C.2 appears redundant, but is necessary

| Mechanism | Why should I |
| --- | --- |
| `catalog.Save()` before checkpoint (`window_catalog_model.cpp:105`) | writes unloaded/reset targets (`primary_text`, presented windows) in storage from where they are read `AppendUnloadedCheckpointTargets` |
| `primary_text.Save()` + `Reset()` (`:99-100`) | Lazy Loading: Only active language is stored in memory |
| `MaterializeLanguage` with Save+Reset of other slots (`src/ui/ui_localization_string.cpp`), call to `SubmitLanguageIndexFromUi` (`window_catalog_graph.cpp`, `CatalogLanguageButton::HandlePushButtonClicked`) | lazy-materialization of the string cache, not changing the model to bypass Events; language changes Event |
| `MakeHolderTitleString` / `PersistUiStringUtf8` runtime `Save()` | new strings must exist in storage prior to reset |
| `LoadPresentedWindow` / `UnloadPresentedWindow` into `OpenHolderWindow` / `CloseHolderWindow` | lazy loading of windows; state of opening - Event |
| Re-inject sidecar layers when loading | restores layers overwritten without base to hydrate |
| `SanitizeLoadedPersistentObjPtrs` (cleaning itself) | lazy links to remote objects |
| `AdoptMaterializedPersistentCheckpointJournal` (`1ad2a30`) | next `Commit` should not re-use the downloaded log |

### C.3 FIX U5

U4-01, U4-02 (after confirmation), U4-03, U4-05; optionally U4-11; U4-04 - by user decision.

### C.4 DEFER

U4-06, U4-07 → **U6**; U4-14, U4-15, U4-17 → **9D/9E**; U4-16 → **11/14**; U4-09, U4-10, U4-12 → CMake hygiene outside of U5; U4-13 → **13.3**; U4-04 (if not U5) → step **22**; U4-08 by the user's decision.

---

## D. U5 Implementation Plan

Each step is a separate commit, incremental build, without changing the ClassId/ObjId/S/wire format.

### U5.1 - Clear Shutdown-Save Error (U4-01)

- **Files:** `examples/window_catalog/common/window_catalog_lifecycle.{h,cpp}`, `examples/window_catalog/windows/window_catalog_main.cpp`, `examples/minimal_app/common/minimal_app_lifecycle.{h,cpp}`, `examples/minimal_app/windows/minimal_app_main.cpp`, `tests/window_catalog_model_test.cpp` (`ShutdownSaveCatalog`).
- **Modification:** `durable_storage.BeginSaveSession()` before shutdown-save; success = `SavePersistentModelSnapshotToStorage(...) && !durable_storage.SaveSessionHadFailure()`; in case of failure - a message in the stderr (`WriteFatalStderr`) and an error in the session/result `Run…`; `main` returns the non-zero code after `host.Run()` (Model thread is already attached, `win_application_host.cpp:75`). Pattern-existing `surfaces_lifecycle.cpp:255-263`. Without abort, without rollback, without sidecar removal (removal would make the next start worse - see A.9 p.3 — `CHECK` result.
- **Invariant:** the persistence error clearly reaches the caller code (user policy).
- **Tests:** `apptraverse_window_catalog_model_test`; `apptraverse_minimal_app_win32_acceptance_test` (waiting `exit_code == 0`, Line 380.
- **New test:** failure-injection is a candidate for stage 22.
- **Remains:** rollback to the old sidecar after failure (A.9 p.7) is documented as a known risk of stage 22.

### U5.2 – Remove build-time normalization from runtime-shutdown MinimalApp (U4-02)

- **Files:** `examples/minimal_app/common/minimal_app_lifecycle.cpp`.
- **Modification:** remove `StabilizeDistilledPersistentSnapshot(*application)` from shutdown; export tool not to be touched.
- **Invariant:** The journal/base can only be changed `CompactJournalInto` with guard 11B.2; lifecycle MinimalApp coincides with WindowCatalog.
- **Tests:** `apptraverse_minimal_app_win32_acceptance_test` (frame restore between launches), `apptraverse_window_catalog_model_test` (general path regression).
- **New test:** no; if desired, check that the frame event log is going through a restart (user decision).
- **Condition:** confirmation that the "curtailment" of the journal at each release was not intentional.

### U5.3 - Fail-fast instead of affirm `LoadPersistentModelSnapshot` (U4-03)

- **Files:** `src/object_serialization.cpp`.
- **Modification:** each `assert(in.ok …)` replace the format with a test of + `WriteFatalStderr("fatal: persistent checkpoint truncated/corrupt …")` + `std::abort()` (style `:1509-1514`). The format does not change.
- **Invariant:** there is no UB in Release on your own corrupted file; Debug behavior does not change for valid files.
- **Tests:** `apptraverse_model_persistence_test`, `apptraverse_window_catalog_model_test`, `apptraverse_minimal_app_win32_acceptance_test`.
- **New test:** desirable death-test for truncated checkpoint (through the existing helper to start the process in acceptance test) - by the user's decision.

### U5.4 – One sidecar boot function (U4-05)

- **Files:** `include/apptraverse/object_serialization.h`, `src/object_serialization.cpp`, Both lifecycles, `tests/window_catalog_model_test.cpp`, `tests/minimal_app_win32_acceptance_test.cpp`.
- **Modification:** read out `TryLoadPersistedModelFromStorageSidecar` to the internal helper by directory; add overload to `DirectoryDomainStorage&` (catalogue = `storage.root()`, "There is no file" → false; "there is, but it is not readable" → fatal (as is already for `exists` Replace the 4 inline copies.
- **Invariant:** one checkpoint download path with error checking; Save/Load is API symmetrical.
- **Tests:** `apptraverse_model_persistence_test` (line 412), `apptraverse_window_catalog_model_test`, `apptraverse_minimal_app_win32_acceptance_test`, `apptraverse_partitioned_model_domain_storage_test`.
- **New test:** nope.

### U5.5 - (optional) remove unused patch bookkeeping (U4-11)

- **Files:** `src/model_persistence.cpp`, `include/apptraverse/model_persistence.h`.
- **Modification:** remove `PersistentSnapshotPatchGuard` and unused records `RecordObjPtrPatch`/`RestoreAll`, retaining stale cleaning `ObjPtr`.
- **Tests:** `apptraverse_model_persistence_test`, catalog/minimal tests. **New test:** nope.

### D.2 Options for U4-04 and U4-08 (not selected)

- **U4-04 sidecar:** (a) leave to step 22 and document; (b) in U5 write sidecar via tmp+rename in the same way that `ReplaceLayerFile` (without an interfile transaction).
- **U4-08 SharedNode:** (a) leave ON, update the I0 ledger/CMake comment as a conscious unified solution; (b) return the I0 option/OFF and remove the SharedNode source from the core (changes the vtable `Node`; requires complete regression of U6.

### D.3 User Solutions (2026-10-26, after U4) – partially superseded P0

- **U4-02:** remove Runtime Stabilize MinimalApp **P2.b** (not U5.2).
- **U4-04:** sidecar tmp+rename - outside the scope of the prototype / stage 22.
- **U4-08 (cancelled):** SharedNode **not** OFF — **complete removal** **P1.1** (P0, 2026-10-27).
- **U6 (cancelled)** step-by-step **P6** E2E by platform.

---

## E. Risks for U6 / 9D / 9E

### E.1 Make sure to check

1. **The Real Release** (`/O2 /DNDEBUG`) — U4-06: assert-only invariants disappear; repeat catalog/minimal scenarios
2. **Fresh configure** with all 9 patches - U4-07.
3. **Checkpoint at BACKING + USER** — U4-15: `Save()`/`Reset()` and `AppendUnloadedCheckpointTargets` it is now based on a single `DirectoryDomainStorage`; In overlay, unloaded targets can live in BACKING, and write-skip `BackingComparedStorageWriter` it will not record matching bytes in USER.
4. **The fate of checkpoint in 9D** (I0 ledger): base bindings are now only in the sidecar; if you abandon the sidecar, you need a different base carrier - this is a 9D architecture solution, not U5.
5. **Supply-constant ids** in overlay: `Store` they will be discarded for them (`SupplyConstantDiscardWriter`) — - Checkpoint inject no such layers in USER; check hydrate.
6. **Compaction guard in apps** after U5.2 and when S+1 layers appear (R/E/B/S).
7. **The rise of journals** (U4-16) for multiple sessions.
8. **Shutdown-save errors** — After U5.1, the non-zero exit code must not break host/automation.

### E.2 Existing tests

| Test | What covers |
| --- | --- |
| `apptraverse_window_catalog_model_test` | lifecycle WindowCatalog, checkpoint reload, selection, holders, required refs |
| `apptraverse_minimal_app_win32_acceptance_test` | MinimalApp cold load, frame restore, required refs, exit code |
| `apptraverse_model_persistence_test` | checkpoint round-trip, journal, storage equivalence, Partitioned sidecar |
| `apptraverse_directory_domain_storage_test` | save session, failed commits |
| `apptraverse_partitioned_model_domain_storage_test` | Partitioned storage |
| `apptraverse_overlay_user_backing_test`, `apptraverse_overlay_domain_storage_test` | USER/BACKING, historical base in overlay |
| `apptraverse_object_clone_test`, `apptraverse_object_origin_facet_test` | 13.2 Clone, origin facet (12R/12B) |
| evolution / prefab release / event version / downgrade fixtures (`APPTRAVERSE_BUILD_EVOLUTION_TESTS`) | S-evolution, compaction guard 11B.2, R0-R2 |
| `apptraverse_surfaces_distilled_embedded_matrix` | embedded distilled load (prototype 9D) |
