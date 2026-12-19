# Release validation / Validation des versions

> Standalone GameInput2XInput 1.5.0 was later promoted stable from `master`; this page records the standalone XInput line only. Unified runtime validation: the `unified-portable.yml` and `unified-beta-runtime.yml` CI gates and [unified/TEST_FR.md](unified/TEST_FR.md); hardware results in [docs/compatibility/GAMES.md](docs/compatibility/GAMES.md).

## Historical standalone GameInput2XInput 1.5.0-RC1 — candidate status (16 December 2026)

- [x] [CI 49789024298](https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49789024298) passed x86/x64 build, independent v0/v1 SDK and COM checks, 40 journal/callback cycles per architecture, historical regression tests and PE/import audits.
- [x] [v1.5.0-rc1](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.5.0-rc1) published from exact revision 6d94bf96389f2abaf70e95a548af5b7c8b416ac1 with six assets and ten verified binary checksums.
- [x] Post-RC quality fix on dev-1.5.0, [CI 49795703860](https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49795703860) passed x86/x64, zero MSVC warnings; not part of RC1.
- [ ] Physical acceptance of the frozen candidate ([checklist FR](docs/compatibility/RC1_TEST_CHECKLIST_FR.md)); gameplay, reconnect, controller replacement, rumble, multiple controllers where applicable.
- [ ] Stable promotion only after maintainer decision. Full API conformance, other game/platform acceptance and formal 1.4 validation are not established.

## Historical 1.3.0 — stable release validation

- [x] Base RC1 published with x86/x64 CI, ABI and import gates (b29b6db, run 49303988963).
- [x] Separate release/1.2.0 maintenance and open 1.3.0-dev metadata and CI publication.
- [x] 1.3.0-dev baseline build and pre-release publication passed at 44bf4f9 (run 49305323345).
- [x] Define proposed callback contract and implement confirmed connection model integrated in the slot bank.
- [x] Transition regression and existing benchmark/ABI gates passed x86/x64 at 5a81bbc (run 49308805937).
- [x] Implement bounded subscription registry, gated enumeration, stop/unregister and timeout semantics in opt-in multi mode.
- [x] Lifecycle and regression gates passed x86/x64 at 63c4b22 (run 49309745129).
- [x] Integrate call-driven dynamic transition delivery and bounded subscriber FIFO.
- [x] Dynamic delivery, overflow and regression gates passed x86/x64 at 70ff6c3 (49311060053).
- [x] Implement opt-in autonomous monitor and explicit process-lifetime DLL pinning; default remains unloadable.
- [x] Autonomous discovery, idle park/restart, shutdown and real module pin/unload smoke tests passed x86/x64 at 0b3ac97 (49312489485).
- [x] Implement graphical topology dashboard, live subscription, reconnect counters and bounded journal.
- [x] GUI/journal tests, preview rendering, smoke and publication passed x86/x64 at a495a22 (49314029089); real visual interaction remains pending.
- [x] Compare existing RC1/dev synthetic reports; implement same-process three-mode CPU/polling/latency benchmark and inactive-subscriber fast path.
- [x] Benchmark reviewed; see docs/development/HOTPLUG_PERFORMANCE.md and docs/research/AUDIT_1.3.0.md. CPU granularity and physical latency remain unresolved.
- [x] Runtime baseline 2c760d2 passed both architecture jobs and publication (49327650685), including logger concurrency, 41 real DLL load/unload cycles, GDI ownership, GUI smoke and ABI/import audits.
- [x] Corrected Test Center flicker and click crash: reusable GDI frame, guarded viewport, heap-backed paths and isolated command dispatch. Dev 03a036af1de8 passed x86/x64 CI and publication (49330618127); maintenance 99cc74d3fe97 passed both builds and GUI interaction smoke (49330628473).
- [x] Maintainer's limited Windows 11 x64 retest reported the issue apparently resolved on corrected dev build (2026-12-14). Extended GUI, hardware and Wine testing remains deferred.
- [x] Prepare named 1.3.0-RC1 metadata and separate maintenance branch, preserving stable.
- [x] Exact RC1 revision bc860945d3a3 passed x86/x64 CI and publication (49333019646).
- [x] 2026-12-14: maintainer accepts 1.3.0 in RENNSPORT with Xbox One controllers, both arcade controllers and Oniverse Walli XHD-9017. Reconnect and replacement by another controller successful; one controller used in-game at a time. See docs/compatibility/COMPATIBILITY.md.
- [x] Explicit maintainer approval for stable Latest 1.3.0; runtime unchanged from RC1, only stable metadata, UI labels, documentation and publishing workflow updated.
- [ ] Exact stable revision CI and publication (see Actions).
- [ ] Additional physical simultaneous multiplayer, rumble, latency, other games and extended runner acceptance.

