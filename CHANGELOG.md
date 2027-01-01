# Changelog

## GameInput unified (main; historical Gameinput branch)

- **1.8.0-rc.1** — optional keyboard and mouse: `[Input] Keyboard` / `Mouse` (both `false` by default and in the provided INI), any backend mode. One aggregate keyboard (`GameInputKindKeyboard`) and one aggregate mouse (`GameInputKindMouse`) read through Win32 raw input (`RIDEV_INPUTSINK`, message-only window of the owner thread, user32 loaded dynamically): held keys with scan code, left/right virtual key and approximate key-cap code point (letters upper case); buttons, cumulative relative motion and wheels; v0/v1/v2 readings, history and callbacks. Accepted only while the game's process is in the foreground; leaving it releases everything. A raw input class already registered by the game is never taken, and one the game registers later is given up for the session. Log: `input …`, `kbm … status=…`, `kbm … connect`, heartbeat counters (no key or position values). Portable `keyboard_mouse` suite (27 suites), fixture DLL with scripted records, real raw input registration on Windows CI, default-off case. No physical acceptance; stable 1.0.0 remains recommended.

- **1.7.2-rc.2** — retry recovery after fast exhaustion (bounded fair slow retries, including released effects), deferred haptic settings and guarded focus restoration for confirmed infinite conditions/new suppressed Running requests; owner-scheduled delayed repetitions (confirmed stop, delay, no catch-up/replay after uncertainty). Clarify mixed inventory under Proton; stable defaults and backend pins unchanged. Physical validation still required.

- **1.7.2-rc.1** — owner-thread haptic lifecycle: confirmed stop/pause, per-generation pending-stop barrier, bounded retry, deferred destruction, retirement, atomic logical state, serialized success-only gain/parameter updates. Focus return no longer replays effects; explicit Running required. Saturating µs-to-ms conversion, finite iteration cap and explicit rejection of unrepresentable repeat delays. Mixed Hybrid HID inventory hint, evidence only, fresh complete scans and one shared debounce/session budget; no backend ownership, default mode, rumble or pin changes. Portable injected transport and Windows fixture gates; no physical acceptance. Stable 1.0.0 remains recommended.

- **1.7.1 (stable)** — promotion of 1.7.1-rc.1 by the maintainer, without any change to the runtime source: version, documentation and publication workflow only. Hardware evidence: Kingdom Come: Deliverance II for several hours with vibration and reconnection (1.7.1-rc.1, Batocera / Proton). Wheels, sticks and force feedback included as experimental, never tested on real hardware. Published from the `release/unified-1.7.1` branch. See [notes](unified/RELEASE_NOTES_1.7.1.md).

- **1.7.1-rc.1** — Hybrid with XInput first: when XInput has no controller while SDL3 has gamepads received as HID for 3 s (Proton raw HID mode), log `hybrid hint sdl3_only_hid_gamepads=… xinput_devices=0: hidden from the game; use Mode=SDL3 or Priority=SDL3,XInput` (once per episode, at most 8 per session). Evidence only, routing unchanged. Documentation: `Mode=SDL3` or Hybrid with `Priority=SDL3,XInput` for controllers received as HID. `HiddenHint` tests in the `hid_preferences` suite, fixture-DLL CI run with an empty XInput. No physical acceptance yet; stable 1.0.0 remains recommended.

- **1.7.0-rc.1** — `[SDL3Devices]` in `gameinput.ini`: every controller SDL3 receives as HID (SDL drivers `hidapi` or `directinput`, i.e. Proton raw HID mode) is written once as `VID:PID=driver ; name` with the driver SDL used (`[SDL3] RegisterDevices=true`, default). Setting an entry to `directinput` keeps that controller away from SDL's HIDAPI driver at the next start (`SDL_HINT_HIDAPI_IGNORE_DEVICES`, not on a shared host SDL), so SDL's DirectInput driver opens it and its DirectInput line of `gamecontrollerdb.txt` can apply; `hidapi` (or no entry) changes nothing. Existing entries, valid or not, are never rewritten; the explanation is a comment in the shipped INI. Log lines `sdl devices register=… entries=… directinput=… invalid=…`, `sdl hidapi ignore count=… devices=…`, `sdl device registered|kept|register failed`. Portable `hid_preferences` suite (25 suites); fixture-DLL CI runs check registration, preservation of a player entry and its comment, the ignore hint and `RegisterDevices=false`. No physical acceptance yet; stable 1.0.0 remains recommended.

