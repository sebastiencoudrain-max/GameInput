# GameInput — integration history (main; formerly the Gameinput branch) / historique d'intégration

**Candidate: GameInput unified 1.8.0-rc.1** — optional aggregate keyboard and mouse (`[Input] Keyboard` / `Mouse`, off by default) read through Win32 raw input on the owner thread, foreground only, never over a raw input registration of the game; on top of 1.7.2-rc.2: owner-thread force-feedback lifecycle with confirmed stops, slow background recovery after exhaustion, deferred settings, guarded condition focus restoration and owner-scheduled delayed repetitions; mixed HID Hybrid inventory hint (evidence only); on top of 1.7.1-rc.1 (hidden HID hint); on top of 1.7.0-rc.1, where controllers received as HID are registered in `[SDL3Devices]` of `gameinput.ini` with a per-controller driver choice (HIDAPI or DirectInput, applied through SDL's HIDAPI ignore list, existing entries never rewritten); on top of 1.6.0-rc.1, which adds an SDL3 mapping database (`[SDL3] MappingsFile`, SDL_GameControllerDB format) and one `sdl device` log line per SDL device (bus, SDL driver, mapping source); on top of 1.5.0-rc.1, which adds SDL3 joysticks (racing wheels, arcade/flight sticks, generic controllers) with force feedback, Guide/Share system buttons, battery and API v2 motion sensors; on top of 1.4.0-rc.1, which exports `GameInputInitialize` (v0/v1/v2 IIDs, others refused and logged) and answers a partial GameInput API v2; the 1.3 `SetFocusPolicy` handling (rest state and motor stop when another process takes the foreground) becomes opt-in with `[Input] FocusPolicy=Honor`, `Ignore` by default; on top of 1.2.0-rc.1, which adds `CreateDispatcher` (v0/v1, from 1.1.0-rc.1) and accepts threshold, non-gamepad and Guide/system-button callback registrations instead of `E_NOTIMPL`; stable 1.0.0 below remains the recommended release.

**Stable 1.7.1** — same runtime source as 1.7.1-rc.1, promoted by the maintainer on 1 January 2027 after several hours in Kingdom Come: Deliverance II. Published from `release/unified-1.7.1`. See [notes](unified/RELEASE_NOTES_1.7.1.md).

**Stable 1.0 — unified evidence and diagnostics milestone.** Incorporates maintenance hardening, observation-only API/correlation diagnostics, offline reports, Wine installation guide and expanded concurrent SDK fixture gates. Backend pins, ABI and defaults unchanged except additional optional logging controls. Historical physical acceptance: 0.1.0/RC5; 1.0.0 overall physical acceptance independently reported by the maintainer on 18 December 2026 for RENNSPORT and DreamWorks Shrek 2 Remastered on Batocera 44/Proton only. See [game register](docs/compatibility/GAMES.md).

The active monorepo `main` is the shared development and release source for the multi-backend GameInput runtime. The specialized branches remain independently maintained:

| Engine | Source branch | Imported revision | Location |
|---|---|---|---|
| XInput | dev-1.5.0 | `1ef8bf45e18ff299cd0c488f22e428a64133a00f` | backends/xinput/dev-1.5.0 (snapshot); active sources backends/xinput/integration |
| SDL3 | gameinput2sdl3 | `5ccf4074a68de497bef09166fd53a95b49cc020a` (POC 0.7.0) | backends/sdl3 |

The initial source commits are parents of the integration bootstrap; this update imports the exact new SDL3 tree and links its source commit as an additional parent. The complete SDL3 tree is imported unchanged under backends/sdl3, including historical files; only sdl3_poc is built for the SDL3 POC, not its inherited XInput references. The XInput sources in backends/xinput/integration remain the development baseline. The pinned origins and tree hashes are in UPSTREAM_SOURCES.json. Integration-specific workflows replace release-oriented workflows here only.

## Parallel CI / compilation en parallèle

- **Gameinput integration - XInput**: existing XInput development build/test pipeline x86/x64, including SDK ABI, callbacks, history, tests and tools. Artifacts prefixed gameinput-integration-xinput.
- **Gameinput integration - SDL3**: SDL3 POC 0.7 build/test pipeline x86/x64, standalone diagnostic, autonomous worker, game-test profile and official SDK v0/v1 probes. The artifact name identifies SDL3. Build paths stay isolated.
- **Gameinput unified - portable contract and correlation policy** (`unified-portable.yml`, 25 portable suites under sanitizers) and **Gameinput unified - fault isolation and adaptive runtime** (`unified-beta-runtime.yml`, MSVC x86/x64, SDL 3.4.22, archived SDK probes); `publish-unified-rc.yml` publishes verified releases manually.
- Build workflows use contents: read. The separate manually dispatched publisher checks exact SHA, CI and package provenance before creating a new immutable release tag. Existing stable and RC tags remain unchanged.
- The verification script checks the exact pinned SDL3 subtree. Updating upstream requires a reviewed subtree revision and manifest update together. No automatic root merge or unreviewed subtree change.

## Convergence roadmap (historical; steps 1–5 delivered in 0.1.0-beta.1 → 0.1.0-rc.1) / roadmap

1. Preserve and test both engines independently in their own branches and here.
2. Extract shared value/backend contract and adapt XInput to the same API as SDL3; keep existing APIs and regression tests.
3. Build one GameInput COM façade with exclusive INI selection. Load SDL3 only when required, preserving XInput operation without SDL3.dll.
4. Add auto startup fallback with explicit diagnostics; no hot switch by default.
5. Develop hybrid ownership and duplicate detection only with confirmed device correlation; route inputs and outputs through one owner per physical device. No inferred identity from VID/PID or slot alone.
6. Controlled hot switch, state neutralization, cancellation, generation changes, stress and physical Windows/Proton/RENNSPORT tests.

Both independently published backends have scoped maintainer-reported RENNSPORT gameplay acceptance. XInput RC1 profile MultiPad=1 / Hotplug=0: three controllers respond, reconnects, vibrations, repeated starts/exits. SDL3 POC 0.7 requires matching SDL3.dll and gameinput-sdl3.ini: three active controllers respond, vibration, 30 min stability, restart and reported reconnect; logical USB wake with a local Bluetooth-priority service remains unresolved. Neither result establishes full API conformance, simultaneous multiplayer, other games or combined-runtime compatibility. The first integration milestone was version 0.1.0-beta.1; branch name remains exactly Gameinput.

## Updating the integration branch

Develop XInput features on dev-1.5.0 (or its next dedicated dev branch) and SDL3 features on gameinput2sdl3. Verify their own CI. Integrate reviewed changes into Gameinput in a separate commit. XInput changes are applied to backends/xinput/integration and checked for conflicts in integration files; SDL3 is imported as an exact subtree at a verified upstream revision. Update UPSTREAM_SOURCES.json and tests, rerun both CI pipelines. Do not merge integration back into stable or overwrite release branches during research. Keep integration-specific common code outside the pinned SDL3 subtree until a reviewed upstream update.

## Source synchronization — historical bootstrap milestone

XInput development remains at the pinned dev-1.5.0 revision, already includes RC1 engine and subsequent development fixes/documentation. The accepted stable reference uses the exact RC1 engine, version metadata and release docs only; do not merge the stable publication workflow into this branch. SDL3 is now imported at POC 0.7.0. No new unified runtime or production release is created by this import. Next: a common backend adapter contract and shared facade, preserving single engine behavior (exclusive backends first). The host-specific USB wake issue is deferred; the generic DLL should not depend on any particular Batocera service. Continue both specialized branches independently and port reviewed changes here.

## 0.1.0-beta.1 — first common backend implementation

See [unified/README.md](unified/README.md). The exact existing portable contract is now exposed under a neutral alias. XInput transport/adapter and real SDL3 port use the same session and value types. CI tests XInput mapping against the unchanged legacy converter and real SDL virtual input against injected XInput. No existing game DLL is changed. The next milestone is a shared COM facade and exclusive configuration; no game-ready beta binary is published by this contract milestone.

## 0.1.0-beta.2 — unified facade

See [unified/README.md](unified/README.md). One shared v0/v1 facade based on the SDL3 0.7 COM runtime, one session and selected backend per process. Game-local gameinput.ini chooses XInput (default) or SDL3 (explicit local delay-load dependency). Independent pipelines retained; beta runtime artifacts only after dedicated x86/x64 CI passes. No stable promotion or physical validation implied.

## 0.1.0-beta.3 — automatic startup policy

Auto considers initialization success only: ordered XInput/SDL3 attempts, explicit opt-out from fallback, last error if both fail. Empty inventory or reconnect cannot change backend. Chosen mode is immutable for a process. Manual paths preserve beta.2 behavior. See [INI and test notes](unified/README.md). CI packages only verified runtime, not fixture DLLs. No hybrid, new stable release or physical game acceptance implied.


## 0.1.0-beta.4 — hybrid ownership laboratory

Both providers initialize and poll in the common facade. Default hybrid publishes only the primary provider; the secondary is diagnostic-only while physical identity is uncertain. An explicitly asserted session-local partition can exercise mixed routing in controlled fixtures. No matching by VID/PID, logical slot or name; topology or incomplete inventory revokes manual ownership and stops prior outputs before restoring primary-only publication. Per-device output routing preserves XInput two-channel mixing and SDL four-channel output. Auto/exclusive behavior remains unchanged. Physical deduplication and runtime hot switching remain future work. See [unified configuration and limitations](unified/README.md).


## 0.1.0-rc.1 — correlation and controlled handoff

The planned beta.5–beta.8 work is consolidated in this candidate, without separate intermediate production artifacts. Observation-only by default; optional adaptive ownership makes a provisional one-to-one correlation, neutral handoff, stop barrier and fresh generation explicit. Revocation restores conservative ownership; no orphan secondary takeover after primary disappearance. Confidence depends on time and distinctive inputs, never model or slot identity. Tests simulate ambiguous/identical devices, temporal jitter, analog signals, generation revocation, stop failure, requalification, mixed rumble routing and stress. See [configuration and limits](unified/README.md) and [physical acceptance](unified/TEST_RC1_FR.md) before promotion. Source pins unchanged.

## 0.1.0-rc.2 — reviewed hardening

Audit findings retained: idle XInput probe throttling, conservative per-lease current-reading fault isolation, consistent optional INI booleans and bounded configurable rumble pulse. Physical acceptance pending; RC1 and independent 1.5.0 stable remain reference builds. No changes to the pinned SDL3 subtree or adaptive/manual barriers. CI artifacts only, no stable promotion. See [RC2 checklist](unified/TEST_RC2_FR.md).

## 0.1.0-rc.3 — callback lifecycle

Unified-specific registry separates Stop from Unregister, respects the full v0 timeout without chrono overflow, waits for completion in v1, rejects reentrant unregistration without mutation, and retires canceled scopes after an admitted callback completes. Caller still owns callback context lifetime. Portable gated tests and independent archived v0/v1 facade probes exercise the contract; no physical acceptance or stable promotion implied. Existing routing, vibration and source pins unchanged. See the historical [RC3 checklist](unified/TEST_RC3_FR.md) and the [current physical checklist](unified/TEST_FR.md).

## RC3 follow-up and review consolidation

The candidate protects temporal reads per observed generation, retries failed motor stops at the next poll and drains explicit stops before starts. The review follow-up adds rate-limited diagnostic notices for prolonged observation loss, registry quota, long v1 unregistration and release while a callback is admitted. No new disconnect/status or continuous-rumble policy is introduced. Current documentation is indexed from the root README; CI checks the current version headers and packages the living checklist. Physical acceptance and an explicit maintainer decision remain separate from compilation and simulation.


## 0.1.0-rc.4 — SDL guard and isolated Held experiment

Review of InputFusion and pinned SDL 3.4.22 supports explicit override-priority hints before owned SDL initialization. Shared initialized SDL is not reconfigured. Add whitelisted backend/logging environment overrides. Held experimental mode is admitted only by exclusive XInput; stop and expiry latch per generation, and successful game-current reads extend software deadlines without motor writes. Preserve zero edges before starts. SDL3 and Hybrid retain Pulse, not speculative renewal. Default remains Pulse=250. No change to upstream trees or stable branches. See the living recipe and Held research specification.

## 0.1.0-rc.5 — quiet current reference and long-session diagnostics

Retain existing snapshots and global ring limits. Only an exact current identity for the same freshly observed generation with forward filtering can return normal no-reading after eviction. Other directions/filters may cross a gap and retain TOO_OLD. Portable and isolated SDK v0/v1 tests characterize >512 changes, wake and reconnect; no Microsoft runtime behavior measured. The long-session trace reports adjacency classifications, API entry counts and each current generation's retention/readability/change age. Logging remains optional; 64 MiB cap per file with explicit saturation marker.

## 0.1.0 — first unified stable

Promote the RC5 runtime (`e553a90`) without functional changes on explicit maintainer approval. Version metadata, packaging, publication policy and current documentation change; backend pins, runtime logic and INI are unchanged. Acceptance is limited to maintainer-reported RENNSPORT on Batocera 44/Proton (input, reconnection, functional rumble). Native Windows and other systems await volunteer reports. Experimental Held, adaptive ownership and shared SDL remain opt-in. See [community compatibility](docs/compatibility/COMMUNITY_COMPATIBILITY.md).