Historical 1.2.0 evidence follows; it does not certify 1.3.0 runtime changes.

# 1.2.0 — development validation

This version starts from the 1.1.0 stable baseline. The historical 1.1.0 validation and release decision remain on the [v1.1.0 tag](https://github.com/sebastiencoudrain-max/gameinput2xinput/blob/v1.1.0/VALIDATION.md). New physical compatibility results must identify the tested version and commit; do not extrapolate 1.1.0 results to 1.2.0.

## Planned gates

- [x] Previous milestone 7293a06 passed x86/x64 CI and two-import audit.
- [x] Multidevice candidate 423a70a passed x86/x64 CI.
- [x] Reading-semantics candidate 17cbfb9 passed x86/x64 CI.
- [x] Extended diagnostic CI passed at 2972f1e on x86/x64.
- [x] Implement standalone GameInput test utility (source and documentation).
- [x] Diagnostic build/list/watch passed CI at 7293a06.
- [ ] Physical diagnostic testing.
- [x] Implement separate logical XInput slot state, timestamps, sequences and output routing.
- [x] Mocked four-slot regression tests passed CI at 7293a06.
- [x] Implement separate GameInput device identities and reading objects in opt-in mode.
- [x] Implement opt-in enumeration and explicit-device routing for up to four connected XInput slots, preserving legacy default.
- [x] Simulated multidevice GameInput API tests passed at 423a70a.
- [x] Implement immutable reference-counted readings in opt-in mode; current/next can omit device filter.
- [x] Ordered observed history, retained snapshots, expiration and concurrent consumers passed CI at 17cbfb9.
- [x] Implement unfiltered diagnostic stream, rate metrics and CSV export.
- [x] Static runtime/diagnostic audit documented in docs/research/AUDIT_1.2.0.md.
- [x] Implement optimized synthetic service-time benchmark and real API timing modes.
- [x] Benchmark/CLI CI passed at 0a77c7f and bae9f0e; baseline reviewed in audit.
- [x] Implement empty-slot polling budget, no-new-sample fast path, history eviction and backend error fixes.
- [x] Optimization/expiry/error regression tests and benchmark passed x86/x64 at 60d0168.
- [x] Implement native graphical controller test center and test-only snapshot lifetime stress suite.
- [x] GUI build/demo smoke, memory stress, regression tests and pre-release publication passed x86/x64 at 3712825 (run 49298480606).
- [x] Reduce shared I/O lock work; add mixed read/output/status contention tests.
- [x] Latest lock-scope changes and mixed contention passed x86/x64 CI at 20aba04 (run 49300823885).
- [x] Scoped pre-RC review and benchmark comparison documented in docs/research/PRE_RC_REVIEW.md.
- [x] Add PE architecture/exports and pinned stable ABI header checks; redesign native controller panel.
- [x] ABI gate, PNG render, GUI smoke and publication passed x86/x64 at b29b6db (run 49303988963).
- [x] Prepare named RC1 metadata, immutable publication workflow and release notes; no runtime changes from reviewed dev engine.
- [x] Full RC1 CI passed and all six v1.2.0-rc1 assets published at b29b6db.
- [ ] Validate graphical interaction and hardware under Windows/Wine later.
- [x] Address scoped software audit findings A01/A03/A05/A06 and snapshot ownership stress; physical identity, full COM and hotplug remain outside this milestone.
- [ ] Physical acceptance of routing and identity limitations (A04).
- [ ] Measure real API latency with USB/Bluetooth hardware and controlled physical input-to-display lag.
- [ ] Verify device enumeration, simultaneous inputs and independent vibration with real controllers.
- [ ] Compare against stable 1.1.0 in controlled games and record regressions.

The DLL exposes one legacy virtual device by default, or up to four connected fixed-slot devices when GAMEINPUT2XINPUT_MULTIPAD=1. The previous milestone passed CI: https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49287856532 . Slot indices are not physical identities. Tests must verify the legacy selection behavior and subsequent multidevice API changes. See [GAMEINPUT_TEST.md](docs/compatibility/GAMEINPUT_TEST.md).
