# 1.3.0 pre-RC stabilization audit — 2026-12-14

Scope: dev, project subset of GameInput on Windows x86/x64. This is a static review plus targeted regression evidence, not a proof of leak freedom, full COM conformance or physical compatibility. No RC is authorized by this document.

## Findings and changes

- The previous AixLog global stream adapter kept a map of buffers indexed by thread ID indefinitely and shared mutable metadata across individual stream operations. Its constructor redirected std::clog. With transient caller threads, retained state could grow and concurrent records could carry mixed metadata. This is a code-review finding, not a measured production leak.
- Replaced the adapter in the DLL with game_logging::Logger (b200932 / 6dc9126), with one local stream and metadata per record and serialized sink delivery. Severity is checked before formatting; a failing sink is isolated. The vendor header, existing console formatting and rotating sink are retained. The DLL no longer invokes AixLog::Log::init or LOG. No new runtime exports or dependencies intended; audit gates must confirm on the exact new binary.
- Added 8192 unique records across 256 transient thread lifetimes, severity rejection before formatting, failing-sink isolation, unchanged clog stream buffer test (22c12c4).
- Added actual DLL integration regression (295cc95): two independent installations, one Unicode path, unrelated working directory with a conflicting INI, 40 alternating unloadable loads plus one environment override, mode verified through NoEnumeration semantics, local logs only, module unmapping verified. No physical controller required; autonomous pin behavior remains covered by the existing dedicated test.
- CI 49326919007 failed on both architectures at GUI compilation, MSVC C2360 (local bodyStyle declaration crosses switch labels). Fix 2c760d2 scopes WM_CREATE; retest required. This is separate from DLL functionality.

## Existing evidence

CI 49326161176: x86/x64 build and test jobs passed including the import and export/ABI gates. Release publication failed separately. Header blob SHA remains 61df6a8df861a151b71cfe77463240c98b38e155. Expected runtime direct imports KERNEL32.DLL and XINPUT1_4.DLL; expected exports GameInputCreate, plus _GameInputCreate@4 alias on x86. Exact post-fix artifact must be revalidated.

CI 49326919007: prior to its GUI compilation failure, both jobs passed:
- 10,000 topology cycles;
- 50,000 callback lifecycle cycles and 8,000 transitions / 4,096 subscription lifecycles;
- 200,000 concurrent snapshot acquisitions, held snapshot stability and 100 owner teardown cycles; liveSnapshots returns to zero for explicitly owned instances, cache/journal bounded;
- 80,000 reads, 40,000 simulated rumble commands and 20,000 status calls;
- 200 palette/DC ownership cycles, GDI count 2 before and 2 after on both architectures.

These are scoped checks, not process-wide heap profiling or a long-running game leak measurement.

## Lifetime and lock ordering

Backend I/O mutex precedes callback registry mutex on enqueue/register. Callback dispatch is outside both locks; deferred snapshot drops occur after I/O unlock. The legacy nextMutex precedes backend I/O mutex, with no observed reverse acquisition in the reviewed paths. Idle monitor releases its mutex before scanning and callbacks; Wake is outside backend/registry locks. Same-registry callback waits are refused. User callbacks can still introduce external lock cycles; blocked callbacks and client code lifetime remain the caller's responsibility. Logger has its own sink mutex; production sinks do not invoke game APIs. The rotating sink serializes file operations; no reverse callback into backend. Console/file I/O is synchronous and may block the caller at a log site. Legacy mode remains default and ordinary module unload requires no outstanding calls or client references.

Autonomous production mode intentionally pins the DLL and retains its singleton until process exit; it is not an unloadable mode and does not implement full COM lifetime. Explicit test owners stop/join outside the loader lock. Client snapshots must not survive their owning instance/module. Existing limitations (synchronous approximation of async enumeration, bounded callback queues/history, incomplete GameInput methods and device identity) remain.

## Performance review

CI 49326161176 (before logger change), synthetic 20,000-call mean/P99 in microseconds, logging disabled, separate hosted machines:

| Scenario | x64 | x86 |
|---|---:|---:|
| Legacy filtered unchanged | 0.078 / 0.200 | 0.115 / 0.200 |
| Multi filtered unchanged | 0.085 / 0.100 | 0.107 / 0.200 |
| Multi unfiltered unchanged | 0.122 / 0.200 | 0.150 / 0.200 |
| Multi filtered changed | 0.184 / 0.300 | 0.231 / 0.300 |
| Multi unfiltered changed | 0.225 / 0.400 | 0.278 / 0.400 |
| Multi next changed | 0.324 / 0.400 | 0.408 / 0.500 |

Compared with the earlier baseline in HOTPLUG_PERFORMANCE.md, some synthetic values increased; shared-runner variability prevents attribution or declaring a regression-free build. Do not equate service time with input-to-display latency. New logger effect under contention and with actual disk logging remains to be measured; the existing benchmarks disable logging. Do not optimize the polling path based solely on these numbers.

## RC gates outstanding

1. Exact dev revision passes both architecture jobs, including new logging and DLL-local configuration tests, GUI smoke, GDI checks, export and dependency gates.
2. Review exact-revision benchmark reports and record known limitations. No whole-process leak proof is claimed.
3. Review CI publication permissions and verify candidate archives, hashes and source identity; no promotion of master.
4. Prepare named 1.3.0-RC1 and separate maintenance branch only after the above. Physical Windows/Proton controller, DPI and graphical acceptance remains deferred, as requested by maintainer.

## Runtime baseline verification before named RC1

CI 49327650685, commit 2c760d2: both Windows jobs and development publication succeeded. The new logger tests passed 8,192 records and 256 thread lifetimes; the DLL integration test passed all 41 load/unload cycles with separate INIs and logs, Unicode path, unrelated working directory and environment precedence. GDI counters were 2 before and 2 after on both architectures. GUI smoke and ABI/import audits passed; the expected two imports and pinned ABI header were preserved. Synthetic mean/P99 (us, logging disabled, shared runners):

| Scenario | x64 | x86 |
|---|---:|---:|
| Legacy filtered unchanged | 0.055 / 0.100 | 0.102 / 0.200 |
| Multi filtered unchanged | 0.069 / 0.100 | 0.114 / 0.300 |
| Multi unfiltered unchanged | 0.090 / 0.100 | 0.167 / 0.200 |
| Multi filtered changed | 0.146 / 0.200 | 0.257 / 0.400 |
| Multi unfiltered changed | 0.171 / 0.200 | 0.305 / 0.400 |
| Multi next changed | 0.228 / 0.300 | 0.482 / 0.600 |

The named candidate is built again with its own version metadata and packaging gate. This is not a physical acceptance result or an isolated logger-overhead measurement.