- **1.6.0-rc.1** — `[SDL3] MappingsFile` (SDL_GameControllerDB text, next to `gameinput.dll` or absolute; the package ships the community `gamecontrollerdb.txt`, SDL_GameControllerDB commit `3fcd764`, zlib, pinned by SHA-256, enabled in the shipped INI): loaded after `SDL_INIT_GAMEPAD` through `SDL_AddGamepadMappingsFromIO`, `platform:Windows` lines only, never on a shared host SDL, never fatal, 4 MiB cap, one `sdl mappings` summary line. New `sdl device` / `sdl device gone` log lines for every SDL joystick instance: role, declared bus, SDL driver (GUID signature), VID/PID, gamepad type, mapping source (`file`/`sdl`/`none`), GUID, name and path, to diagnose raw HID (hidraw) setups and write mappings. Portable `sdl_mappings` suite (24 suites) and an SDK v1 probe where the file turns an unmapped SDL virtual joystick into a working gamepad. Aimed at Proton raw HID mode with wired controllers; no physical acceptance yet; stable 1.0.0 remains recommended.

- **1.5.0-rc.1** — Guide (XInputGetStateEx or SDL3) and Share (SDL3) drive the v0 Guide and v1/v2 system-button callbacks; `GetBatteryState` reports XInput or SDL3 batteries; API v2 readings carry SDL3 accelerometer/gyroscope once a game asks for sensors. SDL3 joysticks that are not gamepads (racing wheels, arcade/flight sticks, generic controllers; `[Input] Joysticks=true`, SDL3/Hybrid) are published with controller axes/buttons/switches and heuristic wheel/stick states (`[Wheel] InvertPedals`), kind-filtered so gamepad-only games see no change, and joysticks with SDL3 haptics expose one force feedback motor with real `IGameInputForceFeedbackEffect` objects (11 effect kinds as supported). Portable `device_extras`, `joystick_state` and `force_feedback` suites, adjacency kind filter tests, SDK v0 Guide/battery, v2 sensor layout and v1 virtual racing wheel probes, regenerated coverage matrix. No physical acceptance yet; stable 1.0.0 remains recommended.

- **1.4.0-rc.1** — focus handling becomes opt-in: `[Input] FocusPolicy=Ignore` is the new default (shipped INI and missing/invalid values), `Honor` restores the 1.3 behaviour. New export `GameInputInitialize` (the entry point of the v3+ SDK library): v0/v1/v2 IIDs return what `GameInputCreate` returns, in the requested version, other versions `E_NOINTERFACE`, every request logged with its IID. Partial GameInput API v2 view (`IGameInput`, `IGameInputReading`, `IGameInputDevice`) with the v1 behaviour; sensors, advanced haptics and `DirectInputEscape` report absence. Declarations written for this project (`unified/gameinput_v2.hpp`), validated in CI by an independent consumer built on the archived official SDK v2 header. Regenerated coverage matrix. No game known to use v2 yet; stable 1.0.0 remains recommended.

- **1.3.0-rc.1** — `SetFocusPolicy` (v0/v1) honoured cautiously instead of a counted no-op: once a game requests a policy without `EnableBackgroundInput`, input is presented at rest and motors are stopped while a window of another process is in the foreground (fail-open: unknown, no window or never-seen foreground count as foreground); rest and restore are genuine new readings with higher sequence. New `[Input] FocusPolicy=Honor|Ignore` (default Honor). `ExclusiveForeground` and Guide/Share flags ignored. Additive `focus` log/heartbeat lines and public `focus.*` counters; portable `focus_policy` suite, SDK v0 focus checks via a fixture-only override, regenerated coverage matrix. Motivated by a clean Shrek 2 Remastered log whose only gap was this call; foreground detection under Proton not physically verified; stable 1.0.0 remains recommended.

