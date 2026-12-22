# Shared Editor – Checking 30 Canon Rules

On December 9, 2026, GPT-6 Astra ultra tested the source code without writing to a working tree `examples/shared_editor`, changes to UpdateLab, CLI, email service and release bar — `2e85cb93`, the last audited audit - — `a8d419db` with local edits at 22:48 UTC, this table captures the original cut and saves the detected notes, and subsequent corrections and checks are accounted for separately.

| Rule | Result on verified code |
| --- | --- |
| 1. The complete graph | Mandatory window connections create `BuildUiBacking`. There is a gap in the invitation transfer from the session to the UI. |
| Mistake at the border | Errors of most mandatory objects are detected at the site of creation `SetWindowSubclass` Windows adapters left the result unchecked. |
| Initial values | The locale and selected release values were set by C++ initializers instead of explicit assignments in the delivery builder. |
| 4. Life cycle conditions | The session distinguishes between readiness, presence in the room, entry and boot status. The shutdown and unavailability of the device have their own handlers. |
| 5. Author of the amendments | Entering goes through proxy and event, the submission gets published, and separate verification requires that the invitation be handed over to the owner. |
| 6. Presenters | Measurement and rendering of carriages belong to adapters, and we found the binding of the creation of an invitation on Apple to a hidden password field. |
| 7.General template | `editor_ui_session.cpp` it uses ApplicationModelRuntime, ApplicationUiSession and RunClientLocalApplicationModelSession. |
| 8. Registration | Ensure functions are called at entry points and repeatedly at multiple builders. |
| 9.Usual Debug | For the self-editor, cold recovery is ordered. The original WindowCatalog mode is maintained. |
| 10. Delivery and Release | UI builders are limited to the producer configuration. The absence of the manufacturer's code in the final Release binary requires analysis of the link map. |
| 11. RAM storage | The model, USER/LOCAL/BACKING, downloads and mail queues use the regular RamDomainStorage with individual owners. |
| 12 The boundary of the record | On the Web, a MEMFS entry could have ended earlier than IndexedDB, although the previous code already allowed ACK. There was no hidden/pagehide route for UI LOCAL. |
| 13: Native serialization | Documents, events, transfers, queues and downloads are used by native serializers; the invitation requires a separate transfer to the owner, with the exception of the secret from the dump. |
| 14.Possession | Sessions own domains and roots, the UI session owns a mirror. Link release precedes domain destruction. |
| 15 Domains and Clone | The prefab uses the CloneCanonicalRoot and the constant identifiers of the source objects. The complete library matrix of clones outside this run. |
| Constants of delivery | Localizations, images, and output descriptions have domain metadata. View changes materialize separately. |
| 17. Lazy loading | In-house object references are used. The verified script covers one open window and one document. |
| 18. History | Service Node folds events, SharedSync takes delivery obligations into account. Undo/Redo addresses user edits by ID. |
| 19.Closure and removal | Closing ends the session, unloading the presenter frees up native resources and preserves the identity of the document. |
| 20. Active language | The UI receives the selected localization, and in the special document and password controls, English accessibility names were found that bypassed published translations. |
| 21. Geometry | The common solver computes rectangles. In the Apple branch, we found a gap in the live events of the environment and the actual geometry of the client in LOCAL. |
| 22 Same model without a GUI | CLI and tests work with Document and EditorSession. Synchronization and verification of native input have separate evidence. |
| Scheme S0 | S1 transitions and profile saving are directly ordered for a new example. |
| Mistakes and asserts | In the validated code, side actions are performed independently of the assert. Delivery repetition and rollback are directly included in the task. |
| 25 Components used | Document, authorization, selection, and image components are available from the Editor’s Graph. |
| Technical policy | For the new editor_access and editor_google, there was an exception flag. Editor_access had two clear throws. |
| Assembly 27 | The audit was read-only, and the assemblies and scripts were counted separately. |
| 28.The boundary of expansion | Network, update, transfer, constant replica and diagnostics are directly ordered. In the verified slice, the R2 logo was read from PNG, and the preparation of Bitmap during installation still required implementation. |
| Area of evidence | Real Entry and Undo/Redo were validated on four platforms, and Apple's cloud registration and audits at the time of the cut had separate open results. |
| 30 Publication | The auditor left the work tree unchanged, and the owner's permission is valid to integrate the work verified into the main. |

Receiving independently reproduces the problem of paragraph 12. Once entered, Undo and Redo in Chromium present navigation through `about:blank` and when you open the same profile, you see the same text, and a simple Web typing test doesn't cover that. [Scenarios and methodology](../shared_editor.md)

### Re-checking saving in the browser

On audition `cace4606` completion of the replica record in IndexedDB is included in the confirmation condition of the operation `pagehide` in real Chrome, the test downloaded the USER from Windows, opened the string with the character  ⁇ , entered the character, executed Undo and Redo, moved to `about:blank` and the editor opened it again in the same profile, and after it was re-run, the editor showed the final text, and this run confirmed that it had fixed the local editing loss when it was navigating, and it was not part of this scenario to crash the browser process in an unfinished transaction.

