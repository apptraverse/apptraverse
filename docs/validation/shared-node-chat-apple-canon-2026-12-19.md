# SharedNode Chat Apple canon audit

Scope: the AppTraverse reference example at `d53afc86c42e7e5b39ad455d260aadd50156b843`, on macOS and iOS. This is separate from AeroAdmin Chat. Windows is the repository composition reference. The shared model, supply authoring and other backends have separate owners. The reviewed contracts are ApplicationCanon, PrefabAndClone, UIArchitectureCanon, UIComponentCanon, UIBehaviorContracts and DistributionCanon.

## Window inventory at the baseline

The root `9500` represents one chat window. `BuildUi` creates eight typed text controls, three typed buttons and a typed participant list. No second chat window, independent toolbar actions or in-window settings sections are authored. The Windows app uses the common constraint definition with the standard presenters and its application-specific window state presenter.

| Location in the reference window | Controls and behavior |
| --- | --- |
| Top row, host | My Aether ID label, read-only ID edit, Copy (enabled once a valid local ID is available). |
| Top row, client | Host Aether ID label, editable invite and Join. After admission the invite stays visible and becomes read-only, and Join stays visible and becomes disabled. |
| Main body, left | Participants header and list, with grow weight 1. The list does not submit selection changes to the chat model. |
| Main body, right | Messages header and read-only history, with grow weight 3 for the column. The bottom row of this column is the Message edit and Send, enabled after joining. The model provides composer focus after Send. |
| Bottom, full width | Localized status with online/admission/feedback state. |
| Platform window chrome | One titled desktop window with close and standard edit commands. Geometry and supported state belong to LOCAL. The iPhone uses mobile lifecycle and a narrow viewport. |

Source comparison identified a full-width composer on macOS, a fixed 84-point participants section on iOS which can clip rows, and Apple-specific rendering/input that used the parallel `ControlState` projection and direct root commands. The historical physical-phone screenshot from 21 November shows the clipping in the same Apple `ChatPanel` source. It is historical evidence and does not exercise this revision. The current native fixture compares accessibility and rendered placement against the inventory above.

## Shared owner handoff

- `chat_ui_model.cpp` creates `ChatUiEvent` directly in `Make` and creates participant replacement Event and row/label/text objects directly in `AcceptTransport`. The shared model needs authored typed lazy prefab references, Clone and deterministic replay coverage for these paths under the English canon. `src/chat_session.cpp` also directly creates runtime business objects and command Events. This branch does not revise the common graph or its schema.
- The Windows `ChatWindowState` at 9499 persists maximization in Windows LOCAL. A shared/native contract for Apple restoration of supported non-normal window state is needed to cover that behavior without repurposing a Windows class or silently changing Apple LOCAL. Plain outer frame/preferred display observations use the standard existing LOCAL path.
- The current common text/list state has no LOCAL scroll referent and anchor. A compatible shared capability is required before claiming cross-platform restoration. Avoid introducing per-application preferences or changing RAM-only chat history to implement it.
- The production app intentionally keeps business messages, drafts and pending delivery in RAM. The explicit load-only test path restores LOCAL with the matching supply. SDK identity is a separate concern. The local native fixtures use synthetic identities and create no SDK profile. Managed delivery, rollback and app schema transitions are outside this example's current contract.

## Canon source disposition

An independent source review covered the 30 numbered rules in the four canons. PrefabAndClone and UIBehaviorContracts give the detailed behavior for the relevant rules. Source review and executed acceptance are recorded separately.

| Rules | Disposition for this change |
| --- | --- |
| Application 1, 3, 5, 8, 12, 13 | Existing control/presenter links, registration and scopes are reused without changing supply identities or loaders. Missing typed lazy application-prefab authoring and actual prefab Clone coverage remain shared-owner gaps. No Apple-owned persistent fields were introduced. |
| Application 2, 4 | Required graph links stay mandatory. Startup, storage and teardown failures remain at their boundaries. Unpublished, disabled, read-only, hidden and stopped states have separate handling. |
| Application 6, 7, 14 | Native input uses the typed presenters and proxy. The same Session and separate mirror deliver publications. LOCAL observations follow the model Event path. Transport effects run after Commit, outside Event application. Shared canonical replay and prefabs still require their own coverage. |
| Application 9–11, 15 | Existing Debug producer and load-only paths remain. Test targets use the same sources with a dedicated inert transport. Distinct RAM USER, LOCAL and BACKING stores and the existing lifecycle flush remain. |
| UI architecture 1–4 | Model keeps control decisions and the window graph. SwiftUI projects typed controls, applies published preferences, measures controls using native views, and uses the shared constraint solver. A local narrow-screen projection preserves authored sections and actions. View identity follows the model slot. |
| UI component 1–5 | Reuses library control models, presenters and Apple layout. No new persistent control type was added. Model/presentation behavior is exercised separately in Headless and the Apple fixtures. Native maximization-state and scroll-referent gaps remain as listed above. |
| Distribution 1–2 | The shipped LOCAL shape, existing object IDs and supply provenance stay unchanged. No migration or broader cross-version compatibility claim was introduced. |
| Distribution 3–5 | Managed delivery, activation and rollback are outside this example's contract. |
| Distribution 6 | SharedNode sync is appropriate for replicated chat. The fixture exercises the same synchronization/session path with an in-memory peer. |