- **1.2.0-rc.1** — callback registrations no longer fail with `E_NOTIMPL`: `RegisterReadingCallback` honours a nonzero `analogThreshold` (per registration and device generation, strictly greater than the threshold since the last delivered reading, buttons always) and accepts non-gamepad kinds without firing; `RegisterDeviceCallback` accepts non-gamepad kinds and reports no device; Guide (v0) and system-button (v1) callbacks are accepted with real tokens and never fire. Portable `reading_threshold` suite, SDK v0/v1 registration checks, regenerated coverage matrix (not_implemented 17). Derived from code review, no game confirmed yet; stable 1.0.0 remains recommended.

- **1.1.0-rc.1** — `CreateDispatcher` (v0/v1) returns a real dispatcher: `Dispatch` reports no queued work, `OpenWaitHandle` returns a caller-owned never-signaled event; callbacks stay on the owner thread. Motivated by a third-party Baldur's Gate 3 report (game not tested with this DLL). Additive `dispatcher` log line, portable dispatcher suite (UBSan/ASan/TSan), SDK v0/v1 contract checks in the Windows stress fixture, regenerated coverage matrix. Public report: key suffix limit raised from 32 to 40 so the three 35-character `api_gap.*find_device_from_platform*` keys are no longer silently dropped (regression test over every gap name). No other API, backend or default change; stable 1.0.0 remains recommended.

- **1.0.0** — major milestone requested by the maintainer, jumping over intermediate releases: integrates 0.1.1 and Claude’s 0.2 evidence proposal, 26 categories of API gaps, seven correlation rejection counters, generated coverage matrix, bounded offline compatibility reports, Test Center unified session browsing, exact build identification, poll/topology/output/trace-health reports, optional per-session cap and heartbeat interval, explicit Wine/Proton loader override guide, concurrent SDK v0/v1 stress with shutdown and retention checks. No new backend, fabricated API support, default ownership/rumble change or physical certification.

- **0.1.1-rc.1** — maintenance: isolated published state and allocation-free report formatting, hotplug trace I/O outside the state lock, bounded writer tests (including partial writes), deterministic owner-loop and concurrent-state tests, one generated source for runtime and PE version. All journals are retained without automatic rotation or deletion; existing 64 MiB session cap and `rc5` schema remain. No ABI/backend/default changes; no new physical acceptance.

- **0.1.0 (first unified stable)** — explicit maintainer promotion of the RC5 runtime with only version, package and documentation changes. Scoped RENNSPORT/Batocera 44/Proton acceptance includes input, reconnect and functional rumble; no native Windows or other platform certification. Hybrid/observation/Pulse defaults and standalone releases unchanged; experimental modes remain opt-in.

- **0.1.0-rc.5** — quiet current reference: when the global journal evicts a still-current, freshly observed reading, filtered forward navigation for that exact device returns normal no-reading; global, other-device, previous, unavailable and truly expired references retain conservative errors. Bounded aggregate history and ABI read diagnostics, per-generation retention and change age, explicit final report, non-overwriting 64 MiB capped log. No physical acceptance yet.
- **0.1.0-rc.4** — enforce SDL GameInput/raw hint guard for owned SDL initialization; whitelist explicit backend/logging environment overrides. Opt-in exclusive-XInput Held experiment with exact current-read credits, submission-anchored cap, explicit-zero unlock, no rearm from commands or historical reads, stop-edge preservation, conservative cancellation on incomplete inventory. SDL3/Hybrid retain Pulse; default Pulse 250 unchanged. Portable and independent SDK fixture gates; no physical acceptance/stable promotion.
- **0.1.0-rc.3** — separate Stop from Unregister, respect v0 timeout and v1 completion barrier, reject reentrant unregistration without mutation, guard temporal reads per generation, prioritize failed motor stops and retry on the next poll. Review follow-up: prolonged observation-loss, callback quota and slow-unregister diagnostics; expanded sanitizer gates, current recipe and version-checked documentation. Bounded raw XInput probe diagnostics, sustained Hybrid stop-barrier warnings and a synthetic final-Release facade gate. Held rumble specification isolated from runtime. No physical acceptance or stable publication implied.
- **0.1.0-rc.2** — per-lease partial reading isolation, 100 ms empty-slot probe backoff, configurable bounded `PulseMs`, consistent INI boolean parsing.
- **0.1.0-rc.1** — conservative observation, opt-in adaptive ownership, provisional correlation and neutral handoff with stop barriers.
- Earlier beta milestones: [integration history](INTEGRATION.md).