### Re-audit of 394b43dc

The GPT-6 Astra ultra rechecked all 30 rules from the source code of this revision. The auditor was reading-only. The on-device checks and individual acceptance restrictions are listed in the editor's methodology.

| Rules | Results of the re-check |
| --- | --- |
| 1, 4–7 | The transmission of invitations, the different states of readiness, the model as the author of the changes, the duties of the presenters and the use of the general session are coordinated with the canon. |
| 2, 3, 8 | Two Windows controls had an untested SetWindowSubclass result. The root model clearly set the language and issue. Check the explicit assignment of the registration parent and the event fields generated. Repeated type-registration calls were saved. |
| 9–12 | Recovery in the editor is allowed by task. Eliminating the graph assembly functions from the final Release was not checked. The states are stored in normal RAM storage. The Web waits for the completion of the IndexedDB record and processes the pagehide. |
| 13–19 | The native graph format and domain ownership are preserved. A separate program from the old S0 schema and the S1 test check the clone source, inheritance, user changes, and version returns. Collecting inputs for diagnosis is separated from replication history. Closing the window preserves the identity of the document. |
| 20–23 | Fixed the transfer of localized document names and passwords. Apple has source routes for placement events, this revision was still validated. Headless uses the same model. S1 is allowed for this example. |
| 24–26 | After the error was sent, the dump persisted, but the next attempt depended on the new UI event. Google was available through the service and CLI, the button in the GUI still required implementation, the new units of the service broadcast eliminated a separate exception setting, the historical setting of the main service is saved. |
| 27–30 | The auditor didn't run the assemblies and didn't change anything. Two service interface defects were found. The average document participant was not authorized to wake the co-author. The download client used the original parent UID with an explicitly specified friend of the editor's parent. These findings require separate corrections and checks. The publication is validated regardless of the platform results. |

In this revision, the real Chrome navigation confirmed the cold recovery of the edit, and the UI layer failure test replicated the truncated post processing, which is what characterizes the decoding of the publication, and neither this scenario nor the push modular checks confirm the live delivery of the notification by the provider.

## Re-check December 10, 00:46–00:48 UTC

GPT-6 Astra ultra tested `cca447799375` with the current local changes of the editor, the audit was conducted only on the source `b2d412d5` it contains CLI and push protocol, and the following conclusions relate to the code studied.

| Rules | What is confirmed and what remains open |
| --- | --- |
| 1–3 | Mandatory links are typed. Both special Windows controls check the subclass installation. Rule 3 remains dependent on the initial values of the fields when creating UI Events `set_label`. |
| 4–7 | Graph readiness, login, and document membership vary: GUI commands go through a model, closed data is transmitted over a separate runtime channel, platform presenters use a common layout. Autonomous push CLI build uses the same service clients. |
| 8–10 | Repeated log-in calls remain at several points. Recovery of the editor in Debug is allowed by task. The absence of a distillation code in the final Release on the link card was not checked. |
| 11–14 | Graphs use separate, conventional RAM storage, the Web takes persistence into account when a page closes, recovery after a crash in the middle of a transaction, and a similar path on Apple require execution. Model and Events use native serialization. Workflow and storage lifetimes are tied to a session. |
| 15–19 | For the prefab studied, the original ID, cloning, and USER boundary are retained. The S0→S1 and rollback tests have a limited area. A lazy lifecycle is stored in one window. Delivery confirmations and limited diagnostic history are accounted for separately from the folded Events. The closure preserves the document's identity. |
| 20–22 | All three 26-line localizations. Platforms use a common solver. Headless tests use working models, UI logic failure is reproduced by a separate scenario from publishing decoding error. The full platform matrix remains open. |
| 23–25 | Migration, rollback, dumping, and editor restoration are explicitly permitted. Diagnostics are repeated on time in the session stream and completed on receipt. Desktop and Web adapters are ready for Google, native Android/iOS adapters were not available at the time of the review. |
| 26–28 | For new native modules, exceptions are turned off. Historical customization of individual service sources is saved. The auditor did not change files or run builds. The query area covers the network, push, Bitmap cache and updates. Both downloaders receive a given parental registration UID. |
| 29–30 | Verification of the simultaneous editing of three replicas was periodically completed with a timeout: ISP notification delivery, interactive Google login, issuance of a new UID and execution on Apple remain separate boundaries, the right to publish verified changes is valid, local changes in the sample require self-verification and publication. |

Wake resolution now links sender and receiver to a single document.CLI uses the device's explicitly selected client name, the same SDK directory, and the same file lock as the editor.Windows, WSL, and test VM checks were performed separately from the audit. [Protocol push](../../services/push/SCOPED_DEPLOYMENT.md)