## Local verification commands

From this worktree, use Xcode 15.2 with the macOS 14.2 and iOS 17.2 SDKs and
MacPorts Clang 20. The local acceptance targets select the real chat UI, session
and model sources and link a separate in-memory transport factory. The iOS
acceptance bundle ID is `org.apptraverse.SharedNodeChat.ios.acceptance`.

```sh
mac_build=../apple-chat-audit-mac-build
ios_build=../apple-chat-audit-ios-build
evidence=../apple-chat-audit-evidence-20261219
mkdir -p "$evidence"

cmake -S . -B "$mac_build" -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DAE_NO_DEBUG_LOG=ON \
  -DCMAKE_C_COMPILER=/opt/local/bin/clang-mp-20 \
  -DCMAKE_CXX_COMPILER=/opt/local/bin/clang++-mp-20 \
  -DCMAKE_OBJC_COMPILER=/opt/local/bin/clang-mp-20 \
  -DCMAKE_OBJCXX_COMPILER=/opt/local/bin/clang++-mp-20 \
  -DCMAKE_OSX_SYSROOT="$(xcrun --sdk macosx --show-sdk-path)" \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=13.0 -DBUILD_TESTING=ON \
  -DAPPTRAVERSE_BUILD_EXAMPLES=OFF -DAPPTRAVERSE_BUILD_AETHER_LINK=ON \
  -DAPPTRAVERSE_BUILD_SHARED_NODE_CHAT=ON
cmake --build "$mac_build" --parallel 2 --target \
  apptraverse_shared_node_headless_check apptraverse_object_clone_test \
  apptraverse_shared_chat_ui_model_test apptraverse_shared_chat_ram_test \
  apptraverse_shared_chat_macos_local_acceptance \
  apptraverse_shared_chat_ui_checkpoint_local_test
ctest --test-dir "$mac_build" -C Debug --output-on-failure \
  -R '^apptraverse_(object_clone|shared_chat_ui_model|shared_chat_ram)_test$'
"$mac_build/examples/shared_node_chat/macos/apptraverse_shared_chat_ui_checkpoint_local_test" \
  "$evidence/ui-checkpoint-profile"
python3 tests/run_shared_chat_macos_local.py \
  --exe "$mac_build/examples/shared_node_chat/macos/apptraverse_shared_chat_macos_local_acceptance" \
  --out "$evidence/macos" --screenshots --local-seed-profile "$evidence/ui-checkpoint-profile"

cmake -S . -B "$ios_build" -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DAE_NO_DEBUG_LOG=ON \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/ios-simulator.cmake \
  -DCMAKE_CXX_FLAGS_DEBUG=-g0 -DBUILD_TESTING=ON \
  -DAPPTRAVERSE_SHARED_NODE_TESTS_ONLY=ON -DAPPTRAVERSE_BUILD_EXAMPLES=OFF \
  -DAPPTRAVERSE_BUILD_AETHER_LINK=ON -DAPPTRAVERSE_BUILD_SHARED_NODE_CHAT=ON
cmake --build "$ios_build" --parallel 2 --target apptraverse_shared_chat_ios_local_acceptance
python3 tests/run_shared_chat_ios_local.py --device "$simulator_id" \
  --app "$ios_build/examples/shared_node_chat/ios/apptraverse_shared_chat_ios_local_acceptance.app" \
  --out "$evidence/ios" --derived-data "$evidence/ios-xctest"
```

`simulator_id` selects an isolated iOS 17.2 iPhone 15 Pro in this run. The runner
exports XCResult artifacts and the fixture's synthetic profile before removing
the acceptance and XCTest bundles. Reused CPM source caches and matching compiler
feature results avoid repopulating existing dependencies. Each evidence run
uses fresh fixture profiles and output paths.