The entries below describe the independent XInput development baseline, not the unified candidate.

## 1.5.0-dev

- Documentation: separate stable 1.3.0, frozen 1.5.0-RC1 and development downloads; align bilingual installation and diagnostic guides, developer reference, compatibility status and release notes. No runtime or candidate changes.

- Quality: keep the logger sink's intentionally unused metadata parameter unnamed and mark the header-local timestamp streaming overload inline (C4100/C4505); compile the existing rotating-log regression test with /W4 /WX on both architectures. No input or logging behavior changes.

- dev.4: implement observed previous-reading traversal in multi/v1, immutable v1 single-device journal, explicit failures when no sample exists, typed gamepad reading callbacks (v0 multi threshold zero / v1 both modes); one bounded callback registry, retained queued snapshots, cancellation and optional existing-worker polling. Preserve v0 default mutable semantics, stable releases and physical test scope.
- dev.5: test both journal modes, cross-version ownership, expiration, disconnect and reentrant/concurrent cancellation; independent SDK v0/v1 binary translation units including hardware-free v1 vtable checks. Fail the measured v0 contract gate on mismatch. Add coverage matrix and physical RC1 checklist.


- Add distinct official-SDK v1 views for IGameInput, IGameInputDevice and IGameInputReading with shared v0 identity and lifetime, typed device callbacks, v1 gamepad reads and metadata, device lookup and rumble. Explicitly reject unsupported methods rather than aliasing v0 slots. Compile independent v1 binary client and deterministic adapter tests on both architectures. Full v1 behavior remains in development.

- Implement v0 IUnknown identity and client-reference ownership for GameInput, devices and legacy/immutable readings. Preserve a module-owned singleton and binding anchors; snapshots retain their device reference and are destroyed when their independent references expire. Factory and legacy reading acquisition now return owned references. Unknown IIDs remain rejected; v1 IIDs are supported by the subsequent versioned adapters. Add deterministic and actual-DLL COM regression gates on x86/x64.

- Start the GameInput API/ABI development cycle from the accepted 1.3.0 engine on a dedicated branch.
- Preserve the legacy ABI header and previous regression tests; compile independent SDK v0/v1 contract probes for x86 and x64 and record header fingerprints, interface IDs, method order, sizes and selected signatures.
- Development packages are explicitly pre-release; initial v1 adapters are partial; this is not full API conformance.

## 1.3.0 (stable; maintainer accepted 2026-12-14)

- RENNSPORT physical acceptance: Xbox One controllers, both arcade controllers and Oniverse Walli XHD-9017; hot reconnect and replacement by another controller work in single-controller gameplay. Simultaneous multiplayer not tested.
- Promote accepted RC1 engine unchanged; stable resource metadata and Test Center labels, documentation and packaging updated.

- Add local INI settings, bounded rotating logs and explicit severity/console controls per game installation.
- Expand Test Center with configuration/provenance, performance, logs, static compatibility diagnostics and seven-page navigation. Add shared dark styling, optional severity colors and resizable scrollable main viewport.
- Pre-RC hardening: isolate log records and remove persistent per-thread logger buffers; add concurrent log stress and actual DLL configuration/unload tests. See docs/research/AUDIT_1.3.0.md; runtime baseline passed CI 49327650685; named candidate CI required.

