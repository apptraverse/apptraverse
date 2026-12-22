# AppTraverse - a plan for the architecture of the versioning of the state and supply

**Current User Limitation (2026-11-10):** we only work with the Windows demo of the window directory, its headless tests and the shared library that we use. CI and the rest of the examples are not corrected. Existing comments on them remain deferred, not considered closed.

**Status of the document:** The roadmap and the historical planning journal — [canon of 10 November 2026](../architecture/AppTraverse_Architecture.md). The current branch — `feature/domain-hierarchy-cloning`; Windows WindowCatalog/MinimalApp, shared library and headless. The older NEXT for iOS/Linux and the seven-platform sequence below are not permission to continue these work — [canon](../validation/canon-conformance-2026-11-10.md).

**Historical working branch (code + docs):** **`integration/unified-application`** — Combination of Object Core and Windows Application ([merge **`4848402`**](https://github.com/apptraverse/apptraverse/commit/4848402) ← `integration/serialization-surfaces` + `integration/application-versioning`). Original branches - — **historical baseline**, It's not parallel development.

**Related plans:** progress — [PROGRESS.md](./PROGRESS.md); application merge — [application-versioning.md](../integration/application-versioning.md); WindowCatalog demo — [window_catalog_demo.md](../window_catalog_demo.md).

**Architectural edition:** **AppTraverse Libraries Architecture RU v0.3 (25.10.2026)**; Details of Object Core - — **`01_Object_Core_Versioning_PLAN.md` (25.10.2026)** ([share](https://chatgpt.com/library/share/libfile_c97b08ed7af88191a916944ac06566f7?account_id=personal)).

**Confirmed by HEAD Object Core (historical slice to merge):** **`df536e6`** (C0.2.2); roadmap docs — **C0.3** (Basic Object Core **`66515d8`**). Complete matrix Object Core regressions on unified — **not** blocker **P1–P4**; see. **P6** for claimed E2E.

**Verification with Google Doc:** direct access to the document “AppTraverse – state versioning and supply life cycle” ([reference](https://docs.google.com/document/d/196STRvU1QMbMu0ArGRLahPpgnTb6HQoldUV-7tOIcfo/edit)) inaccessible (403 **T01–T18** aligned with the text of the original Doc (manual reconciliation on staging); the rest of the contract is from the audit of the repository on the baseline `19d7da6`.

**Related material:** root [plan.md](../../plan.md), [Progress.md](../../Progress.md); **architectural canon** [AppTraverse_Architecture.md](../architecture/AppTraverse_Architecture.md); schematic inventory [serialization_schema_v0_inventory.md](../serialization_schema_v0_inventory.md); verified fixtures [window_schema_layers.md](../../tests/window_schema_layers.md), [event_version_replay.md](../../tests/event_version_replay.md); agent's rules [.cursor/rules/apptraverse-coding-agent.mdc](../../.cursor/rules/apptraverse-coding-agent.mdc).

---

<a id="active-multiplatform-windowcatalog-plan-p0p6"></a>

## Active plan: application template → WindowCatalog → administration (P0–P6, A1)

**Historical sequence of roadmap** on `integration/unified-application`; current scope is indicated at the beginning of the document **U5.2–U6**, **9D–9H** as "next step" **stripped**; useful items are transferred to the meaning of **P1–P6** (see para. [U4 audit](../integration/unified-architecture-audit.md) — - historical slice.

| Document | Appointment |
| --- | --- |
| [AppTraverse_Architecture.md](../architecture/AppTraverse_Architecture.md) | Canon: agreed principles **2026-11-10**; the old cut is separated from the current acceptance |
| **PLAN.md** (this file) | Implementation arrangements **P0–P6** |
| [PROGRESS.md](./PROGRESS.md) | Actually completed steps and SHA |

**Purpose (User clarification, 2026-10-28):** library-first **Application template and common UI components on seven backends**, then **WindowCatalog as a thin consumer** this template is on all seven, and then the administration app: **Windows, Linux, macOS, Android, iOS/iPadOS (one backend), Web, Headless**. Headless runs the same lifecycle/model/mirror/proxy without native UI.

**Active sequence:** **P3.T1 → P3.T2 → P3.T3 (one backend each) → P4.C1/P4.C2 → A1**. **P3.T0 DONE (this plan, doc-only)**. Former NEXT "Web WindowCatalog actions immediately after P3.2a" is replaced by this sequence; completed P3.1a/P3.1b/P3.2a is not replayed. Complete object system, P5 and hardening are not input.

The template provides lifecycle, storage composition, model runtime, publication/mirror, proxy and library controls/backend. The consumer provides only application model, Events, resources/localization, prefab, composition and integration points. **MinimalApp** — - an independent consumer to check the border; a copy of WindowCatalog with another name is not such a check.

**Policy (priority over the old U4/U5/I0):**

- **SharedNode**, **SharedSyncRuntime**, Replication-only code, transport, Æther network client and related demo/tests/deps — **complete removal** (Not OFF, no optional, no plugs).
- Save **Æther Objects**, Node, Events, journal, local model/UI queue.
- **Not** continue disk-full, corrupt checkpoint, recovery, security and corner-case hardening without a separate task.
- **U5.1** (`8c863bc`) — - fact accomplished; code **not** roll back.

**Portation and regression:** in case of a defect during the port, first fix the architectural cause in the desired layer; then repeat the existing E2E/smoke **all previously verified backend** into **confirmed**; check out **borderline** and **analogue** (The blockers of the current scenario are corrected and rechecked. Non-blocking finds are written separately. No toolchain/devices **BLOCKED / NOT RUN** (Historical PASS save with scope; current regressions separate. Object Core matrices and production hardening — **DEFERRED**.

| Phase | Contents | Status |
| --- | --- | --- |
| **P0** | Canon import; PLAN/PROGRESS/rules synchronization | **DONE** |
| **P1** | Remove network/replication and unnecessary deps; local WindowCatalog (Windows) remains a work | **DONE** |
| **P2** | General application template + minimum persistence/Clone | **IN_PROGRESS** |
| **P3** | Library application template + components, E2E on seven backend | **IN_PROGRESS**; **P3.T1–T2 PASS**; **P3.T3.H PASS**; **P3.T3.W1–W2 PASS**; **P3.T3.Web1–Web6 PASS**; **P3.T3.A1–A2R1 PASS**; **P3.T3.A/AE PASS**; **P3.T3.L1–L3 PASS**; **P3.T3.O1 PASS**; **P3.T3.M PASS**; **P3.T3.I prototype** — iOS/iPadOS MinimalApp SwiftUI backend + macOS host embedded export, sim build PASS, sim E2E BLOCKED on host ([PROGRESS §P3.T3.I](./PROGRESS.md#p3t3i--ios-minimalapp-prototype-2026-11-05)); **NEXT:** complete sim two-process E2E after unblock Simulator; complete lifecycle matrix does not start |
| **P4** | WindowCatalog is a thin consumer of ready-made template and controls, E2E on seven backend | **Windows Debug embedded PASS** (verified §W2 **14/14**, [PROGRESS §P4 WC Win](./PROGRESS.md#p4-wc-win-debug-embedded--2026-11-05)); exe `win32_window_catalog_demo` + load_only; **iOS MinimalApp runtime BLOCKED** (Simulator, §P3.T3.I); incompatible USER/schema – DEFERRED; **NEXT candidate:** Linux WindowCatalog (not started) |
| **A1** | The first administration scenario on a tested template | TODO; only after P3 and P4 on all seven backends |
| **P5** | Advanced updates, resource-set delivery, replay | Deferred; does not block P3/P4/A1 |
| **P6** | E2E backend evidence accumulates inside P3/P4 | IN_PROGRESS in verified scope; not a separate complete regression matrix |

### P1 - delete the network (by dependencies, not by coincidence of the word Shared)

| ID | The Domain | The result |
| --- | --- | --- |
| **P1.1** | `shared_*.cpp`, `memory_transport`, `sync_frame`, `link`, `APPTRAVERSE_ENABLE_SHARED_NODE`, legacy chat/shared demos, `aether-client-cpp`, CTest-related | **DONE** — Core + catalog/minimal without replication/network |
| **P1.2+** | Graph after P1.1 | Remove only unreachable |

### P2 - application template (minimum)

`ApplicationModelRuntime`, `ApplicationUiSession`, `ModelObjectProxy`, Platform hosts – a common mechanism for **MinimalApp** and **WindowCatalog**.

| ID | Meaning | The Domain |
| --- | --- | --- |
| P2.a | Single download checkpoint | **PASS** — `TryLoadPersistedModelFromStorageSidecar(DirectoryDomainStorage&)` |
| P2.b | Remove runtime `StabilizeDistilledPersistentSnapshot` (MinimalApp) | **PASS** — `minimal_app_lifecycle.cpp` |
| **P2.d.1** | Checkpoint through `BinaryArchive` (typed payload) | **PASS (historically `6676f7d`)** — - replaced by P2.d.1R |
| **P2.d.1R** | Elimination of a separate persistent checkpoint | **PASS** |
| **P2.d.1R.1** | MinimalApp + headless persistence | **PASS** — `minimal_app_lifecycle`, `model_persistence_test` |
| **P2.d.1R.2a** | WindowCatalog without sidecar | **PASS** — `window_catalog_lifecycle`, `window_catalog_model_test` |
| **P2.X1** | Required UI + assert without side effects | **PASS** — `WinPushButtonPresenter`, `InitializeNewPresenters`, checkpoint Save/Load |
| **P2.d.1R.2b.1** | Persistence tests without checkpoint API | **PASS** — `model_persistence_test`, `minimal_app_win32_acceptance_test` |
| **P2.d.1R.2b.2** | Cycle/rehydration tests via DomainGraph | **PASS** — `checkpoint_load_cycle_persistence_test`, `checkpoint_load_rehydration_test` |
| **P2.d.1R.2b.3a** | PresenterGraph persistence via DomainGraph | **PASS** — `presenter_graph_persistence_test` |
| **P2.d.1R.2b.3b.1** | Windows HWND persistence via DomainGraph | **PASS** — `presenter_win_hwnd_persistence_test` |
| **P2.d.1R.2b.3b.2** | Cross-process presenter via DirectoryDomainStorage | **PASS** — `apptraverse_presenter_platform_persist_roundtrip` |
| **P2.d.1R.2b.4** | Runtime ObjPtr ref persistence via DomainGraph | **PASS** — `model_persistence_runtime_ref_test` |
| **P2.d.1R.2b.5** | Remove the persistent checkpoint API from the library | **PASS** — regression: model/presenter persistence + catalog model |
| **P2.d.1R.2b** | Consumer Migration + Removal of the Checkpoint API | **PASS** |
| **P2.d.2.1** | Structural publication envelope `BinaryArchive` | **PASS** — bitmap structural + frame E2E + contract/model runtime |
| **P2.d.2.2** | Graph payload (`ObjClassData` + Node generations through `BinaryArchive` | **PASS** — - Same regression + `window_catalog_model_test` |
| **P2.d.2.2R** | NDEBUG-safe `DeserializeObjectGraphFromBuffer` | **PASS** — - The same five Debug regression |
| **P2.d.2.3a** | Initial publication envelope `BinaryArchive` | **PASS** — bitmap + structural + contract/model/catalog |
| **P2.d.2.3b** | Incremental publication envelope through `BinaryArchive` | **PASS** — straight `ApplyIncrementalPublication` + contract/catalog |
| **P2.d.2.3c** | Single-object `ClassData` through `BinaryArchive` | **PASS** — model runtime direct incremental + contract/catalog |
| **P2.d.2.4** | Close/Open presenter lifecycle test observation | **PASS** — `application_ui_session_test` (test-only fix) |
| **P2.d.2.5** | UiMirror Batch Publication `BinaryArchive` | **PASS** — `TestUiMirrorBatchPublication` + ui session + contract |
| **P2.d.2.6** | Final UI publication audit | **PASS** — §P2.d.2.6, Debug acceptance matrix |
| **P2.d.2** | UI publication wire `BinaryArchive` | **PASS** — P2.d.2.1–P2.d.2.6 |
| P2.d | Staff serialization (storage + publication) | **PASS** — P2.d.1R + P2.d.2 |
| P2.e.1R | Fixture: General Backing, Cold Load, Lazy `Load(C)` | **PASS** — `TestCanonicalCloneTwoObjectGraphWithConstBoundary` |
| P2.e.1 | Loaded graph R→D + external const C; remap staff Save (Æther `CloneSaveRemap`) | **PASS** — partly **§13.3**, Not PASS **13** |
| **P2.e.2** | Loaded Node graph: `GraphSerializationScope::CanonicalClone`, fresh base/journal per copy | **PASS** — `TestCanonicalCloneNodeGraphWithFreshHistory` |
| **P2.e.2R** | Fresh history by exact remap set of copies (any type of root) | **PASS** — `TestCanonicalCloneObjContainerWithNestedNodeHistory` |
| **P2.e.3** | Unloaded dynamic child: reference visitor + lazy link preserved | **PASS** — `TestCanonicalCloneUnloadedNodeChild` |
| **P2.e.4** | Presented window prefab: `stable_prefab_ids`, W/V origins, double clone | **PASS** — `TestCanonicalClonePresentedWindowPrefab` |
| **P2.e.5** | WindowCatalog `AddWindow` via distilled prefab + `WindowCatalog/S1` (`window_prefab`) | **PASS** — model test; MinSizeRel manual (clone/open/geom/locale) **user confirmed**; Z-order defect → **P2.e.5R** |
| **P2.e.5R** | Desktop Z-order persist: `WindowCatalog/S2` (`desktop_z_order`), shutdown capture, `after_initial` restore | **PASS** — `TestCatalogDesktopZOrderPersistence`; MinSizeRel manual Z-order **LAUNCHED** |
| P2.e | Graph Clone prefab (ObjId remap, origin, shared const) | **IN_PROGRESS** — Complete lazy closure **TODO**; holder/title builder **TODO** |
| **P2.f.1** | WindowCatalog MinSizeRel: RAM **BACKING** + **USER** + `OverlayDomainStorage` | **PASS** — after **P2.f.1R** (W/V supply constants, load_only MinSizeRel) |
| **P2.f.1R** | W/V (`ObjId` 15/16) at `kSupplyConstants`; MinSizeRel `win32_window_catalog_demo_load_only` + overlay test | **PASS** — `apptraverse_window_catalog_embedded_overlay_test`; two launches load_only + WM_CLOSE |
| **P2.f.2** | `RunApplicationModelSession` + hooks; WindowCatalog / MinimalApp | **PASS** — `TestModelSessionLoadRunPersist`; both demo link |
| **P2.f.3** | `RunEmbeddedApplicationModelSession` (BACKING + USER overlay → model session) | **PASS** — WindowCatalog + **MinimalApp** headless E2E; **MinimalApp Win32** build-time embedded + acceptance; **MinimalApp Linux** build-time embedded + `linux_minimal_app_l3_smoke.py` (USER overlay cold, no runtime distill bootstrap) |
| P2.f | Lifecycle Library Point | **IN_PROGRESS** |

Don't wait for the full Clone/update/rollback matrix. Don't replace prefab with manual copying of window fields.

### P3–P6

#### Retained results of the previous phase

| ID | Actual outcome | Status and limitation |
| --- | --- | --- |
| **P3.1a** | WindowCatalog common model/actions | **PASS**; does not confirm the availability of the new template |
| **P3.1b** | General builder, Windows/Headless adapters, Headless E2E | **PASS** (win64 Debug); not seven backends |
| **P3.2a** | Web initial WindowCatalog DOM | **PASS locally**, commit **`2c73b99`**, Emscripten 3.1.64 + browser smoke; build used uncomplicated Æther hotfix in CPM tree |
| **P3.2 (remaining)** | Web actions and persist/reload | **Moved to P4.C2/Web** after library template; not DONE, not current NEXT |

#### P3.T – Library template before application

| ID | Narrow result | Completion criterion |
| --- | --- | --- |
| **P3.T0** | Set boundaries and a new line | **DONE (doc-only)** no new code/backend PASS has been announced |
| **P3.T1 — PASS** | 14-patch chain + lazy-safe save; WASM cold load | Lazy #14 **removed** (`d3b590d`); patch **`nested-obj-archive-deseri`**: no-op deseri with active reader **only** for **`ae::Obj`** (`base_`); contract frame-size checks; Win + WASM smoke **PASS** — [PROGRESS §P3.T1](./PROGRESS.md#p3t1-is-a-reproducible-ætherwasm-patch-2026-10-28-pass) |
| **P3.T2a — PASS** | MinimalApp common builder + Headless session E2E | [PROGRESS §P3.T2a](./PROGRESS.md#p3t2a--minimalapp-at-application-sessions-2026-10-29-pass) |
| **P3.T2b — PASS** | Neutral Window/List/Button input; list selection Event | `SetUiListSelectionEvent`; presenter proxy route; [PROGRESS §P3.T2b](./PROGRESS.md#p3t2b---neutral-component-contracts-2026-10-29-pass) |
| **P3.T2 — PASS** | Minimal template scope (sessions + contracts) | T2a+T2b; **NEXT P3.T3.H** |
| **P3.T3.H — PASS** | Headless MinimalApp lifecycle/save/cold-load | `apptraverse_minimal_app_headless_test` (DirectoryDomainStorage, two sessions); [PROGRESS §P3.T3.H](./PROGRESS.md#p3t3h--headless-minimalapp-lifecycle-2026-10-29-pass) |
| **P3.T3.W1 — PASS** | Native WM_COMMAND → presenter `OnCommand` (BN/LBN) + publication graph E2E | Full model window + `ApplicationUiSession` + desktop proxy + frame/control routes; [PROGRESS §P3.T3.W1](./PROGRESS.md#p3t3w1--windows-presenter-command-routing-2026-10-29-pass) |
| **P3.T3.W2 — PASS** | Windows list selection sync from mirror | `ApplyPublishedListSelection` into `SyncFromMirror` upon `notify_list_selection_change`; E2E in `win_ui_command_routing_test`; [PROGRESS §P3.T3.W2](./PROGRESS.md#p3t3w2--windows-list-selection-sync-from-mirror-2026-10-29-pass) |
| **P3.T3.W** | Windows backend and general Window/List/Button | MinimalApp via public library targets; native host/controls without dependency on WindowCatalog |
| **P3.T3.Web** | Web backend and general Window/List/Button | Same session and components; UI delivery, DOM lifecycle, multiple views, save and confirm browser storage record |
| **P3.T3.Web6 — PASS** | Web MinimalApp: build-time embedded BACKING + IDBFS USER | Node exporter → `embedded_distilled_minimal_app_supply.h`; `RunEmbeddedApplicationModelSession`; empty USER → BACKING without bootstrap; Save/shutdown `PersistMinimalApplicationEmbeddedUserOverlay`; aether patch `origin-facet-overload-set` (versioned/reflection selection for em++; replaced with P3.T3.O1); [PROGRESS §P3.T3.Web6](./PROGRESS.md#p3t3web6--web-embedded-backing--idbfs-user-2026-11-04--pass) |
| **P3.T3.O1 — PASS** | Origin in Obj/S0; new prefab layers by origin | Reference to origin - field `Obj` in the original scheme (Obj/S0, regular reflection-series); service Obj/S1 and inheritable Load/Save. Separately: the prefab layer, which is not in the instance, is read by origin in the standard `LoadVersion` (one step); the in-house USER layer of the instance is prioritized; the former format (Obj/S1) profiles are not supported; [PROGRESS §P3.T3.O1](./PROGRESS.md#p3t3o1--origin-objs0--prefab-layers-2026-11-04--pass) |
| **P3.T3.AE — PASS** | Android embedded BACKING + USER | Host exporter (`android/host_export`, Build Host from NDK CMake `embedded_distilled_minimal_app_supply.h`; production `.so` without builder/bootstrap; `RunEmbeddedApplicationModelSession` + USER `DirectoryDomainStorage`; `hooks.persist` checkpoint `persist_model` → `PersistMinimalApplicationEmbeddedUserOverlay`; Presenters are divided into portable descriptions (`apptraverse_ui_android_presenters`) and JNI `AndroidUiNativeViews`; E2E `EmbeddedColdStartInstrumentedTest` (Kill only `:demo`); [PROGRESS §P3.T3.AE](./PROGRESS.md#p3t3ae--android-embedded-backing--user-2026-11-04--pass) |
| **P3.T3.A** | Android backend | **P3.T3.A1–A2R1 PASS**; **P3.T3.A PASS**; **NEW_PID** + **`connectedDebugAndroidTest` 12/12 PASS** (§P3.T3.A); Headless+§W2+WASM×3 **PASS** |
| **P3.T3.L** | Linux backend | **P3.T3.L1–L3 PASS**; §[P3.T3.L3](#p3t3l3--linux-minimalapp-persistence-lifecycle); **WindowCatalog GTK consumer** — **`linux_window_catalog_demo`** embedded + `linux_window_catalog_l3_smoke.py` **PASS** ([PROGRESS §P4 WC Linux](./PROGRESS.md#p4-wc-linux-gtk-embedded--2026-11-05)) |
| **P3.T3.M — PASS** | macOS backend | Reusable library Swift/AppKit/SwiftUI host and controls + generic thin Objective-C++ bridge; example-only entry/composition; presenter-unload callback detach; hosting-cycle teardown; stable row ObjId display identity; embedded BACKING + USER; two-process native E2E PASS; [PROGRESS §P3.T3.M](./PROGRESS.md#p3t3m--macos-minimalapp-embedded-user-2026-11-05--pass) |
| **P3.T3.I** | iOS/iPadOS backend | UIKit/SwiftUI integration in general session; mobile lifecycle and page display |

P3.T3 execute **backend** h → W → Web → Android → Linux → macOS → iOS / iPadOS; break each backend into small completed tasks. First initial UI, then commands / changes, then the usual save / cold-load / lifecycle — **BLOCKED / NOT RUN**, Do not write seven hosts at once and create a universal framework before the first scanned slice.

<a id="p3t3l--linuxgtk-minimalapp"></a>

#### P3.T3.L — Linux/GTK (MinimalApp)

| ID | Narrow result | Completion criterion |
| --- | --- | --- |
| **P3.T3.L0** | Planning + read-only toolchain probe | **DONE (doc-only)** — [PROGRESS §P3.T3.L0](./PROGRESS.md#p3t3l0--linuxgtk-toolchain-probe-2026-11-02--planning-only); Linux code **not** beginning |
| **P3.T3.L1 — PASS** | Initial publication → GTK chrome | **`linux_minimal_app`** (WSL **`Ubuntu`**, GTK3); title + list rows from mirror; UI commands/persistence - — **L2/L3** — [PROGRESS §P3.T3.L1](./PROGRESS.md#p3t3l1--linux-minimalapp-initial-gtk-screen-2026-11-02--pass) |
| **P3.T3.L2 — PASS** | UI commands | §[P3.T3.L2](./PROGRESS.md#p3t3l2--linux-minimalapp-ui-commands-2026-11-02--pass) |
| **P3.T3.L3 — PASS** | Save / cold-load / lifecycle | §[P3.T3.L3](./PROGRESS.md#p3t3l3--linux-minimalapp-persistence-lifecycle-2026-11-02--pass) |

**P3.T3.L1 is the first small E2E slice (first screen only):**

- **General model (single):** `minimal_app_common` — `minimal_application`, controls, prepare, persistence hooks, window events/lifecycle; **not** introduce a second application model and **not** copy WindowCatalog graph.
- **Builder:** `minimal_app_graph_builder` / `BuildMinimalApplicationGraph` — - the same graph as Headless/Windows/Web/Android; platform adapter `examples/minimal_app/linux/minimal_app_graph_linux.cpp` (simulated `windows/minimal_app_graph.cpp`, `android/minimal_app_android_graph.cpp`) only substitutes GTK presenters factories.
- **Session:** `ApplicationModelRuntime` + `ApplicationUiSession` + `ModelObjectProxy`; Model thread through existing thread `RunMinimalApplicationModel` / `minimal_app_lifecycle` (how `WinApplicationHost` / `AndroidApplicationHost` into `minimal_app_main`).
- **Library (new code in `src/platform/linux/`, headers `include/apptraverse/platform/linux/`):** GTK application host (main loop, UI-thread dispatch, `SetPresentationRoot`, optional loading shell; window/list/button presenters with `SyncFromMirror` and `ResolvePresentedListRowPrimaryTexts` (**P3.T3.A2R1**); CMake target (e.g. `apptraverse_ui_linux`) — `pkg-config gtk+-3.0`; common without GTK/GLib types.
- **Consumer:** subtle `examples/minimal_app/linux/minimal_app_main.cpp` + `CMakeLists.txt` — - Callbacks like `windows/minimal_app_main.cpp` (`run_model`, `request_stop`, window close → `RequestStop`); **without** Surfaces demo wiring.
- **Clearly outside L1:** uI teams (click → Event, Apply, Open Detail **L2**; save/cold-load/shutdown persistence → **L3**; WindowCatalog port → **P4**.

**Assembling and launching (target loop after implementation):**

- WSL: **`wsl -d Ubuntu`** (default implicit distro on a probe machine **BLOCKED** — - see PROGRESS; assembly tree under worktree, preset **`linux-x64-debug`** / Ninja+gcc, `APPTRAVERSE_BUILD_EXAMPLES=ON`, `APPTRAVERSE_BUILD_LINUX_GUI=ON`.
- Preflight: `tools/runners/run_apptraverse_platform.py` (`LINUX_PROFILE`, optionally `gtk3_available()` / `require_gtk3` for GUI targets.
- GUI smoke: You need a worker **`DISPLAY`/`WAYLAND`** a WSL session or a separate headless-GTK test strategy at the implementation stage; **`xvfb-run`** probe **not** confirmed - not to assume without verification.

**NEXT:** **P3.T3.I — iOS/iPadOS MinimalApp**, a separate iteration; P3.T3.M did not start. **P3.T3.M macOS PASS**: Swift/AppKit/SwiftUI, thin Objective-C++ bridge, embedded BACKING + USER, two-process native E2E ([PROGRESS §P3.T3.M](./PROGRESS.md#p3t3m--macos-minimalapp-embedded-user-2026-11-05--pass)). Earlier: **P3.T3.AE PASS**, **P3.T3.Web6 PASS**, **P3.T3.O1 PASS**; origin as a reference in Obj/S0 and delivery of new prefab layers to instances - different mechanisms, Obj/S1 for origin is not used; history of WindowCatalog mandatory graph (pass 1-7) -) — [PROGRESS §WindowCatalog required links](./PROGRESS.md#windowcatalog-required-links-fatal-2026-11-02).

**Reference only (do not postpone the session):** `examples/window_catalog/linux`, CTest `apptraverse_surfaces_linux_smoke_test` — GTK idioms; **not** `SurfacesModelSession` / hand mirror for template.

#### Limits of responsibility and dependency

| Layer | Duties | Doesn't belong to the layer |
| --- | --- | --- |
| **General library** | Objects/Node/Events, serialization, Clone, storage composition, model queue, publication, UI mirror, proxy, general control/binding models and lifecycle | WindowCatalog/WindowHolder, applied numbering, DOM/JNI/HWND, platform event loop |
| **Backend Library** | Native presenters, UI-thread dispatch, event loop, native resources, layout/DPI conversion, native input → semantic callback, path/access to storage and end of recording | Add/Delete/Open, proprietary copy of model session or wire format |
| **Consumer** | Root/Events, registration of your classes, resources, prefab, graph composition, backend/supply selection, application prepare/persist policies via template | Copies of generic host/controls, manual mirror/queue implementation, native handlers of common controls |

Addictions are directed **consumer → public template/controls + selected backend → shared library → Æther Objects**. The general library and backend do not include headers from `examples/`. Platform headers are available via platform API; common API does not require native types.Bootstrap/embedded supply is selected at the composition point; Windows `window_catalog_graph.h` windows-generated supply is not part of the general lifecycle.

Apply boundaries to specific locations found, do not start a general audit:

- `common/window_catalog_lifecycle.cpp` now chooses Windows graph/supply; the general way to highlight without the second model and without removing working mechanisms.
- `web/window_catalog_web_app.cpp` now has a separate bootstrap, initial-only consumer and an empty persist hook; transfer mechanisms to reusable template/backend, leaving the application only hooks.
- `web/window_catalog_graph_web.cpp` they are currently using fixed `catalog-*` DOM IDs and `WindowHolder`; Library controls work with common UI types and runtime native references for each instance.
- Windows/Headless list adapters duplicate application selection/activation wiring; its meaning remains general application, native list does not know WindowCatalog.
- Old Linux/macOS/mobile `SurfacesModelSession` and manual mirror construction is not portable to the new template; use only suitable native implementations.
- Compile policy without RTTI/exceptions is the same; target-runtime and host-exporter are the same. Generation/packaging does not imply that AppTraverse is a root CMake project.

Contracts verifiable at each E2E:

1. Model Domain belongs to model thread; UI works with mirror. Teams go through proxy → Events → Commit/Apply → publication.
2. Object Load/Save does not create native resources. Presenter activation/update/unload runs on a UI stream; parent/child ordering is saved.
3. Backend delivers notifications without changing the overall ownership of the publication. Do not replace the channel with a single rewritable pending slot; each accepted publication and its sidecar are agreed.
4. Save semantics are general; triggers desktop close/mobile background/Web flush are platform-based. Save is not solely desktop exit; View/Activity detach is not the same as removing a model session.
5. The logic window can be displayed by a desktop window, DOM panel, or mobile page. Desktop geometry/Z-order and mobile viewport/navigation differ distinctly; the phone's dimensions do not overwrite desktop intent.
6. Native handles, host pointers and callbacks runtime-only Profile transfer between backend/ClassId **not confirmed**; to provide one template does not mean to implement cross-backend migration; not to replace different schemes with the same ClassId; not to disable unknown-ClassId rejection.
7. Add new abstractions only for real general duty; reuse existing classes and callbacks; do not introduce managers/wrappers/new protocols for testing or future scenarios.

#### P4 - WindowCatalog as a consumer

| ID | The result | Verification |
| --- | --- | --- |
| **P4.C1** | WindowCatalog connects to template and library controls; only model/actions/localization/prefab/composition remain | One common builder; platform factory selects presenters; runtime Add uses Clone; no copy of host/session/native controls |
| **P4.C2** | One WindowCatalog E2E on each of the seven backends | Add×2 → language → selection → Open/Close → Delete → save → new Domain/cold load; mirror, origins W/V, numbering and lazy prefab saved; Headless without native UI |

The current Windows/Headless WindowCatalog serves as a regression during P3; point migration along with library change is permissible **P4 PASS** the independent MinimalApp remains the second consumer: an assembly without WindowCatalog headers/sources proves no inverse dependencies.

#### A1 / P5 / P6

**A1 - Administration annex:** begin **only after P3 and P4 on seven backends**. Use the same template and controls; transport administration is a separate application. SharedNode, replication and network client do not return to the kernel.

**P5 - Deferred / does not block P3/P4/A1:** extended updates/resources/replays. **P6:** record actual E2E backends within P3/P4; this is not a certification or requirement of a full CTest.

**DEFERRED** (Not DONE, No Contract Rejection): Replacement `kSupplyConstantIds` (current mechanism working; place of const-sign **OPEN**); new prefab layers for instances beyond P3.T3.O1 (multi-step origin chains, Node/Event/Presenter layers, separate source for base); historical base and full T16/T17; full Clone/upgrade/downgrade matrix; additional lazy closure; resource pumping/activation; permanent cache; universal journal export; general repository audit; production hardening and corner-case matrices.

### Code compliance with the rules (control table)

| The Domain | Violation/duty | The challenge |
| --- | --- | --- |
| Core CMake | Historical dependence on SharedNode/replication | **P1.1 DONE**; not to return |
| `node.h` | Historical SharedNode members for `#if` | **P1.1 DONE** |
| Lifecycles | Inline checkpoint ×4 | **P2.a PASS** |
| Serialization | UI publication wire | **PASS** — `BinaryArchive` envelopes + `ClassData`/`ObjClassData` (P2.d.2); persistent storage without checkpoint sidecar (P2.d.1R) |
| MinimalApp | Runtime Stabilize at shutdown | **P2.b PASS** |
| Catalog graph | Total composition highlighted; reusable backend and lifecycle not yet complete | **P3.1b PASS**; further separation **P3.T/P4.C** |
| Web CMake | `-fexceptions` on the Surface Web | P4 |
| Style | In-class initializers, additional diagnostics (where available) | P2-P4 by file |

**Assembly:** default **Debug**, MinSizeRel is on demand. Release/clean/fresh populate is not the default.

---

## Principle of development (v0.3)

**First, a fully working prototype of all the major architectural mechanisms; only then corner cases, hardening and production readiness.**

At the current stage:

- Happy path and checks **basic semantic invariants** (ObjId, origin, aliases, lazy, USER/const, versions S, Event, historical base, replay, Clone, no loss of user changes).
- **Not** add: CRC, hashes, signatures, defensive parsing, limits, retry/fallback, crash recovery, tests of corrupted files, security preflight, trusted publishers, complex compatibility policies, atomic updates out of the box.
- **Not** create managers, wrappers, and additional layers of infrastructure without a real need.
- Use full-time serialization Æther **`BinaryArchive`** and the existing object system; do not complicate the API for hypothetical scenarios.
- The same goes for the future **Download Manager**, **Update Manager**, plugins and package loading: at the prototype stage artifacts are considered **correct**, created by our means and compatible with **preselected** script.

**Production-hardening** (Signatures, recovery, malformed files, sandbox plugins, etc.) — **stage-final** ([iteration 22](#22---production-hardening---separately-after-a-functional-prototype)); **not** is a condition for the completion of a functional prototype (iteration **C0**, **12–21**).

---

## Object Core Regulations (v0.3/01 plan)

1. Staff only **`DomainGraph`**, **`Load`/`Save(Version<S>)`**, **`BinaryArchive`**.
2. The connections within the graph — **`ObjPtr`**, **`LocalPtr`**, **`SharedPtr`** in scope semantics **`ObjId`** — identity, storage keys, indexes, Domain boundaries; **not** instead of live object communication in persisted fields.
3. Mandatory persisted fields **without** implicit defaults from constructors, member initializers, or fallback.
4. Required graph — all-or-nothing; **lazy unloaded** — - normal condition.
5. Artifacts of the prototype are considered correct: **not** add CRC, hashes, signatures, malformed/corrupt-file tests, recovery, additional limits. **22**).
6. Semantic invariants are required: USER, origin, history, replay, unknown layers, compaction guard (**11B.2**).
7. **Not** create additional managers, registries, wrappers and parallel runtime paths.
8. Small iterations, existing regressions, Google C++ Style, C++20, without RTTI/exceptions.

---

## Work order (after 11)

**Object Core (roadmap on unified, no repeat PASS without tests):** **13 IN_PROGRESS** — **13.1–13.2 PASS** → **13.3–13.6 TODO** → **14–16 TODO**. **12R** / **12B PASS**. **C0 PASS**. **11** — - partial PASS (**11A**, **11B.2**; full **T16/T17** — Stages **17–22** — roadmap.

**Unified integration (historical coordination merge → P0):** **U1–U4 PASS**, **U5.1 PASS** (`8c863bc`); **U5.2–U6** and **9D–9H** queue **cancelled** — - See. [§P0–P6](#active-multiplatform-windowcatalog-plan-p0p6). Audit: [unified-architecture-audit.md](../integration/unified-architecture-audit.md) (cut-off `53245f0`, The recommendations of U5.2+ do not apply to the old numbering.

| Step | ID | Status (archive) |
| --- | --- | --- |
| Catalog model test | **U1** | **PASS** (`8835d26`) |
| Manual Windows WindowCatalog | **U2** | **manual PASS** |
| PLAN/PROGRESS sync | **U3** | **PASS** |
| Architectural auditing | **U4** | **PASS** (audit-only) |
| Shutdown-save → exit code | **U5.1** | **PASS** (`8c863bc`) |
| U5.2–U5.6, U6 | — | **cancelled** → **P2–P6** |

---

## Current status (code `df536e6` — Object Core baseline; unified see para. [PROGRESS §Unified](./PROGRESS.md#unified-integration-integrationunified-application))

History of iterations **01–11** it's not texting.

| The Domain | Status |
| --- | --- |
| **01–09** | **PASS** fixture scope (headless prefab, supply, active-release, equivalence). |
| **10A–10E** | **PASS** — R0–R2, USER S0/S1, WindowC, rollback, `ShouldSaveVersion`, root-save. |
| **11A** | **PASS** — Complete WindowC compaction on R2. |
| **11B.1** | Detected and reproduced regression (R1 compact without guard). |
| **11B.2** | **PASS** — Guard compacts with unknown persisted S at Node and historical base. |
| **C0** | **PASS** — **C0.1** doc, **C0.2.1**/`C0.2.2` code, **C0.3** verification ([PROGRESS §C0.3](./PROGRESS.md#c03verification-of-stored-machinery-pass)). |
| **Iteration 11** | **IN_PROGRESS** (fixture compaction/replay **T16/T17** — - Nope). |
| **T16/T17** | Partial coating; **not** PASS. |
| **Complete R0-R5**, **T01–T18** | **Not** completed. |

**12A (doc, `ed5eef9`):** completed; payload **`ObjId`** into **12A** — **historical draft**, revised in **12R** (lazy **`ObjPtr`**). **12R PASS**; **12B PASS** (overlay RAM + disk/process matrices).

**Architectural gap (remains):** **Clone** manually in fixtures; there is no universal Clone/S-evolution (**13+**). Origin on a regular basis **`Obj::SetOriginId` / `origin_id()`**, the reference is stored in **`Obj/S0`** (**P3.T3.O1**; previously **`Obj/S1`** — **12R/12B PASS**, replaced); separate **`object_origin.h`** for **12B** **not** API is sufficient.)

**The next active step (application):** **P2** — Application template (minimum persistence/Clone). **Object Core roadmap** (13.3+, release fixtures) – reference; does not block P1–P4, useful points in **P2/P5**.

---

## Target model (briefly)

The appendix divides **delivery number Release R**, **class S serialization version** (layers on the disc) and **EXE** with a full initial distilled graph. The user state lives in **USER**; Supply constants - in catalogs **state/R** the old EXE does not destroy unknown layers; the compaction of the journal does not remove events with newer saved layers than the current process understands.

---

## Solution: headless prefab proof (Surfaces 06 cancelled)

**Status:** accepted in the document; checked fixture **before** full R0-R5 runner.

- **Release-lifecycle** (R0→R5, USER/backing, schema S) checked **separate headless application** on **NullPresenter**, Surfaces Demo GUI/Win32 lifecycle.
- **Surfaces Demo** demo/evolution remains; **not** oracle for R0-R5 and **not** receives the startup switch to embedded/backing in this thread (iteration **06** Surfaces **cancelled**).
- **Constants** (localization/label strings **next to the place of use** (Presenter → Localization → `strings[]`), and not separately `SupplyCatalog`.
- **Dynamic instances** created from **prefab-graph** (Two prefab of the same class with different defaults); **origin** `instance ObjId → prefab ObjId` serialized only in canonical test-only **`PrefabPtr<T>`** (`prefab_id` + instance `ObjPtr`; lazy — flags `ObjPtr`).
- **Aliases** (Preferences → WindowA, Presenter → Window `ObjPtr` / references; **not** second `PrefabPtr` on the same instance.
- **Unknown Event (T18 fixture):** `prefab_release_unknown_*` — (1) flat Event root: fail-closed **`LoadRoot`**; (2) **`write-journal-unknown` / `load-journal-target`**: fail-closed load at Event **`Node::journal`**. Complete **T18** PASS - no claim.
- **T18:** separate branch fixture - Event with **classid** for the old EXE **explicit refusal prior to change to USER**; the new EXE re-downloads the payload and log.

The build-time embed/distill mechanism (**iteration**) **persistence** and is reused for prefab backing in fixture (`apptraverse_prefab_release_*`).

---

## Three independent entities

### Release R

- Sequential deliveries: R0, R1, R2, ..
- Used for updates, rollbacks, and active constant delivery selection.
- **Not** it is the same as the class S circuit number.

### Class schema S

- For the present `ClassId`: layers S0, S1, S2 ... in the catalog `ObjId/ClassId/S`.
- New layer – separate file; old layer `Load`/`Save` they're still working.
- New fields don't rewrite bytes of old layers.

### EXE

- Contains the complete initial distilled state of the delivered graph (including lazy nodes and all supported class layers).
- Every delivery releases **full-fledged** EXE for clean installation.
- Compatible old EXE can read subsequent **binary** continuous delivery (offline delivery `state/R` — - outside the scope of implementation.

---

## Catalogues (target structure)

```
state/
  active-release # project name; format - separate iteration
  user/
    ObjId/
      ClassId/
        0
        1
        2
  0/ # R0 - constant supply data
    ObjId/
      ClassId/
        S
  1/
  2/
  3/
  4/
  5/
```

- The top numerical catalogs — **constant supply** data (Release R).
- **USER** — Only the user dynamic state.
- Names and layout below **fixed by the iteration solution 02** (Document); in code and on disk for users **not yet implemented**. Current code: `DirectoryDomainStorage` randomly `root`, Surfaces `--state-dir` as one USER directory, overlay/backing in fixtures.

---

## Iteration Solution 02 – Catalogs and Supply Numbers

**Status:** adopted in the document (iteration **02 PASS**); implementation, migration and resolver - subsequent iterations.

### Names and roles

| Pathway | Appointment |
| --- | --- |
| `state/` | Application state root (one instance per profile/installation). |
| `state/user/` | **One USER** for all Release R updates and rollbacks; Layer key unchanged: `ObjId/ClassId/S`. |
| `state/<R>/` | Constant data **supply** (`R` = `0`, `1`, `2`, decimal nonnegative. Not SHA, not SHA `ClassId`, not Debug/Release. |
| `state/active-release` | Instructions **lively** supply R for reading constant/backing; **not** class S version of the circuit. |

Inside `state/<R>/` the same logical key is allowed `ObjId/ClassId/S`, as in USER (physical form - see below. **07**). **Not** declare a tree of individual files as the only future binary package format (**07**).

### Release R, schema S and EXE

- **R** — number **supply**; Increases and increases with change **logic alone** (logic-only), and when changing the constants / diagrams.
- **S** — - version of serialization **class** (`…/ClassId/S`); **not** it increases automatically with each R.
- **EXE** contains a complete initial distilled graph **his own** supply of R.
- **USER** (`state/user/`) — **single** profile catalogue; **not** a separate copy of the USER for each R.
- Binary supply constants in `state/<R>/` **not** substitute **not** rewrite user dynamic layers to USER.
- **Clean installation** full-on **not** requires directories of all previous Rs (Historical Rs may remain on the rollback/offline drive, but are not required for first run).
- **Logic-only** delivery **not** it requires an artificial empty constant packet `state/<R>/`.
- Catalogue availability `state/5` **self-activating** R5. **Forbidden** the rule "take the maximum numerical catalog" as the choice of active delivery - the choice only through **08** (`active-release` and the harmonized algorithm).

### Harmonization with `DirectoryDomainStorage`

- [`DirectoryDomainStorage`](../../include/apptraverse/directory_domain_storage.h) receiver already selected **`root`** serve `ObjId/ClassId/S`; **choice R is not included** c) his current duties (see audit **01B**).
- Future **`state/user/`** — - the same mechanism, another root; **`state/<R>/`** — Separate roots (or backing) for supply constants.
- **Now:** Surfaces Demo transmits `--state-dir` **directly** as the root of USER (equivalent to the future `state/user/`, but **without** wrapper `state/` and **without** neighbouring `state/<R>/`). Semantics `--state-dir`, Existing profiles and automatic migration **change** in iteration 02.

### Deferred (not part 02)

| Iteration | Theme |
| --- | --- |
| **03** | Release config and R metadata in EXE (single source of truth). |
| **07** | Format and generation **binary** constant-in `state/<R>/`. |
| **08** | File format `active-release` and the backing/active R selection algorithm. |

Resolver, new storage APIs and const/dynamic policies in 02 **not** projected.

---

## Iteration solution 03 – release config and embedded EXE metadata

**Status:** build-time source R and probe **implemented** (iteration **03 PASS**); full distilled graph in EXE - — **05**; binary package -- — **07**; `state/active-release` / resolver — **08**. **Not** runtime `state/active-release` and **not** remove R from `APPTRAVERSE_SURFACE_DEMO_REVISION`, schema S, Git SHA or CMake configuration name.

| Element | Meaning |
| --- | --- |
| Config | [`examples/window_catalog/release.json`](../../examples/window_catalog/release.json) |
| Field | **`release`** — Compulsory JSON number, nonnegative **wholesome**, range **`0` … `4294967295`** (`std::uint32_t`) |
| Generation | [`cmake/generate_surfaces_release_metadata.cmake`](../../cmake/generate_surfaces_release_metadata.cmake) → build-tree header `surfaces_embedded_release.h` on `apptraverse::window_catalog::kEmbeddedRelease` (`unsigned`, the range is checked as `uint32_t`) |
| Connection | [`cmake/apptraverse_surfaces_release_metadata.cmake`](../../cmake/apptraverse_surfaces_release_metadata.cmake) — `apptraverse_embed_surfaces_release_metadata(target, config_json)`; dependence on config → incremental reassembly target |
| Verification | `apptraverse_release_metadata_probe` + CTest ([`release_metadata_probe_test.py`](../../tests/release_metadata_probe_test.py)); runner reads JSON separately from EXE |
| Surfaces Demo EXE | Config **not** connected to the GUI startup at 03; `--state-dir` changeless |

Config Errors (no field, no number, fraction, negative, overflow, missing file) → **FATAL** at the generate stage, **without** fallback `R=0`.

---

## Iteration solution 04 – contract const vs dynamic

**Status:** contract **recorded**; **storage** into [`OverlayDomainStorage`](../../include/apptraverse/overlay_domain_storage.h) — **implemented** (`supply_constant_ids`: Load/Enumerate with BACKING, body const **not** it's written in USER, including. `force_materialize`; **without** comparison of serialized bytes with backing and **without** runtime-opt-out Event/Apply/Commit). **Checking the correctness of Events**, changing the objects of delivery, -, — **duty**: static analysis of Cursor ([`.cursor/rules/apptraverse-coding-agent.mdc`](../../.cursor/rules/apptraverse-coding-agent.mdc)) and code review; **not** formal proof of immutability **04 PASS** *(storage + dev review)*; source of roles in the product — **05+** (manifest/embedded graph) Metadata packet — **07**; resolver R — **08**. Fact-checking — **01C** ([PROGRESS §01C](./PROGRESS.md#iteration-01c--constantity-and-references)).

### Identity and classification

| Rule | Meaning |
| --- | --- |
| Object, not reference | Constancy refers to the **delivery-place** (`ObjId` + its layers) and not to type or const-qualifier on `ObjPtr` / `ObjectLink`. |
| One ObjId - One Politics | All aliases (mutable `T*`, `const ObjPtr`, different fields of the graph **same** `ObjId` obey **single** the role of const/dynamic. |
| One C++ Type: Different Roles | One class (e.g. [`UiString`](../../include/apptraverse/ui/ui_string.h)) may describe and **supply-stand**, and **dynamic** user text - the role is given **copy** in the count's description, not the type name. |
| No sign of a role | `SharedPtr` / `LocalPtr` ([`object_link.h`](../../include/apptraverse/object_link.h)) — - only **scope** serialization; `ObjFlags::kUnloadedByDefault` — lazy load; **BACKING** it keeps constants, and **primal** values of dynamic objects. |
| Logical source | Classification is taken from **graph** (distill / embedded graph / manifest - a specific metadata medium is selected in the **05–07**, not at 04). |

### Load / Save / Change (regulatory table)

| Operation | Supply constant | Dynamic object |
| --- | --- | --- |
| **Load** | The layers are read from **backing** selected delivery R (resolver - — **08**). The absence of a mandatory constant layer in the backing — **loading**, It's not runtime-default. | First **USER** (writable overlay); in the absence, fallback on the initial state of **BACKING** ([`OverlayDomainStorage::Load`](../../src/overlay_domain_storage.cpp)). |
| **Save (regular)** | **Own** serialized **not** they're signed up to USER. **References** (`ObjId` + flags) per constant in USER **permissible** — - referent is not copied. | User changes **written in USER**. USER has **priority** over backing at Load. |
| **Save + matching with backing** | There is no USER layer for a constant (do not create a "quiet" skip instead of a policy) Current overlay skip unchanged (do not create a "quiet" skip" ([`BackingComparedStorageWriter`](../../src/overlay_domain_storage.cpp)) — - mechanism **dynamics**, not the definition of const. | If the USER layer is already there and the bytes are backing again — **USER override not removed** (01B). |
| **Change to runtime** | The pattern is changing **only through Events**; Events **don't** change const-objects - checked during development (Cursor/review), **not** runtime validation in Node/Commit/Apply **not** it materializes the const body into the USER even in in-memory mutations. | Changes via model/events are permissible; persist in USER. |
| **The boundary of immutability** | Storage does not write the body const in USER; it is **not** full runtime-immutability and **not** proof of correctness of Events. C++ const on pointer **not** this is considered enforcement. | — |

### References and circumvention of the graph

- **Reference  ⁇  referent:** banning USER recordings **body** constants **not** remove preservation **references** she's at USER.
- **Constant container:** constantity **own** field **not** extends automatically to all referents; a dynamic object attainable through a constant node or const field **not** lost - serialization bypasses the graph according to the rules `ObjPtr` / [`ObjectLink`](../../include/apptraverse/object_link.h) and the role of each `ObjId`.
- **Lazy:** do not perform Load referential **only** for classification or Save; classification by **metadata** / already known `ObjId`, not by side reading of the lazy tree.
- **Not in scope 04:** new type of pointer, separate GraphManager, change of wire format `ObjectLink` (wire = `ObjPtr`, see the comments in `object_link.h`).

### force_materialize and historical status

- `ae::DomainQuery::force_materialize` ([`OverlayDomainStorage::Store`](../../src/overlay_domain_storage.cpp), also `DomainGraph::force_materialize` into [`node.h`](../../include/apptraverse/node.h)) **not** authorizes **constants** c) USER; appointment to **04** — - still **dynamics**: `Node::base`, magazines, historical state, mandatory materialization with Save/replay/compaction (as today in overlay - see. **01B**).
- **`Node::base` don't** classify as a constant only because bytes coincide with the delivery; historical base remains **dynamic** contextually (**T16** not PASS.
- Rules of replay/compaction (**T17**) **not** change at 04 and **not** declared resolved.

### Link to current code (future implementation points)

| Zone | Files | Future responsibility |
| --- | --- | --- |
| **Role of the object** | Description of the delivered graph (**05+**); before manifest - table of roles by `ObjId` at bootstrap/load. Demo: texts [`UiLocalizationString`](../../include/apptraverse/ui/ui_localization_string.h) / invested [`UiString`](../../include/apptraverse/ui/ui_string.h) — **candidate** on the supply constants; [`UiLocaleSettings::language_index_`](../../include/apptraverse/ui/ui_locale_settings.h) — **dynamics** user. **Not** declare `UiString` constant in type. |
| **Control of change** | **Dev-time:** Cursor/review when changing Event/Apply (see coding-agent rules); **not** add runtime CanApply/Env/abort for const. |
| **Banning USER-recording layers** | **Implemented:** `Store` for const → discard writer, USER is not created (**before** branch `force_materialize` for dynamic). |
| **References and circumventions** | **No changes to Seri:** staff SaveRoot; Storage Policy **own** objId layers; dynamic descendants through the const container are saved ([`overlay_domain_storage_test.cpp`](../../tests/overlay_domain_storage_test.cpp)). |
| **Load / Enumerate** | **Implemented:** Const is backing only; USER/tombstone doesn't overlap. Dynamic is the old overlay priority. |

Wire format and the new GraphManager **not** were added.

### Storage-enforcement checks

Implemented [`overlay_domain_storage_test.cpp`](../../tests/overlay_domain_storage_test.cpp) (SaveRoot/LoadRoot, Debug + Release):

1. Save the dynamic root with reference to the constant: in USER - — **reference**, **no** body layer files are constant; Backing is unchanged.
2. In-memory mutation/event on const `ObjId` + SaveRoot — **no USER layer** body const (BACKING unchanged); Event is dev review, not runtime abort.
3. Lazy const referent: Save **without** preliminary Load of the constant body (reference is saved).
4. Two `UiString` different `ObjId`: One const, one dynamic – both roles on the same type.
5. `force_materialize`: **not** create a USER layer for the const body; **still** materialization of dynamic historical `Node::base` / journal scripts (extension of overlay/fixture tests).
6. USER override dynamic: the value is backing again **remains**.

**Don't say:** transactional "atomic SaveRoot of the whole graph"; immutability of constants  ⁇  atomic preservation of the mixed graph.

### Deferred (not part 04)

| Iteration | Theme |
| --- | --- |
| **05** | Embedded/distilled graph as a carrier of role description. |
| **07** | Binary packet and on-disk metadata of const layers. |
| **08** | Resolver R and backing selection. |

---

## Constant objects

A summary of targeted behavior; **regulation** — [§04](#iteration-solution-04--contract-const-vs-dynamic).

- Updated with external binary deliveries (offline tool puts files in the `state/<R>/`).
- The user does not change them; **layers** are not stored in USER; **references** — Yes.
- The new EXE already contains the current constants of its delivery (**05+**).
- Compatible old EXE reads newer binary deliveries through overlay/backing (partly in fixtures, not a single Release R).

**Important:** `SharedPtr` / `LocalPtr` **not** it is an automatic sign of constantity (see §04).

---

## Dynamic objects

A summary; **regulation** — [§04](#iteration-solution-04--contract-const-vs-dynamic).

- New S layers appear with the new EXE (and custom changes).
- Binary supply constants **not** update existing dynamic layers in the USER.
- User changes - only in USER; unchanged **dynamic** the layers do not materialize (overlay skip changed vs. backing).
- Lazy objects do not materialize in the USER until they are loaded and modified (const – a separate rule “not Load for Save”, §04).
- The old EXE does not remove new layers unknown to it (`CanCompactStoredState`, save v1 at A/B - see PROGRESS.

---

## Journal and base

Saved contract (partially confirmed fixtures, not full T01–T18):

| Demand | Status |
| --- | --- |
| Historic `Node::base` available after the EXE/Backing change | Checked out: distilled lazy overlay, `force_materialize`, post-compact `Save(Node)` |
| The magazine is experiencing an update and rollback | Event A/B matrix, overlay roundtrip |
| Old EXE doesn't wrap up events with unknown layers | `CanCompactStoredState` + partial prefix test |
| Once the base is fully compacted and the owner’s link is recoverable | `model_persistence` A–F, journal cold reload |
| `Load` and `TryReplayFromBase` agreed | Event matrix, replay fault tests |
| Compact through rollbacks: unknown v1, known prefix, before the first `SaveRoot` | Partially: **T17** — `CanCompactStoredState`, matrix overlay, `model_persistence` F |

**Open question (unsolved):** new dynamic layer S y **historical** user-friendly `Node::base`, Preserved from the old delivery with **their own** `ObjId`; coherence `Load` and replay (**T16**). Not considered resolved before a separate iteration.

---

## How to Release a New Version

Three typical developer procedures (release metadata and EXE generation — **iteration03**, so far only sentences.

### A. Only constants have changed

1. Increase **Release R** (Single release config - TBD)
2. **Not** change the S class.
3. Update the original distillation data.
4. Form a binary delta constant relative to an effective previous delivery `state/R`.
5. Gather a new one **full-on** for a clean installation.
6. Check: old compatible EXE + packet vs new EXE (constant equivalence).

### B. Only business logic has changed

1. Increase Release R.
2. Build a new EXE; **not** change the S without changing the format.
3. **Not** create extra binary delta constants.
4. Check the immutability of the original distilled graph (bytes of layers).
5. Arbitrary change `Apply` single-check **not** it is considered safe.

### C. Serialized field added

1. Increase Release R.
2. Increase **S** the class affected; **ClassId** keep it.
3. Do not change the format of existing layers; add `Load`/`Save` new version.
4. Update the distilled graph; collect the full EXE.
5. Check: old USER, clean installation, rollback, re-update.

**Where to store R:** a single release config next to the `state/` (JSON or analogue) + embedded metadata in EXE (iteration 03) Do not replicate R numbers from CMake/source without single source of truth.

---

## Test history of R0–R5 and T01–T18

Supply sequence (target matrix; **not** all steps are implemented as one runner:

| Release | Contents |
| --- | --- |
| **R0** | First EXE. Window S0: `width`. Localization S0. One active and one lazy Window `width`. |
| **R1** | New Constants Only; Binary Package for Old EXE + Full New EXE. |
| **R2** | New EXE; Window S1: `posx`; preserved `width` and user changes. |
| **R3** | Logic only; distilled data unchanged; new EXE. |
| **R4** | Again constants; packet for compatible EXE + full EXE. |
| **R5** | New EXE; Window S2: `border_width`; All previous dynamic layers and USERs are stored. |

**First pass R0→R5** — - **T01–T06** (step-by-step preparation and verification of each delivery), not a separate T07.

**Pullback and replay on the same USER:** **T07** — R5 → R4 → R3 → R2 → R1 → R0 step by step without repeating user actions; **T08** — - Re-update R0→...→R5; **T09** / **T10** — change `width` / `posx` after rollback to R1 / R2 with saving when returning to R5.

**Cycle-through** R0→R5→R0→R5 remains a mandatory check combining T01–T08, T09–T10 (matrix), T15, and other applicable IDs.

**What to check:** uSER files; immutability of packets; `ObjId`/`ClassId`/S; different processes; lazy not materialized needlessly; new layers upon rollback; journal and replay; no re-application of events.

**Mapping T01-T18** (original architectural document):

| ID | Focus |
| --- | --- |
| T01 | R0: first installation, dynamic `width`, lazy Window |
| T02 | R1: Update only constant, binary package and new full EXE |
| T03 | R2: addition of Window S1 (`posx`) |
| T04 | R3: Change only business logic |
| T05 | R4: Another Constant Update |
| T06 | R5: addition of Window S2 (`border_width`) |
| T07 | R5 → R4 → R3 → R2 → R1 → R0 step by step without repeating user actions |
| T08 | Re-update R0→R1→R2→R3→R4→R5 on the same USER |
| T09 | After rolling back to R1, the user changes `width`; The return to R5 keeps the new `width` and former S1/S2 |
| T10 | After rolling back to R2, the user changes `posx`; The return to R5 keeps the new `posx` and former S0/S2 |
| T11 | Clean installation of each EXE R0–R5 |
| T12 | Equivalence of new EXE and old compatible EXE with binary constant delivery |
| T13 | New EXE with built-in current constants does not overlap with the remaining old packet |
| T14 | Pre-placed package of future delivery is not applied until its activation |
| T15 | Constant A→B→A: The last delivery contains A, even if the value coincides with R0 |
| T16 | New dynamic layer of historical user `Node::base`; agreed `Load` / replay |
| T17 | Log compaction through rollbacks: unknown v1, known prefix, full compaction to first `SaveRoot` |
| T18 | Incompatible EXE/package or absence of a mandatory layer; explicit waiver without changing the USER |

Existing tests (`window_schema_layers_matrix`, `event_version_matrix`, `model_persistence`, overlay/distilled cover **fragments** (including parts **T16**, **T17**), but **not** replace the end-to-end lifecycle **T01–T08**, **T11–T15** and **T18**.

---

## Roadmap: iterations 01–14

Status of implementation — in [PROGRESS.md](./PROGRESS.md). It's just goals and boundaries.

### 01 – Code Audit vs Architecture

- **Purpose:** distill→USER, load, release numbering, const/dynamic.
- **Area:** `src/`, `include/apptraverse/`, tests fixtures, CMake distill hooks.
- **You can:** documents, tables of discrepancies.
- **You can't:** change the behavior of production.
- **Result:** report [PROGRESS.md](./PROGRESS.md) (**01A** startup/distillation, **01B** storage, **01C** const/links, **01D** redundancy/cleanup order; priority for 02–04
- **T:** — | **Dependencies:** — | **Status:** PASS* (Audit completed; production code unchanged)*

### 02 – Catalogue names and supply numbers

- **Purpose:** fixate `state/user`, `state/R`, `active-release`.
- **Area:** docs, draft layout; agreement with `DirectoryDomainStorage`.
- **You can't:** u.S.S.ER mass migration without 06.
- **Result:** section [Decision iteration 02](#iteration-solution-02--catalogs-and-supply-numbers); preparation of T11.
- **T:** T11 | **Zav.:** 01 | **Status:** PASS *(layout fixed in document; code and migration unchanged)*

### 03 – Release config and EXE metadata

- **Purpose:** single source of truth for R at the assembly stage; embedded value in probe/EXE.
- **Area:** `release.json`, CMake generate, `apptraverse_release_metadata_probe`, CTest.
- **You can't:** spread R over CMake definitions; runtime parser; change Surfaces startup at 03.
- **Result:** section [Decision iteration 03](#iteration-solution-03--release-config-and-embedded-exe-metadata); probe PASS Debug/Release.
- **T:** T12, T13* (preparation; full EXE/package - later)* | **Zav.:** 02 | **Status:** PASS *(embedded R + probe; not full lifecycle)*

### 04 - Constancy and storage rules

- **Purpose:** const vs dynamic (not just Ptr scope)
- **Area:** docs + `OverlayDomainStorage` supply constants + overlay tests.
- **Result:** section [Decision iteration 04](#iteration-solution-04--contract-const-vs-dynamic); storage PASS; dev-time Event review (Cursor rule); **without** runtime const checks in Node/Event.
- **T:** T02, T05* (preparation)* | **Zav.:** 01, 02, 03 | **Status:** PASS *(storage + dev review; manifest/Surfaces wiring — 05+)*

### 05 - Complete distillation with lazy

- **Purpose:** EXE contains all layers and lazy references according to R.
- **Area:** distill pipeline, `InitializeRuntimeNode`, graph export.
- **T:** T01, T06 | **Zav.:** 03, 04 | **Status:** PASS *(build-time export + load-only consumers)*

### 06 Headless prefab-aware proof (formerly Surfaces startup)

- **Purpose:** minimum headless R0 → R2 + prefab clone + lazy + historical base / replay + T18 unknown Event; **without** Surfaces GUI.
- **Area:** `PrefabPtr`, prefab fixture EXE, embed BACKING (05), `apptraverse_prefab_release_matrix`.
- **T:** T01, T03, T16, T18*(fragments)* | **Zav.:** 05 | **Status:** PASS * (headless prefab matrix; not Surfaces GUI)*

### 06 (Canceled) – Surfaces startup from EXE

- Surfaces Demo **not** translated to release-lifecycle/embedded startup; replaced by headless proof above.

### 07 – One Binary Packet of Constants

- **Purpose:** offline `state/R` + the old EXE reads through backing.
- **Area:** [`distilled_supply_package`](../../include/apptraverse/distilled_supply_package.h) — **prototype wire**: Æther `BinaryArchive` (target `supply_constant_ids` + upsert layers); fixture `export_prefab_release_r1_package` + `apptraverse_prefab_release_lifecycle_matrix` `--supply-package` (without resolver `active-release`). The file is considered to be the correct output of our exporter; magic/CRC/corruption validation **intentionally**; malformed package **scope**; **T18** — Object model/EXE incompatibility, not accidental file corruption.
- **T:** T02, T12* (fragments)* | **Zav.:** 04, 06 | **Status:** PASS * (one R1 package; full T12 - no)*

### 08 – Choosing an Active Delivery

- **Purpose:** `active-release` + `state/<R>/supply.bin` → effective RAM backing (headless fixture).
- **Area:** `tests/prefab_fixture_state.*` (`active-release` one `uint32_t` through `BinaryArchive`); consistent application of packages when `active > embedded`; `OverlayDomainStorage`; **without** resolver-class, scan max-R, auto-write `active-release`; Surfaces is not connected; malformed files are outside scope.
- **T:** T13, T14* (fragments)* | **Zav.:** 03, 07 | **Status:** PASS *(R0/R1 switch + R2 embedded vs active=1)*

### 09 – Equivalence of packet and full EXE

- **Purpose:** oracle: RAM backing A (R0 embed + R1 BIN)  ⁇  B (R1 embed); one USER is the same read-only state via R0+active-release and R1 EXE.
- **Area (09A PASS):** `apptraverse_prefab_release_r1`; `prefab_release_r1_supply_equivalence_test`; `prefab_release_r1_user_equivalence_matrix`; op `read-user-equivalence`. **Not** clean installation (R0 `r0-init` need); **not** full T11/T12.
- **T:** T12 * (fragment) * | **Zav.:** 07, 08 | **Status:** PASS *(09A scope)*

### 10 – New dynamic layer with existing USER

- **Purpose:** S+1 without loss of USER v0/v1; EXE rollback does not erase USER S0/S1.
- **Area (10A PASS):** `SetWidthEvent` (S0); op `set-width-a`; `prefab_dynamic_layer_roundtrip_matrix` — - chain **R0→R1→R2→R1→R2** on one USER (`width` S0 + `posx` S1 + `ReplayFromBase`).
- **Area (10B PASS):** `WindowCAddedEvent`; op `create-tool-window` (`ObjId::GenerateUnique`, S0 from backing prefab 60002, historical base; late WindowC, R2 substitutes S1 `posx` no USER S1.
- **Area (10C PASS):** ops `delta-posx-c`, `replay-window-c`; extended `inspect-window-c`; `prefab_late_instance_matrix` — USER S1 on late WindowC, rollback R1, replay. **Not** full graph clone, **not** T07–T10, **not** R0–R5 chain.
- **Area (10D PASS):** `delta-posx-c` without materialize WindowA; matrix: USER S1 only on affected WindowC/base.
- **Area (10E PASS):** CPM patch Æther `ShouldSaveVersion` — - opt-in hook in `DomainGraph::Save()` **before** `SaveVersion` (straight `SaveVersion` filterless. Fixture `PrefabWindow`: `Save(V1)` it's always full; `ShouldSaveVersion(V1)` → `user_owned_s1`; prefab supply with S1; historical base S1 via explicit `SaveVersion` (`EnsurePrefabVersionInHistoricalBase`, `user_owned_s1=false`). `OverlayDomainStorage`: legitimate **0-byte** The Event Base Layer is retained; `SaveRoot(Workspace)` / `touch-save-workspace` does not write USER S1 without a custom Event; `set-posx-c-prefab-default` — - USER S1 with a value = prefab default if `user_owned_s1`.
- **T:** T03, T09*(fragments)*; T06, T07–T08, T10 — **not** PASS | **Zav.:** 06, 09 | **Status:** PASS *(10A–10E scope)*

### 11 - Historical base, compaction, replay

- **Purpose:** **T16** (historical `Node::base` + new S); **T17** (Compact the journal through kickbacks and up to the first one `SaveRoot`).
- **Area (11A PASS):** op `compact-window-c` (`JournalRetentionPolicy.max_events=0`, `CompactJournal`, `SaveRoot` by instance WindowC); `prefab_compaction_roundtrip_matrix` — - delta S1 → full compaction (journal=0, base S1=27), cold load, rollback R1 `touch-save-workspace`, `replay-window-c` ×2; Generation/ObjId/base chain and width=480; WindowA/B without excess USER S1; const not in USER. **Not** delete orphaned event files; **not** production `Node`/Æther.
- **Area (11B.1):** regression to fix - R1 `CompactJournal` the S1-journal was folded, because. `CanCompactStoredState` I only checked the Event ObjId.
- **Area (11B.2 PASS):** `detail::CanCompactStoredObjectVersions` into `node.h`; `CompactJournalInto` — Case + Historical Base Testing **before** changes to journal/base; `EventFor` he uses the same helper. `apptraverse_prefab_old_exe_compaction_guard_matrix` — R1 is not compact (journal=1), R2 replay=27; R2 is full compact (11A) without regression. **Rule:** the journal cannot be folded if there is a persistent version above on Node or base `kCurrentVersion` current EXE.
- **T:** T16, T17* (fragments)* | **Zav.:** 10 | **Status:** IN_PROGRESS *(11A+11B.2 PASS; full T16/T17 - no)*

### C0 – Cleaning the architecture (up to new functionality)

- **Purpose:** clean up **before** **12R**; preserve the grounds **10E**, **11B.2**, journal/base, Æther serialization.
- **C0.1 - audit:** **PASS (doc, `b6dcdae`)** — - table in [PROGRESS §C0.1](./PROGRESS.md#c01--object-core-redundancy-audit) (KEEP/REMOVE/SIMPLIFY/DEFER).
- **C0.2 = minimum cleaning:** **PASS** — **C0.2.1** dead `ClonePlan` API; **C0.2.2** `BackingComparedStorageWriter::failed_`. Further deletions in C0.2 **not** planned (see paras. [PROGRESS §C0.2](./PROGRESS.md#c02--ordered-minimum-changes-pass)).
- **C0.3 - Verification of bases:** **PASS (doc)** — - table of invariants [PROGRESS §C0.3](./PROGRESS.md#c03verification-of-stored-machinery-pass); code **not** changed.
- **Retained without deletion (contract C0.3):** `EnsureObjectRegistration`; `force_materialize`; `ShouldSaveVersion`; guard **11B.2**; key `ObjId/ClassId/S`; Unknown newer S; historical base + journal; staff Æther; published ClassId/S0/S1 fixture Events.
- **PASS:** **C0.2** regression + **C0.3** verification | **Status:** **PASS**

### 12 - Systemic Origin

- **Purpose:** the origin of each cloned copy; **not** `PrefabPtr`; **without** changes to published S0 and **PrefabWindow/S1**; full-time **`BinaryArchive`**; Ordinary references to other objects, as they are now.
- **T:** T16 * (fragment) * | **Zav.:** 11, **C0 PASS** | **Status:** **TODO** *(12A doc - see below; code - 12R→12B)*

#### 12A – Document (executed, payload obsolete)

**Historical fact (`ed5eef9`):** persisted-layer **`ae::Obj` S1** (`ObjId / Obj::kClassId / 1`) and separate `SaveVersion` into `DomainGraph::Save` — **not** intercept `PrefabWindow::Save(V1)`.

**Outdated part 12A:** payload = naked **`ae::ObjId`**. **Not** is the final decision; **not** implemented in code.

#### 12R - clarification of origin (**PASS**; **12R.1** doc; **12R.2a–12R.3** code)

> **Replaced in P3.T3.O1:** service layer **Obj/S1** for origin, its hooks and patches (`origin-facet`, `obj-facet-factory`, `origin-facet-overload-set`) deleted; reference to origin — field **Obj/S0**. Sections 12R/12B below are history, not current format.

**Target contract (agreed plan):** persisted layer **`(instance ObjId, Obj::kClassId, S=1)`** fieldy **lazy object reference**; origin **not** Window/Node; **no** external registry; **no** `PrefabPtr` in production.

**12R PASS** — **12R.2b.2** (auto Save hook) + **12R.3** (final **`SaveRoot`/`LoadRoot`** roundtrip, lifetime-safe tests). **12B** — - next step.

#### 12R.2a is the basic Obj/S1 origin facet (**PASS**, code)

**Done:** CPM [`aether-objects-origin-facet.patch`](../../cmake/patches/aether-objects-origin-facet.patch) pin **`79283b6`**: `Obj::SetOriginId` / `origin_id()` / **`ShouldSaveOriginFacet(V1)`** / protected `Load|Save(V1)` + `friend DomainGraph`; **`Obj::CurrentVersion` remains v0**; **without** post-`Save<T>` hook **without** Obj factory.

**Versioning fix (same patch, `domain.h`):** `LoadVersion`/`SaveVersion` protected **`Obj` V1** through `(T==Obj && V==1)` — otherwise `HasAnyVersionedSave<Obj>` falsely false; **`ShouldSaveOriginFacet`** tested **separately** for **`T==Obj`**; full-time **`ShouldSaveVersion`** patch **`should-save-version`** remain **Derived** (**10E**, `PrefabWindow::ShouldSaveVersion`).

**Test:** `apptraverse_object_origin_facet_test` (`RamDomainStorage`, hand-held `SaveVersion`/`LoadVersion`).

**Not in scope 12R.2a:** automatic facet save, `LoadStoredLayers` factory, `object_origin.h`, **12B**.

#### 12R.3 is the final origin of roundtrip (**PASS**)

**Test:** **`apptraverse_object_origin_facet_test`** — Cold load only when alive **`Domain`** (`WithColdLoadV0/V1`); **`TestFinalOriginRoundtripV0/V1`**: two independent **`Domain`**, general **`RamDomainStorage`**, **`SaveRoot`/`LoadRoot`**, **P** not storage, not materialized, repeat **`SaveRoot`**, **`OriginFacetTargetV1Gated`** + **`ShouldSaveVersion`**.

**Not in scope:** **`object_origin.h`**, **12B**, Clone.

#### 12R.2b.2 — auto Save hook Obj/S1 (**PASS**)

**Patch:** [`aether-objects-origin-facet.patch`](../../cmake/patches/aether-objects-origin-facet.patch) (updated on pin **`79283b6`**):

- After a successful **`Save<T>`** ( **`LocalPersistent`**, most-derived **`T::kClassId`**, valid **`origin_id()`** ) → **`SaveVersion(V1, static_cast<Obj const&>(obj), obj_id)`**; the facet error makes its way.
- **`ShouldSaveOriginFacet(V1)`** → **`origin_.is_valid()`**; materialized origin not skip - — **`Obj::Save(V1)`** **`abort()`**.
- **`ShouldSaveVersion`** for Derived unchanged (unchanged (**10E**).

**Test:** **`apptraverse_object_origin_facet_test`** — - Auto facet on **`Save`**, Derived S0/S1 + Obj S1, no origin, cold load, repeat Save, manual facet roundtrip.

**Not in scope:** **`object_origin.h`**, wire **`ObjectPtrBase`**, **12B**.

#### 12R.2b.1 — Obj factory + cold LoadRoot (**PASS**)

**Patch:** [`aether-objects-obj-facet-factory.patch`](../../cmake/patches/aether-objects-obj-facet-factory.patch) (after origin-facet):

- **`Registry::RegisterClass`:** `relations[base]` for all `cls_id != base_id` (direct heirs **`Obj`** fall in **`relations[Obj]`** Correct order **`KnownStoredClasses`**).
- **`RegisterObjOriginFacetFactory(Registry&)`** from **`obj.cpp`:** factory **`Obj::kClassId`** — **`load`** → **`LoadVersion(V1, Obj&, id)`** (missing **V1** → OK); **`create`** → `{}`; **`save`** No-op. Registration at the first **`Registry::GetRegistry()`** (not static global, otherwise MSVC **Release** breaker **`MakePtr`** upon **`EnsureObjectRegistration`**).
- **`GetMostRelatedFactory`:** if the only stored class is — **`Obj`**, **`nullptr`** (Obj/S1-only not root).
- **`KnownStoredClasses`:** tie-break **`left < right`** controversially **`GenerationDistance`** (Release-safe sort).

**Test:** widened **`apptraverse_object_origin_facet_test`** — cold **`LoadRoot`**, Obj/S0 without S1, Derived+Obj S1, reject Obj-only.

**Not in scope:** auto Save hook, **`object_origin.h`**, wire **`ObjectPtrBase`**, **12B**.

#### 12R.1 - Technical inspection (PASS, doc-only)

**Slice Æther Objects:** pin **`79283b667cabf689da1059d618fe2a22abf51db4`** (+ existing AppTraverse CPM patches **not** changed.

**Selected reference type:** **`ae::ObjPtr<ae::Obj>`** on **`ObjFlags::kUnloadedByDefault | ObjFlags::kUnloaded`**, assign through **`ObjPtr<Obj>::Declare(CreateWith{domain}.with_id(P).with_flags(...))`** — **without** `cached_` / **without** `Load()` before Save.

| Invariant | Mechanism (pin + patches) | Limitation |
| --- | --- | --- |
| Wireless `SaveRoot(P)` | `ObjectPtrBase::Seri` write-up `ObjId`+`flags`; **`SaveRoot` only if `cached_`** (`obj_ptr_base.cpp`) | If you're from **materialized** (`cached_` set), Save **write down** subgraph **P** at USER-- — **discipline API**, It's not automatic prohibition |
| Cold load without a cold load `Load(P)` | `Deseri`: `LoadRoot` **only** if valid and **no** `kUnloadedByDefault` **and** **no** `kUnloaded` | Lazy after load facet **Obj/S1** persistence |
| Deep Save doesn't pull the P | `NodeVisitor<ObjPtr>` bypass **`cached()`** only (`obj_ptr.h`); unloaded → visitor skip | The serialization of the field goes through **Dnv → ObjPtr Seri**, Not through deep walk unloaded |
| Network / SharedNode | **`SharedPtr`/`ObjectLink`** — - the same wire as **`ObjPtr`** (`object_link.h`); **`LocalPtr`** into **NetworkShared** → empty wire | Origin — **Shared** semantics; **`LocalPtr` leave out** originate |
| Separate **Obj/S1** vs **PrefabWindow/S1** | `DomainGraph::Save<T>`: `version_iterator` trigger **`T::Save(V*)`** keyed **`T::kClassId`** (`domain.h`); **`PrefabWindow::Save(V1)`** → `…/PrefabWindow/1`; facet origin → **`SaveVersion(V1, static_cast<Obj const&>(obj), obj_id)`** on **`Obj::kClassId/1`** | **`Obj::Save(V1)` base** **not** circumnavigate **`Save<PrefabWindow>`** (Separate Derivative Class Method); **not** originate **`PrefabWindow` S1** |
| **`kCurrentVersion` Obj** | Stays **`Version<0>`**; **S0** application classes without changes | **Obj/1** — - optional facet as in **12A** |
| Load facet **Obj/1** | `LoadStoredLayers` → `FindClassFactory(class_id)` for each **`KnownStoredClasses`** (`domain.cpp` + patch **local-persistent-load**); **`KnownStoredClasses` filter out `!IsExisting`** | **Required** minimal **`RegisterClass(Obj::kClassId, …)`** on `Load` → **`LoadVersion<1>(static_cast<Obj&>(*obj), storage_id)`** (new patch fragment; **not** separate wire) |
| Unknown **Obj/1** disk | Patch **reject-unknown-stored-class**: **`Obj::kClassId`** **excluded** from fail-closed (`class_id != Obj::kClassId`) | Old EXE without **Load(V1)** still a risk to USER with **Obj/1** — scope **12B** / **22**, not blocker **12R.1** |

**ShouldSaveOriginFacet / ShouldSaveVersion:** patch **`should-save-version`** — **`ShouldSaveVersion`** for applied classes (**10E**); origin facet — **`Obj::ShouldSaveOriginFacet(V1)`** (`origin_.is_valid()`; loaded → **`Save(V1)`** **`abort()`**), separate from Derived hooks; auto hook - — **12R.2b.2**.

**Minimum change points (12R.2, CPM + Thin API only):**

1. **`obj.h` / `obj.cpp` (Æther patch):** field **`ObjPtr<Obj> origin_`**; **`Load`/`Save` `Version<1>`** via Dnv; **`ShouldSaveOriginFacet(V1)`**; accessors or friend **`object_origin.h`**.
2. **`domain.h` (patch, next to ShouldSaveVersion):** successful **`Save<T>`**, if `T` inherit **`Obj`**, **`SaveVersion(V1, static_cast<Obj const&>(obj), obj_id)`** (separate file **`Obj::kClassId/1`**).
3. **`registry` / `LoadStoredLayers` (patch):** register **`Obj::kClassId`** factory **Load** = single-facet **`LoadVersion<1>`** on **`Obj&`** subobject ( **Create/Save** Factory can be no-op/unused for facet-only.
4. **AppTraverse `object_origin.h`:** set/get origin **`Declare` + flags**; **prohibition** document/API: do not call **`Load()`** originate before **`SaveRoot(instance)`**.
5. **No change to wire:** **`ObjectPtrBase`**, **`BinaryArchive`**, New managers/registries.

**Blockers:** **no** contradictions "impossible on the staff wire"; **eat** **operational** risk **`cached_` → SaveRoot(P)** and **bindingness** Obj factory for loading **Obj/1** (Minimum patch, not new format)

**Rejected for origin:** naked **`ObjId`** (12A draft); **`LocalPtr`** (network); **`PrefabPtr`**; materialized **`ObjPtr`** no lazy flags.

#### 12B — origin roundtrip (**PASS**)

The first new code after **C0**/**12R** (not universal Clone): **P(const) → A(dynamic)**, `origin(A)→P`; the new ObjId y **A**; Save/Load; Origin without Load **P**; body **P** not at USER.

**Decision (12B):** separate **`object_origin.h`** **not** added - enough for roundtrip **`ae::Obj::SetOriginId` / `origin_id()`** auto **`Obj/S1`** from **12R.2b.2**.

#### 12B.1 — P(const) → A(dynamic) overlay roundtrip (**PASS**)

**Test:** `TestConstPrefabDynamicInstanceRoundtrip` into **`apptraverse_object_origin_facet_test`**: **P** into **BACKING**; **`OverlayDomainStorage`** + **`supply_constant_ids={P}`**; **A** with the new ObjId, fields like fixture prep (without Clone), **`SetOriginId(P)`**, **`SaveRoot(A)`** → **Derived S0** + **Obj/S1** in USER (without **Derived/S1**); cold **`LoadRoot(A)`** materialize **P**; repeat **`SaveRoot(A)`** on **new** **`DomainGraph`** after loading; **P** not in USER, **BACKING** unchanged.

#### 12B.2 — disk/process cold roundtrip (**PASS**)

**Test:** same **`apptraverse_object_origin_facet_test`** (`OriginFacetTargetV1`, **P=81001**, **A=81002**, value **150**, tag **251**), regimes **`--write <state-root>`** / **`--read <state-root>`** into **two separate processes** (`apptraverse_object_origin_disk_roundtrip_test` + `object_origin_disk_roundtrip_run.cmake`).

**Process 1 (`--write`):** **`DirectoryDomainStorage`** **`backing/`** + **`user/`**; **`SaveRoot(P)`** bACKING; **`OverlayDomainStorage(USER, BACKING, {P})`**; **`SaveRoot(A)`** on **`SetOriginId(P)`** without **`LoadRoot(P)`**. **Process 2 (`--read`):** cold overlay → **`LoadRoot(A)`** → repeat **`SaveRoot(A)`**.

**Disc:** BACKING **P** — **Derived/S0**, **Derived/S1**, staffed **Obj/S0**, no **Obj/S1**; USER **A** — **Derived/S0**, **Derived/S1**, **Obj/S0**, **Obj/S1**; USER **P** — - empty; BACKING **P** byte-for-byte is unchanged after repeat save in Process 2.

**CMake:** `apptraverse_directory_domain_storage_test` and `apptraverse_overlay_domain_storage_test` drawn out **`APPTRAVERSE_BUILD_EXAMPLES`** (Storage regression is available at **`APPTRAVERSE_BUILD_EXAMPLES=OFF`**).

#### 12A - Help (layer and rejected alternatives)

**Why not other options (briefly):**

| Rejected | Reason |
| --- | --- |
| `PrefabPtr<T>` / field in Window | origin is not applied; not for any `ae::Obj`. |
| Parallel Registry / Map Case → Origin | outside of regular serialization. |
| `PrefabWindow` S2/New S Application Class | mix origin with posx S1; other `ClassId`; breaks the semantics of fixture S1. |
| Intermediate `AppTraverseObj` only under Node | does not cover `ae::Obj`uniformly; superfluous `ClassId` on every type. |
| Expansion of existing **S0** application-class | infringes not to change the published S0. |

**Why is it separate `Obj::kClassId/1`:** `DomainGraph::Save<T>` for `PrefabWindow` merely **`PrefabWindow::kClassId`** version; facet origin - — **separate** `SaveVersion` for **`Obj::kClassId/1`** (see para. **12R**).

**Layer compatibility (target):** S0 of the applied classes and **PrefabWindow/S1** unchanged; **Obj/S1** — - only at a given origin; wire origin - — **lazy reference**, not materialize **P** at USER (**12R**).

### 13 — Universal Clone (**IN_PROGRESS**)

- **Purpose:** **P→A→B→C**; Clone const and dynamic; overall sustainable **origin=P** on each new copy; remap, aliases, cycles, const referents; lazy; Clone copies **current canonical** source state (including unsaved in-memory changes); **without** Window-only fixture API.
- **Zav.:** **12B PASS** | **T:** T03, T09 * (fragments)* | **Don't mix** on **14** (auto-evolution **S** / historical base).

#### 13.1 — Native Clone audit and implementation contract

Doc-only audit on pin **`79283b667cabf689da1059d618fe2a22abf51db4`** with applied CPM patches (**origin facet**, **Obj facet factory**, **domain registered objects**, AppTraverse code **not** changed.

##### Verified facts

| The Domain | Fact | Where |
| --- | --- | --- |
| **`ObjPtr<T>::Clone`** | Calling **`DomainGraph::LoadCopy<T>(id(), obj_id)`**; new **`ObjPtr`** on **`ObjId::GenerateUnique()`** (or caller-supplied id); removes **`kUnloaded`** cloned | `obj_ptr.h` (`Clone` / `Clone(ObjId)`) |
| **`LoadCopyImpl`** | **`ConstructObj` + `LoadStoredLayers(ptr, ref_id)`** — - Reading **persisted** layers **`ref_id`**, **not** body **`domain->Find(ref_id)`** | `domain.cpp` |
| **`LoadRoot` / `SaveRoot`** | **`LoadRoot`**: factory + **`LoadStoredLayers`**; **`SaveRoot`**: **`factory->save`** (versions bypass + auto **`Obj/S1`** at origin - patch **origin-facet**) | `domain.cpp`, `domain.h` |
| **`Obj::SetOriginId` / `origin_id()`** | Lazy **`ObjPtr<Obj>`** + **`Obj/S1`**; **`Save(V1)`** abort **`origin_.is_loaded()`** | `obj.h`, `obj.cpp`, patch |
| **`ObjectPtrBase` wire** | **`Seri`**: id + flags + optional embedded **`SaveRoot(cached)`**; **`Deseri`**: id + flags, lazy load by flags | `obj_ptr_base.cpp` |
| **AppTraverse scratch save** | **`SaveObjectGraphToScratch`**: **`Find` + `factory->save`** → **`RamDomainStorage`** (Living Count, **`LocalPersistent`**) | `object_serialization.cpp` |
| **Fixture «Clone»** | **`CloneWorkspaceFromPrefabs`** — **hand-held** graph assembly **`PrefabPtr`**; **`CreateToolWindowInstanceFromBacking`** — - manual copying of fields; **no** challenge **`ObjPtr::Clone`** repository | `prefab_release_model.cpp`, `prefab_ptr.h` |
| **Origin roundtrip** | **12B**: **`SetOriginId(P)`** + **`SaveRoot`**, without **`LoadRoot(P)`**; does not prove universal Clone | `object_origin_facet_test.cpp` |

##### Clone contract (target properties **P→A→B→C**)

1. Every clone gets **new ObjId** (except const **P** and external boundary id).
2. Copyed **current canonical** state of source, **including** in-memory changes **without** preliminary **`SaveRoot`** uSER/BACKING.
3. Woo **A**, **B**, **C** steady **`origin_id() == P`** (const prefab / supply constant).
4. **`Clone(B)` from** don't change origin to **A**; **B** and **C** continue to point out **P**.
5. Source **not** it changes.
6. Const **P** stays **BACKING**; body **P** **not** recorded **USER**.
7. References **external** const-objects (boundary) are preserved **baseline**.
8. References **inside** cloned closure **remap** for new copies.
9. **Aliases**, **cycles**, **lazy** Refs retain semantics (one new id to an old id in closure).
10. The result is over **`SaveRoot` → cold `LoadRoot`** (how **12B**).
11. Staff only **`ObjPtr`**, **`DomainGraph`**, **`BinaryArchive`**, persisted **`Obj/S1`** — **without** manual origin tables, production **`PrefabPtr`**, a separate serializer.
12. **Dynamic source without stable P:** **slip-up** — **OPEN** policy details (see below); **not** Silent fallback on source ObjId as "origin."

##### Dynamic source without sustainable **P** (separately)

If the source is a dynamic instance **without** valid **`origin_id()`** caller **not** handed over the const **`stable_origin P`**: **abandonment** (**`MissingStableOrigin`** / analogue). **Not** use the ObjId source as origin. **OPEN:** whether a clone of such a source is allowed **only** plainly **`CloneOptions::stable_origin`** caller (const id from overlay boundary) — **yes**; without that -- — **fail**.

##### Gap analysis: `ObjPtr<T>::Clone` vs contract

| # | Contract property | Current behaviour **`ObjPtr::Clone`** | Function/file | Status | Minimum change for **13** |
| --- | --- | --- | --- | --- | --- |
| 1 | New ObjId | **Yes** — **`GenerateUnique()`** argument | `obj_ptr.h` | Implemented | Reuse allocator in the AppTraverse clone API |
| 2 | Canonical in-memory state | **No** — only **`LoadStoredLayers(..., ref_id)`** storage | `domain.cpp` **`LoadCopyImpl`** | **Missing** | **Not** expand **`LoadCopy`**; snapshot through **`SaveObjectGraphToScratch`** (**13.2+**) |
| 3 | **`origin == P`** chained | **Partly** — - if the source has **`Obj/S1`** in storage, facet will be loaded onto a clone; const **P** without **`Obj/S1`** → **no** clone | `LoadCopyImpl`, **12R** facet | **Unproven** for **P→A** | After materialize: **`SetOriginId(P)`** + **`SaveRoot`** (how **12B**) |
| 4 | **B** from **A**, The origin remains **P** | Copy **`Obj/S1`** source **A** → lazy ref **P** (if there's a layer) | `LoadCopyImpl` | **Unproven** E2E | Test **13.5**; with scratch-clone, the obvious **`SetOriginId(P)`** everyroot |
| 5 | Source doesn't change | **Yes** — Read-only load from storage | `LoadCopyImpl` | Implemented | — |
| 6 | **P** non-USER | **No** — **`LoadCopy`** does not know overlay/boundary; may materialize const of the body | — | **Missing** | **`CloneBoundary`** + Persistent closure only in USER (**13.2+**) |
| 7 | External const refs | **No** — - invested **`ObjPtr`** layers are deserialized with **the same ObjId**; remapping **missing** | `ObjectPtrBase` **`Deseri`**, `LoadVersion` | **Missing** | Remap-pass on scratch buffers (**13.3+**) |
| 8 | Internal refs remap | **No** — duplicate subgraph shares **old** ids | wire **`ObjPtr`** | **Missing** | Remap closure **I** (**13.3+**) |
| 9 | Aliases / cycles | **No** separate logic; load/save **cycle_detector** single-sided | `DomainGraph::Save`/`Load` | **Unproven** clone | One **old→new** map (**13.4**) |
| 10 | Lazy semantics | Clone receives flags from **`Clone()`** (clears **`kUnloaded`**); nested lazy - as in wire source storage, **not** live object | `obj_ptr.h`, `obj_ptr_base.cpp` | **Partly** | Scratch save with live domain + do not load **P** (**13.4**) |
| 11 | **`SaveRoot` → cold `LoadRoot`** | **Untested** for **`Clone`** (in repo **0** call sites) | — | **Unproven** | CTest **13.2** / **13.6** |
| 12 | No **`PrefabPtr`/manual tables** | **`Clone`** don't **`PrefabPtr`**; fixtures - outside scope | tests | N/A (fixtures) | Library **`object_clone.*`**, Not fixture graph builder |

**Conclusion:** name **`Clone`** at **`ObjPtr`** — **storage duplicate** **`ref_id → copy_id`**, **not** versatile Clone **13**. Change **`ObjPtr::Clone`** æther **not** required **13**; enough **leave out** it as an API and enter AppTraverse **canonical scratch clone** on **`DomainGraph` + scratch + remap**.

##### Why not `DomainGraph::LoadCopy` base **13**

**`LoadCopyImpl`** read out **`domain->Find(ref_id)`**; unsaved source fields **lose**. After **`SaveRoot`** + mutate without saving **`Clone`** return **obsolete** Persistent snapshot. Proof of Equivalenz in-memory  ⁇ **`LoadCopy`** **no**.

The standard path of canonical snapshot: **`SaveObjectGraphToScratch`** (`object_serialization.cpp`) — **`factory->save`** on **`DomainGraph`** (**`LocalPersistent`**), the same bypass **`SaveRoot`**, including auto **`Obj/S1`** (**12R** patch).

##### Minimum proposed API(s (**13.2+**)

```cpp
// include/apptraverse/object_clone.h (new; not object_origin.h)
struct CloneOptions {
  ae::ObjId stable_origin;           // required P for P→A→B→C
  std::set<ae::ObjId> boundary_ids;  // const / supply_constant_ids ∪ {P}
};
// Returns new root id or error (MissingStableOrigin, …)
Result<ae::ObjId> CloneCanonicalRoot(
    ae::Domain& source, ae::Obj& source_root, ae::Domain& target,
    CloneOptions const& options);
```

**13.2** can implement **degenerate** case: closure **I** = `{source_root}` only, **without** remap pass No **`ObjPtr`**- ribs), **`boundary_ids = {P}`**, overlay USER persist + cold load.

##### Limits of responsibility

| Component | Liability |
| --- | --- |
| **`ObjPtr<T>`** | Live links, lazy load, **legacy** storage **`Clone`** — **not** extend **13** |
| **`DomainGraph`** | **`Save`/`Load`/`SaveRoot`/`LoadRoot`**, **`cycle_detector`**, **`Obj/S1`** hook (patch) — **use**, do not duplicate |
| **`Obj`** | **`SetOriginId` / `origin_id()`**, facet **S1** — Origin on a clone after materialize |
| **AppTraverse `object_clone`** | Snapshot, closure, remap, boundary, orchestration **`LoadRoot`/`SaveRoot`**, policy errors |

**`graph_walk.h` / live walk:** uI/presentation only; closure Clone = **Save-walk** (**scratch** **`CollectLiveReachableObjects`**.

##### The algorithm **Canonical scratch clone** (selected for **13.2+**)

Unified serialization of Æther; **second** ad-hoc field system **not** it's being created.

1. **Entrance:** **`Domain&` source**, **`Obj&` source_root**, **`CloneOptions`**: **`stable_origin P`**, **`CloneBoundary boundary_ids`**, **`IdAllocator`**, target **`Domain&` target** (same or new **`IDomainStorage`**).
2. **Origin-policy check:** if the source is dynamic and the policy requires **P**, but **`P`** invalid / not const-stable **fail** (P.10).
3. **Snapshot (in-memory):** **`RamDomainStorage scratch`**, **`SaveObjectGraphToScratch(source_root, scratch, LocalPersistent)`**.
4. **Closure **I**:** objects with non-zero layers in **`scratch.state`**, which are included in the copied subgraph. **The root of Clone is always in **I****, even if his **ObjId** ∈ **`boundary_ids`** (typically **P→A**: copied **P**, **P** stays const at Bucking). **`boundary_ids`** exclude **external** referents **I**, **not** objects only in links without their own layers in scratch **not** knot **I** (**13.3+** remap). **13.2:** **I** = `{source_root}` the only one; otherwise **`UnsupportedGraph`**.
5. **Remap:** for each **`id ∈ I`** highlight **`new_id = allocator()`**, **`remap[id]=new_id`**. Id ∉ **I** (const/external) → **identity** in remap.
6. **Rewrite scratch under the new id:** for each object **`id ∈ I`**: (a) transfer the map **`scratch.state[id]` → `scratch.state[remap[id]]`**; (b) in each layer of the buffer **remap ObjId references** (staffed **`BinaryArchive`** / domain buffer visitor - implementation detail **13.3**). Aliases: one **`new_id`**. Cycles: no special case.
7. **Materialize in target `Domain`:** temporary **`Domain scratch_domain(scratch)`** **or** inject layers into storage target; **`DomainGraph load_graph(&target_domain)`**; for each **`new_root_id`** (image **`source_root`**) **`LoadRoot(new_root_id)`** — - order: topologically according to dependencies (as with ordinary load graph). **Lazy:** call off **`LoadRoot`** for **P** / boundary.
8. **Origin on the clone:** **`clone_root.SetOriginId(P)`** (lazy **`ObjPtr`**, without **`origin_.Load()`** before save, like **12R**).
9. **Persist:** **new** **`DomainGraph save_graph(&target_domain)`** (Avoid saving-no-op on the same graph after load **12B**); **`SaveRoot(clone_root, new_root_id)`** uSER storage.

**Const/dynamic split:** **`CloneBoundary`** = union(caller const set, overlay **`supply_constant_ids`**, stable **P** for origin **I** cloned nodes are closed (root **always**); const **P** how **origin** is not duplicated in USER (**12B**), but **P→A** copy **body** into **A** under the new id.

**P→A→B→C:** **`Clone(A)→B`**, **`Clone(B)→C`**; **`P`** the same thing; **`origin_id`** on **B** and **C** = **P** (not **A**).

#### Breaking down implementation

| Phase | Scope | The PASS Criterion |
| --- | --- | --- |
| **13.1** | Audit + contract (this section) | Doc-only (audit) |
| **13.2** | One object, no **`ObjPtr`**-River (**PASS**) | **`CloneCanonicalRoot`** + **`apptraverse_object_clone_test`**: memory **1601/252** vs disk **150/251**; USER **A** + origin **P**; cold **`LoadRoot`** |
| **13.3** | Graph + **remap** | Two+ objects, internal refs remapped; const ref unchanged |
| **13.4** | Aliases, cycles, lazy | Shared **`ObjPtr`**, cycle A ⁇ B, lazy ref without load const |
| **13.5** | Dynamic + **P→A→B→C** | Origin chain; **MissingStableOrigin** absent **P** |
| **13.6** | Disk / process matrix | How **12B.2**: subprocess, BACKING **P**, USER's just clones |

**OPEN (fixed):** A dynamic source without a sustainable **P** → **mistake**, not silent fallback.

**Files (plan):** `include/apptraverse/object_clone.h` (+ `.cpp`); stage tests/fixtures **13.2–13.6**; **without** changes in the Æther wire / **ObjectPtrBase** into **13.1**.

### 14 - Automatic evolution of S and history

- **Purpose:** new **S** only **origin**, If there is no USER-override, the historical base expands **separately**; old **S0** not replaced; replay/compaction + guard **11B.2**; basic **T16/T17**.
- **T:** T16, T17 | **Zav.:** 13 | **Status:** TODO

### 15 - Unified Release R/E/B/S

- **Purpose:** self-sufficient embedded EXE; first run with empty USER; const deltas; active-release; binary package and full EXE equivalence; **T11–T15**.
- **T:** T11–T15 | **Zav.:** 14 | **Status:** TODO

### 16 – Complete R0–R5 → R0 → R5

- **Purpose:** **R3** logic-only, **R4** constants, **R5** new dynamic **S2**; rollbacks and changes after rollbacks; retaining USER/lazy/history; **T01–T18** in the prototype scope.
- **T:** T01–T10, T15, T18*(fragments)* | **Zav.:** 15 | **Status:** TODO

### 17 — Application / UI integration

- **Purpose:** common runtime; UI mirror; platform presenters; second independent consumer; **not** duplicate the existing integration framework in the application branch.
- **T:** — | **Zav.:** 16 | **Status:** TODO* (partially parallel - see coordination)*

### 18 - Optional resources and cache

- **Purpose:** EN embedded; languages on demand; canonical packages; removable cache; optional per-layer LZMA.
- **T:** — | **Zav.:** 17 | **Status:** TODO

### 19 — Æther updates

- **Purpose:** simple **ArtifactSource**; regular serialized control messages; streaming files; **FileSource** / **ÆtherSource**; basic resume through `.partial`; end-to-end activation; **without** production recovery/security.
- **T:** T12-T14* (extension)* | **Zav.:** 15, 18 | **Status:** TODO

### 20 — SharedNode

- **Purpose:** optional replication; snapshot, Events, ACK; new objects + origin; **without** large file/media payload in the journal.
- **T:** — | **Zav.:** 13, 17 | **Status:** TODO

### 21 — Plugins

- **Purpose:** desktop DLL/SO; independent versions and USER; compatible load/restart; save plugin state; other platforms incrementally.
- **T:** — | **Zav.:** 17, 19 | **Status:** TODO

### 22 - Production-hardening - separately, after a functional prototype

- **Future phase only:** signatures, hashes, recovery, atomic update, crash/power-loss, limits, defensive parsing, malformed/incompatible files, complex downgrade policies, plugin ABI/security/sandbox, additional race/corner cases.
- **Not** dependency **12–21**, except as necessary for correct object semantics.
- **T:** — | **Zav.:** 21 | **Status:** TODO

---

## Unified Integration (Historical Coordination)

| Branch | Role now |
| --- | --- |
| **`integration/unified-application`** | **The only one working** branch: Object Core + Windows Application + SharedNode restore + combined CMake / tests. |
| **`integration/serialization-surfaces`** | **Historic baseline** Object Core (origin, Clone slice **13.2**, headless **R0–R5**, **T01–T18** fixtures). |
| **`integration/application-versioning`** | **Historic baseline** application framework (**I0**, **9A–9C**, `WinApplicationHost`, runtime distill WindowCatalog). |

**Merge:** **`4848402`**. **U1** (`8835d26`) — catalog model test; **U2** — manual **`win32_window_catalog_demo`**.

**Rules (on unified):** **not** duplicating implementations; **not** carry over **`PrefabPtr`** in production; full integration of R/E/B/S into EXE (**9D–9H**, **14–16**) — **not yet completed**; Origin/Clone/S in production apps **U6** and regressions. **U4–U5** — - audit and spot cleaning, **without** a new application architecture.

---

## Checkpoints A-F (v0.3)

| Period | Iterations | Dependencies | PASS (Functional E2E) criteria) |
| --- | --- | --- | --- |
| **A. Object Core** | **C0**, **12R–14** | 11 | Origin (lazy ref), Clone, S/history/replay/compaction guard on **library** API. |
| **B. Local App** | 15–16 | A | Embedded startup, USER, full **R0–R5** on one USER; UI is optional on this step. |
| **C. Resource App** | 18 | B | Optional Components, Locale, and Cache: A boot/switch scenario. |
| **D. Updatable App** | 19 | B, 15 | Receiving and applying a compatible delivery (file/Æther), without hardening. |
| **E. Shared App** | 20 | A, 17 | SharedNode replication of a subgraph with Clone/origin. |
| **F. Extensible App** | 21 | 17, 19 | Plugin load/save/reconnect on one platform; other platforms are incremental. |

**PASS** control point = working end-to-end stage scenario, **not** classes, stubs, or isolated unit tests.

---

## Mandatory cleaning step (historical note **C0**)

Regulatory procedure for cleaning - — **[C0](#c0--cleaning-the-architecture-up-to-new-functionality)** (**C0.1** audit **C0.2** → **C0.3**). Below is the early checklist (01D); does not duplicate the table **C0.1**.

Check and **post-analysis** remove doubles, not "Ensure" blindly:

| The Domain | Question |
| --- | --- |
| `EnsureObjectRegistration` analogue | Registration is needed (real drop without it); doubles at demo/test levels are unnecessary? |
| Runtime distillation → USER | Initial dynamic files in USER vs. EXE + lazy only |
| Parallel Load Tracks | Checkpoint vs Directory vs overlay vs embedded |
| Wrappers/managers | Does it carry a hidden fallback |
| Fallback/quiet no-op | Masking a violation of invariants |
| Double version/config | R vs S vs EXE revision |
| Temporary Fixtures bypasses | `force_materialize`, Post-compact save – production or contract only? |
| Unified concept of Release R | Now: EXE revision in tests, packages, embedded - not R |

**Rule:** `EnsureObjectRegistration` removal only with a test proving the equivalent.

Do not create compatibility with old experimental development formats without requiring a new scheme.

---

## Completion criteria

**Functional prototype (iterations 01–11, C0, 12–21; control points A–F):**

- **T01–T18** PASS in Debug/Release on the agreed CI-subset **prototype-supported scenario** (full lifecycle **T07–T08**, **T09–T10**, **T16–T17** — through **14** and **16**, not through hardening.
- Documented release config; one method of selecting R; USER - user dynamics; constants from `state/R` or EXE.
- Recoil and re-update without loss of S and without ghost replay; compact guard **11B.2** save.

**Production-hardening (iteration 22)** — - a separate conclusion, **not** blocks the announcement of a functional prototype.

Iterations **01–11** recorded in fact; **12–21** — - target roadmap v0.3 on the basis **`66515d8`**.
