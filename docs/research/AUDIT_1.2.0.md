# 1.2.0 static audit / Audit technique

Reviewed baseline: 2972f1e42681eb4b26d3a4c509ea4efc5897d79f; full existing CI passed x86/x64 in [run 49290907334](https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49290907334). Review scope: dllmain.cpp, xinput_slots.h, input math/conversion behavior, diagnostic, mock tests and packaging. This is source inspection plus existing CI evidence, not formal verification, sanitizer execution or a physical test.

## Findings and stabilization priorities

| ID | Priority | Finding | Action / acceptance |
|---|---|---|---|
| A01 | High | Unfiltered multi reads poll all four slots on every current/next request under one shared lock. Disconnected slots can be slow in some XInput/Wine implementations. Next reads also scan a 64-entry journal, even when nothing changes. | Measure first with optimized synthetic and real API timing; consider bounded empty-slot polling and a no-new-sample fast path, with reconnect and ordering tests. No arbitrary cache delay introduced yet. |
| A02 | High | Snapshot lifetime is reference-counted; the journal retains 64 plus up to four latest cache entries. Caller-held samples can grow without a library-imposed limit if callers never Release. Device and GameInput references are still no-ops; static lifetime is relied upon. | Verify repeated allocation/free and unload with diagnostic and memory tooling. Full COM/device ownership is a separate planned milestone; no complete COM guarantee. |
| A03 | High | A quiet slot's latest snapshot can remain a valid reference after journal eviction; GetNextReading may silently skip observations that are no longer retained. Journal insertion order may differ from observation order when status or rumble previously polled a slot. | Track evicted observations per slot and define conservative reference-expiry rules; add focused tests before release. |
| A04 | High | XInput slots identify logical ports, not physical devices. An unplug/replug between polls can go undetected; output can target a replacement at the same slot. Polling while sending rumble cannot make identity atomic. | Controlled reconnect/routing tests; document limitation and defer physical identity/hotplug design. |
| A05 | Medium | Poll and output functions share one mutex, and error logging may perform I/O while holding it. Logging can affect tail latency. | Benchmark logging disabled for baseline, repeat enabled under controlled conditions; review lock scope and avoid I/O under lock in later fixes. |
| A06 | Medium | All non-successful XInputGetState results are treated as unavailable; unexpected backend errors are not distinguished from disconnect in multi mode. | Add error categorization and mock tests without exposing stale input. |
| A07 | Medium | Multi-mode callback registration is one-shot and no-enumeration returns success without persistent registration. Previous/temporal readings, raw APIs and advertised capabilities are only partially implemented. | Maintain explicit limitations; do not imply full native GameInput support. Hotplug/API work remains outside this milestone. |
| A08 | Medium | Diagnostic inventory is initial enumeration only, and the stream is polling-based. Read count is not actual controller polling rate. Unregister unsupported means process-exit cleanup by design. | New API timing and controlled test instructions; no physical success inferred from CI. |
| A09 | Medium | Existing CI tests run without physical devices and validate a legacy ABI. Hosted timing is noisy and does not include Wine/Proton hardware or display. | Retain import audit, correctness tests and benchmark reports; no absolute hosted timing failure threshold until repeatable baseline established. |

## Latency work in this milestone

Added QPC microbenchmark with warmup, mean and p50/p95/p99/max, success/unsuccessful calls separated; optimized synthetic implementation benchmark plus real API modes in the standalone tool. See [INPUT_LATENCY.md](../development/INPUT_LATENCY.md). Benchmark is informational; correctness checks remain mandatory.

No runtime behavior change is made by this audit/measurement commit. Resolve high-priority correctness issues that are in 1.2.0 scope and review measurable regressions before promoting it. Real USB/Bluetooth and game/display tests remain outstanding.

## Stabilization iteration 1