- Open the hotplug/reconnect development cycle from published 1.2.0-RC1.
- Track confirmed logical slot presence independently of readable input; suppress duplicate connection events and preserve presence across unexpected XInput failures. Add deterministic transition order, connection generation and 10,000-cycle regression tests. No callback delivery yet.
- Add bounded multi-mode device callback subscriptions (64), unique tokens, gated initial enumeration, StopCallback and timeout-aware UnregisterCallback. Test self-cancellation, reentrant status calls, exhaustion, timeout and 50,000 lifecycle cycles. Legacy mode unchanged; dynamic notification delivery deferred.
- Deliver confirmed connect/disconnect/reconnect notifications during observed XInput calls in multi mode, with 32-event FIFO per subscriber, ordered initial enumeration and nonrecursive dynamic dispatch. Stop on overflow; no background worker yet.
- Add opt-in autonomous monitoring (MULTIPAD=1 and HOTPLUG=1): lazy 100 ms scans, idle parking, busy-lock skip, explicit process-lifetime module pin. Default remains unloadable and call-driven. Add monitor lifecycle and real DLL lifetime tests.
- Update graphical Test Center with live XInput port cards, independent GameInput inventory and reconnect counts, 64-event journal, optional autonomous toggle, stable selection and legacy manual fallback. Add deterministic journal tests and expanded preview.
- Add hotplug_benchmark.exe and packaged hotplug-performance.txt for same-process legacy/multi/autonomous comparison, mock paced reads, real read-only idle XInput, process CPU, per-slot probe counts and latency percentiles. Skip legacy callback dispatch and transition enqueue without active subscribers.
- Publish commit-specific x86/x64 development pre-releases independently of release/1.2.0 maintenance.


## 1.2.0-RC1 (published; 2026-12-14)

- Open the next development cycle from the 1.1.0 stable baseline.
- Add standalone GameInput controller diagnostic for enumeration, live readings and explicit bounded rumble pulses, with x86/x64 CI and documentation.
- Introduce a four-slot XInput state bank with isolated samples, connection flags, timestamps, packet sequences and output routing; preserve the legacy single virtual device externally.
- Add mock tests for all four slots, wraparound, reconnect and independent rumble/stop routing.
- Fix diagnostic CI exit status after expected invalid-argument rejection.
- Add opt-in fixed-slot GameInput devices, separate device IDs, reading objects and per-device next-reading cursors; enumerate connected slots and route classic rumble independently.
- Retain the legacy single-device default; add simulated GameInput API regression tests.
- Add immutable, reference-counted multi-mode snapshots, cached per slot, and a bounded journal of 64 observed samples; preserve the legacy reading path.
- Support unfiltered latest reading and reference-based next reading with deterministic ordering, independent consumers, kind filtering and disconnect/error handling.
- Add mock tests for snapshot stability, repeated acquisition, cross-device traversal, same-timestamp ordering, concurrency and eviction.
- Extend standalone diagnostic with unfiltered current/next traversal, source attribution, observed sample and request rates, expiration recovery and optional non-overwriting CSV export.
- Add simulated diagnostic tests and real-DLL CLI checks without hardware or vibration.
- Document static audit findings and stabilization priorities.
- Add optimized synthetic input API benchmark and standalone real XInput/GameInput service-time measurements (mean, p50, p95, p99, max); publish reports in CI. No physical input lag claim or hard timing threshold.
- Limit unfiltered multi-mode probes of known-disconnected XInput slots to one per 100 ms; keep active slots and explicit device requests immediate.
- Skip journal search when no newer sample is available; detect known history gaps with conservative per-slot eviction watermarks.
- Distinguish unexpected XInput errors from disconnect and preserve healthy slots in unfiltered scans. Add deterministic polling/expiry/error tests and benchmark poll counts.
- Add native Win32 GameInput Test Center with live controller visualization, device selection, bounded rumble and API latency display; retain CLI tools.
- Add 200,000 concurrent snapshot acquisitions and teardown stress with test-only live object counts; remove internal cache reference logging and avoid repeated atomic exchange after first log.
- Move legacy state conversion, connection/error logging and evicted snapshot destruction outside the shared I/O mutex, preserving synchronized routing and cache updates.
- Add mixed contention regression covering 80,000 reads, 40,000 vibration requests/stops, 20,000 status checks and lifetime bounds with four simulated controllers.
- Redesign the Test Center with an original anti-aliased Xbox Series-inspired Carbon Black controller, faceted D-pad, colored ABXY, asymmetric sticks, animated triggers and side axis cards. Guide and Share are visual only.
- Add deterministic PNG visual preview to CI and archives; add PE/ABI/export audit and scoped pre-RC review.
- Freeze RC1 metadata and named pre-release packaging; replace the faulty export-report parser with line-by-line validation and exact export/count checks.
- No asynchronous hotplug, native full input stream, aggregate-device creation or full device/GameInput COM ownership yet.


