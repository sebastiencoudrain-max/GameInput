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

Added QPC microbenchmark with warmup, mean and p50/p95/p99/max, success/unsuccessful calls separated; optimized synthetic implementation benchmark plus real API modes in the standalone tool. See [INPUT_LATENCY.md](INPUT_LATENCY.md). Benchmark is informational; correctness checks remain mandatory.

No runtime behavior change is made by this audit/measurement commit. Resolve high-priority correctness issues that are in 1.2.0 scope and review measurable regressions before promoting it. Real USB/Bluetooth and game/display tests remain outstanding.