Baseline benchmark run [49291960732](https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49291960732) passed x86/x64. The optimized synthetic mean/P99 (microseconds) for x64 were legacy 0.079/0.100, filtered unchanged 0.080/0.100, four-slot unchanged 0.102/0.200, four-slot changed 0.201/0.300 and next changed 0.286/0.400. x86 means/P99 respectively 0.093/0.100, 0.110/0.200, 0.126/0.200, 0.247/0.300, 0.356/0.400. These are service-time samples with mock hardware. Actual no-controller CI calls cost approximately 20 us for one direct XInput call and 73–77 us mean for unfiltered four-slot scans (all calls unsuccessful). This supports targeting unnecessary empty-slot calls rather than delaying live input.

- A01: implemented a 100 ms retry interval for known-disconnected slots only in unfiltered multi-mode current/next requests, plus no-new-sample journal fast path. Explicit device reads, status, enumeration and rumble retain immediate polling. A newly connected previously empty slot can be discovered up to one retry interval later by unfiltered reads, plus scheduling/polling delays. Active slot input is not deliberately delayed. Deterministic fake-clock tests assert poll counts; benchmark reports counts as well as time. Timing comparisons remain informational.
- A03: per-slot conservative eviction watermark checked after capture; a retained quiet reference no longer silently crosses a known evicted newer sample. Filtered requests ignore other slots' watermark. A cached-but-evicted sample may conservatively cause resync. Uncaptured intermediate packets and late capture after status/output polls remain limitations, not a lossless history guarantee.
- A06: explicit reads distinguish unplugging from other Win32 errors. Unfiltered reads continue with healthy slots; if none can be read, propagate the first unexpected backend error. Allocation failures always propagate.
- A02/A04/A05 remain open (memory stress, hardware identity limits, lock/log scope). No physical tests are required to continue development; record them later in the controlled validation phase. No change to stable 1.1.0 or default legacy reading path.

## Stabilization iteration 2

60d0168 passed x86/x64 CI. Added test-only snapshot lifetime instrumentation and a 200,000-acquisition four-thread stress test with bounded cache ownership and 100 teardown cycles. Internal cache retains/releases no longer invoke logging, and one-time log flags avoid atomic exchange once set. This reduces unnecessary work under the shared lock; external API logging and hardware I/O remain potential contention sources. No full COM lifetime or sanitizer proof is claimed. GUI added for later controlled hardware tests. New CI pending.

## Stabilization iteration 3

GUI, snapshot stress and release publication passed x86/x64 at 3712825 (run [49298480606](https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49298480606)). A05: legacy conversion uses a local copy after unlocking I/O; legacy transition and rumble-error diagnostics collect data under the lock but emit it afterward. The multi-mode read path defers releasing evicted owning references until after unlocking, including early-return paths, with bounded local storage. Backend calls, slot state, output selection, journal edits and reference acquisition remain serialized to protect routing and lifetime. Log lines from concurrent operations may now appear out of order. Legacy GetNextReading still holds its own cursor mutex around GetGamepadState; full lock partitioning and asynchronous backend I/O are deliberately not introduced. This is a conservative lock-scope reduction, not a measured physical latency gain.

Mixed contention test runs four readers, one output worker and one status worker (80,000 filtered reads, 40,000 output/stop calls, 20,000 status calls), asserts no overlapping mock backend calls, per-slot data and output counts, zero final motor states and snapshot reclamation. CI and timing reports pending for this revision. A02 snapshot lifetime stress passed in previous CI, not a full COM/leak/sanitizer proof. A04 physical identity limitation and hardware validation remain open. Next: final scoped non-regression review and RC packaging; keep 1.1.0 stable and physical tests separate.

## Stabilization iteration 4 — pre-RC

20aba04 passed x86/x64 mixed contention and prior gates. See [PRE_RC_REVIEW.md](PRE_RC_REVIEW.md) for measured benchmark comparisons, retained limitations and the new architecture/export/ABI verification. The present revision does not modify the DLL engine. New GUI and ABI checks require CI validation; no stable promotion.