## 1.1.0 — 2026-12-14 (stable release)

- Fix NOMINMAX placement with precompiled headers.
- Normalize signed XInput thumbstick axes to the exact [-1, 1] range.
- Report QPC timestamps in microseconds and track changes including first sample, reconnect and packet wraparound.
- Compare reading sequence numbers instead of raw timestamps when looking for new gamepad readings.
- Move logging initialization out of DllMain, guard one-time logging and allow disabling logging via GAMEINPUT2XINPUT_LOG=0.
- Bound and round rumble values, including malformed floating-point inputs; continue mapping trigger effects onto two XInput motors.
- Add basic synchronization for polling and reading sequence tracking; this does not implement full COM ownership, immutable reading snapshots or hotplug callbacks.
- Embed file and product version metadata and add input math tests.
- Document Batocera usage and the reported RENNSPORT result with upstream 1.0.3.

- Correct x86 COM calling conventions and export the undecorated GameInputCreate symbol.
- Limit scans of empty XInput slots to one every 100 ms while disconnected; keep immediate polling for an active controller.
- Reduce repeated rumble errors and report controller loss/reacquisition.
- Initialize unsupported output pointers, return unknown battery status rather than uninitialized data, and validate reading/callback pointers.
- Return the virtual device from GetDevice and initialize one-shot enumeration callback tokens.
- Add a hardware-independent DLL load and GameInput ABI smoke test to both CI architectures.

- Clear remaining documented output values on unsupported callback, raw-report and raw-I/O calls without implementing new functionality.
- Extend automated tests for unsupported API calls and numeric edge cases.
- Validate the exact DLL file version in CI and write a portable SHA-256 checksum file.
- Separate SDL3 experimentation from conservative XInput maintenance; clarify Batocera DLL override instructions.

- Configure /MT for Release x86 and x64 to eliminate dynamic MSVC CRT imports; retain the previous /MD revision as a comparison reference.
- Audit direct and delay-loaded PE imports with DUMPBIN and reject unexpected dependencies; attach reports to CI artifacts.
- Include third-party notices, the complete AixLog MIT license, and the matching source revision in build packages; document outstanding Microsoft redistribution checks.

- Move the existing button/axis conversion unchanged into a shared header and test all 65,536 button masks and all trigger values.
- Exercise DLL loading and unloading with logging enabled and disabled.
- Record the static build's successful two-import audit and the maintainer's redistribution confirmation.
- Freeze the 1.1.0 feature scope and add a release-candidate validation checklist.

- Synchronize classic XInput rumble with controller-slot selection; preserve two-motor mixing and explicit stop requests.
- Add channel-isolation, saturation and stop tests, including no-controller smoke calls.
- Isolate optional Steam Input rumble and direct HID research into separate branches.

The maintainer accepted 1.1.0 for stable release on 14 December 2026. The x86/x64 automated suite passed. Controlled physical game and controller tests will be documented progressively in docs/COMPATIBILITY.md. No new GameInput ABI or multiplayer support is claimed.
