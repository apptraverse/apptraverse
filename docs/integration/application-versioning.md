# Application Framework + Versioning integration

**Working branch:** **`integration/unified-application`**.

**Active plan (only):** [docs/versioning/PLAN.md §P0–P6](../versioning/PLAN.md#active-multiplatform-windowcatalog-plan-p0p6). **Architectural canon:** [AppTraverse_Architecture.md](../architecture/AppTraverse_Architecture.md) (cut-off **`8c863bc`**). **Progress:** [PROGRESS.md](../versioning/PROGRESS.md).

**Target (2026-10-28):** first library application template and controls on **backend** (Windows, Linux, macOS, Android, iOS/iPadOS, Web, Headless), then WindowCatalog as a thin consumer on all seven, then administration. Independent MinimalApp checks the library's lack of directory dependency. **NEXT P3.T1** — - playable Æther/WASM patch; then P3.T2/T3 → P4.C → A1. The former Web initial-render PASS does not equal template readiness.

---

## Historic merge (baseline)

| Event | SHA / notes |
| --- | --- |
| Merge serialization-surfaces + application-versioning | **`4848402`** |
| **U1** catalog model test | **`8835d26`** |
| **U2** manual Windows catalog | **manual PASS** (Add/Open/Delete, EN/RU, geometry, restart) |
| **U3** doc sync | doc-only |
| **U4** architecture audit | [unified-architecture-audit.md](./unified-architecture-audit.md) (cut-off `53245f0`; recommendations U5.2+ **not** queue) |
| **U5.1** shutdown-save exit code | **`8c863bc`** |

**U5.2–U6**, **9D–9H** sequencing **stripped** (2026-10-27, **P0**). The meaning is transposed into **P1–P6** (see PLAN).

**I0** ledger **9A–9C** fixtures – historical inventory; **SharedNode** in I0 "Deferred" **cancelled** → **complete removal** into **P1.1**.

---

## Target runtime chain (contract)

```text
Build-time distilled graph
          ↓
EmbeddedDistilledGraph / Directory bootstrap (transitional)
          ↓
DirectoryDomainStorage (+ checkpoint sidecar) ← Transitional implementation (non-target contract)
          ↓
Model Domain
          ↓
ApplicationModelRuntime
          ↓
ApplicationUiSession (UI mirror)
          ↓
Platform presenters / host
```

**The target chain of persistence:** embedded **BACKING** + **USER** (see PLAN **P2**). Current **DirectoryDomainStorage + checkpoint sidecar** — Transition path WindowCatalog on Windows; compatibility of old profiles after changing the format **EventRecord** (P1.1) is not promised to be used for development **new** state-dir.

Checkpoint/template details - — **P2** pLAN; do not duplicate the canon here.

---

## Related documents

- WindowCatalog demo: [window_catalog_demo.md](../window_catalog_demo.md)
- Build notes: [window_catalog_build.md](../window_catalog_build.md)
- I0 inventory: [I0_cleanup_ledger.md](./I0_cleanup_ledger.md) (History; see note P0 in cap)
