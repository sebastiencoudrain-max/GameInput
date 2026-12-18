# GameInput unified — 0.1.1-rc.1

**Maintenance candidate based on stable 0.1.0.** Published reading state and reporting are isolated to improve maintainability; diagnostic formatting and version identity are tested. Backend selection, default INI, ABI, rumble modes and upstream pins stay unchanged. Stable 0.1.0 remains the recommended release; its acceptance covers RENNSPORT on Batocera 44/Proton only. The new candidate requires independent regression testing. Simulation/CI acceptance is not physical certification.

## Installation

Use the archive matching the actual game EXE architecture (x64/x86). Back up the preceding game-local DLL and INI. Copy gameinput.dll, SDL3.dll and gameinput.ini beside the game EXE, preserve the Wine/Proton gameinput=n,b override when needed. Never install to System32. See [Current French physical acceptance checklist](TEST_FR.md).

## Configuration

```ini
[Backend]
Mode=Hybrid
Priority=XInput,SDL3
Fallback=true

[Hybrid]
ManualOwnership=false
; Observe is diagnostic only. Adaptive + Secondary/Capabilities is experimental.
Correlation=Observe
PairedOwner=Primary
PrimaryExclude=none
SecondaryInclude=none

[SDL3]
ShareSDL=false

[Logging]
Enabled=true

[Rumble]
Mode=Pulse
PulseMs=250
HoldLivenessMs=300
HoldCapMs=30000
```

- **Hybrid**: both providers initialize and poll on the same owner thread; both are required. The first entry in Priority is the default visible owner. Fallback is ignored for Hybrid. All secondary inventory that has no explicitly admitted route is hidden from the game.
- **Auto**: exclusive first-success startup selection; a healthy empty inventory does not cause fallback. Only startup failure and Fallback=true permits trying the second. No hot-switch in Auto.
- **XInput / SDL3**: force the selected provider. Missing INI defaults to XInput. XInput alone needs no SDL3.dll; SDL3 and Hybrid need the matching local DLL. ShareSDL=true (or 1) is an experimental same-module SDL owner option. Configuration is immutable for a process; restart between changes.

### RC4 per-process overrides and SDL guard

Valid `GAMEINPUT_BACKEND=XInput|SDL3|Auto|Hybrid` and `GAMEINPUT_LOGGING=0|1|false|true` override the corresponding INI values. Unset, oversized or invalid values leave the INI setting unchanged. No environment override of ownership, sharing or Held settings. Effective settings are logged when enabled; restart to change them. Example Steam launch options: `GAMEINPUT_BACKEND=XInput GAMEINPUT_LOGGING=1 %command%`.

Before initializing its own SDL instance, the facade disables both SDL GameInput and raw GameInput hints using override priority and checks effective values. This prevents a local SDL driver from recursively requesting this DLL. Already-initialized shared SDL is never reconfigured; sharing is rejected if the effective hints are enabled, but existing driver state cannot be guaranteed. No change to SDL's XInput/HID/WGI drivers, routing or pinned library.

### Experimental Held (exclusive XInput only)

Explicitly select `Backend.Mode=XInput` and `Rumble.Mode=Held` (or Auto when XInput wins). Pulse is the default, including in the shipped Hybrid config; SDL3/Hybrid run actual Pulse even when Held is requested, and trace requested/effective mode. Unknown rumble modes fall back to Pulse. `HoldLivenessMs` 100–2000 (default 300), `HoldCapMs` 1000–600000 (default 30000); invalid values use defaults. An initial nonzero request starts the PulseMs window from submission, not the owner drain. Only delivered current reads of the precise returned generation can extend it, up to the episode's original absolute cap. Repeated/changed requests never move deadlines; identical requests and credits make no extra motor writes. After expiry, fault or incomplete inventory, the episode is locked until explicit zero is acknowledged or the native generation retires. Stops are retained separately from coalesced starts, retries retain the existing global failed-stop barrier. No automatic restart from reads, no historical credits, no physical identity, focus or abrupt-kill guarantee. A long legitimate game effect may be cut deliberately; use Pulse if this policy does not suit the game.

See the [Held research specification](https://github.com/sebastiencoudrain-max/gameinput2xinput/blob/Gameinput/unified/research/HELD_RUMBLE.md) for remaining SDL and Hybrid gates. Windows fixture tests and portable fake-clock tests do not establish physical acceptance.

### Correlation (Hybrid)

| Correlation | PairedOwner | Behavior |
|---|---|---|
| Off | Primary | beta.4 conservative inventory behavior |
| Observe (default) | Primary | correlation diagnostics only; never switches routes |
| Adaptive (experimental, opt-in) | Primary | observation, no transfer |
| Adaptive (experimental, opt-in) | Secondary | prefer the secondary for provisionally correlated pairs |
| Adaptive (experimental, opt-in) | Capabilities | prefer secondary only if it adds a supported motor channel without losing another |

Invalid option combinations fail explicitly. ManualOwnership=true is incompatible with Adaptive; former manual partition is still a controlled research facility, not evidence of physical mapping.

The correlator uses one owner clock, a 120 ms matching window and uniquely matched *changes* in digital/quantized analog state. It waits twice the window, requires at least four distinctive matches spanning 300 ms, at least three distinct non-neutral signatures, one-to-one pairing and no competing match. Idle readings and topology hints alone cannot confirm a pair. Ambiguous/unmatched changes invalidate evidence, as do incomplete inventories, native lease changes, clock regression, excessive event cardinality and 30 s without distinctive corroboration. Quantization is conservative; imperfect mappings or high-latency input may never correlate. Equal VID/PID, names, enumeration slots and epochs are not identity evidence. Even confirmed is a provisional statistical hypothesis, not proof.

Adaptive can hand off a provisionally matched pair to secondary only after both pad states are neutral for at least 150 ms and queued edges are settled. The original owner is suppressed; other primary controllers remain visible, enabling mixed routing. Stop both providers' previously issued outputs before committing changed ownership; retry failed stops and block new nonzero output. Every changed logical route receives a new lease/identity and emits normal departure/arrival events. Revert to primary on evidence loss; incomplete primary produces no fresh frame. No automatic publication of orphan/unmatched secondary or failover after primary disappearance: physical identity cannot be guaranteed across lost native generations. Games may not follow a logical reconnect; opt in only after testing. No automatic physical deduplication claimed for all possible devices and no seamless transfer claimed.

### Manual ownership (research only)

ManualOwnership=true, PrimaryExclude and SecondaryInclude accept decimal nonzero native IDs unique within each list (max 16, none empty). At least one included secondary required, exclusions may not outnumber inclusions. This is a session-local external assertion, not a mapping inferred by the DLL. Incomplete initial inventory or missing IDs rejects it; any observed topology or completeness change revokes it for the process. Do not copy fixture IDs into actual hardware INIs without independent current evidence.

## Current behavior

### Polling, partial frames and configuration

- XInput samples active slots and transient failures every owner tick (8 ms); only slots confirmed disconnected are backed off for 100 ms. First full probe is immediate; reconnect is observed at the next eligible tick. This is a reduced number of calls, not a measured physical CPU/latency gain.
- In exclusive XInput and conservative hybrid with XInput primary (Off/Observe, no manual ownership), an incomplete scan can publish an already committed lease's **successfully sampled current** reading. An unavailable or observed-disconnected lease cannot return a cached current sample. New arrivals/departures wait for a complete inventory. History retains real previous samples; no synthetic releases or fabricated frames. No new motor start during incomplete inventory; explicit stop remains allowed on a valid lease. A failed motor stop, manual or adaptive ownership retains the fail-closed barrier. No SDL3 per-device partial freshness claim.
- `Logging.Enabled` and `SDL3.ShareSDL` accept true/false or 1/0, case-insensitive; missing/invalid logging defaults enabled, missing/invalid sharing defaults disabled. `Rumble.PulseMs` accepts 1–1000; invalid/missing values use 250. Pulse has no automatic rearm; changing configuration requires restart. Held is separately opt-in and bounded (exclusive XInput only).


### Callback lifetime and cancellation

The unified facade now uses its own registry without changing the pinned SDL3 source. v0 UnregisterCallback respects the supplied microsecond timeout, including zero; timeout returns false and retains an inactive token for retry. v1 UnregisterCallback waits for the admitted invocation to complete. Unregistration from the delivery callback is always rejected without mutation, including a request concerning another token; StopCallback is the nonblocking operation for callback code. Stopping does not release the registered token. Successful unregistration outside callbacks is the context lifetime barrier; final COM Release cancels the scope, but does not wait for already executing user code, and cannot manage game-owned context memory. Callbacks still run on the existing serialized owner worker. No separate callback thread or routing changes. CI exercises gated concurrent delivery through both archived SDKs and the portable registry. Physical acceptance pending.


### Temporal freshness and motor stop policy

- Temporal reads retain access to real journaled changes. An unavailable/disconnected logical generation cannot extrapolate its last known reading beyond its final successful poll, even if a different device is still freshly readable. Held/unchanged inputs from a currently confirmed device remain valid; no synthetic history samples are added. Adjacent reads still navigate genuine journal entries. RC5 treats an exact still-current reference evicted by another device as normal end-of-stream only for forward navigation filtered to that same freshly observed generation. Global/other-device filters and previous navigation retain TOO_OLD if the reference has left the journal; no unknown gap is skipped. This is a conservative compatibility policy, not full reconstruction of unknown intervals; reads still require a non-stale published frame.
- XInput retries a failed zero-motor command at the next owner poll, without waiting for the original pulse deadline. A failed start is also potentially effective and requires cleanup. Pending failed stops block new starts, including on another slot in the same frame; a successful scan after retry re-enables output. Hybrid uses its existing global stop barrier for provider output errors and may stop other **owned** outputs conservatively before restoring routing. While that barrier is pending, the facade withholds fresh published readings even from otherwise healthy leases, for both primary priorities. Explicit stops are drained before starts on the owner. No commands are sent to a known disconnected lease; no guarantees after process kill or a blocked owner thread. The default 250 ms pulse and INI range are unchanged.

## Known limitations and acceptance

- The default Pulse mode is 250 ms (configurable 1–1000 ms, restart required), with **no automatic rearm**. A game issuing a single continuous rumble request may experience premature cutoff; try `PulseMs=1000` in a controlled comparison. XInput mixes four requested channels into two motors; SDL supports separate channels when the device supports them. No guaranteed stop after process kill, hidden slot replacement or a blocked owner thread.
- Callbacks execute on the serialized owner worker (nominal 8 ms poll cadence). Slow or blocked game callbacks can delay input polling and rumble expiry; a caller must not hold locks needed by a callback while waiting for unregistration. Use `StopCallback` inside callbacks. Successful unregistration is the lifetime barrier; final COM Release is not a barrier for an already admitted invocation. The DLL cannot own or free game callback contexts.
- Persistent `unavailable` is incomplete/uncertain, not confirmed physical disconnection. No automatic quarantine, fabricated departure or change of status after a timer. Other topology may remain withheld until the inventory is complete. A prolonged loss of published observation is diagnostic only.
- No automatic physical deduplication for every controller, no seamless handoff, no full Microsoft GameInput conformance, DirectInput or guarantee on all games. Independent RENNSPORT acceptance covers one active player at a time; it does not demonstrate simultaneous multiplayer or acceptance of this unified build.
- CI uses simulated clocks, archived SDK probes, actual SDL virtual pads and isolated synthetic XInput fixtures (never shipped). It is not hardware/Wine/Proton certification. Build CI creates artifacts only. A separate manual workflow verifies the exact source SHA and all required CI gates before publication; maintainer approval is required for stability.

## Diagnostics

gameinput-unified-PID-STARTTICK.log records inventories, routes, partition, adaptive planned count and stop_pending, correlation candidates (native ID/epoch, matches, distinct, confirmed), temporal topology hints and heartbeat. Correlation reports rate-limited to one per second. Candidate statistics are bounded; absence of a log entry is not proof of no input. Heartbeat errors excludes no_reading (normal absent new reading); legacy_errors is errors + no_reading; old_reference, missing_device, stale_frame, other remain distinct; partial_frames counts incomplete polls. API return values unchanged. GetBackend diagnostic returns 1 XInput, 2 SDL3, 3 Hybrid. Explicit diagnostic pump/shutdown remain.

Additional diagnostics: `observation unavailable` once per logical generation and gap reaching 2 s; `observation recovered` on the next successful publication; `uncertain_ms` measures that publication gap, not proven physical absence. `callback quota reached` is logged once per full-registry episode; a slow v1 unregister logs after 5 s and then at 30 s intervals while still blocked; final scope cancellation with an admitted invocation is logged. Diagnostics do not change SDK return values, cancellation behavior or route ownership.

With logging enabled, cumulative `xinput probes` and `xinput result` report raw XInputGetState codes per logical slot, count, first/last monotonic probe time and the longest observed consecutive run (sample count and span, independently maximized). Two normal codes are reserved and up to eight unexpected codes tracked per slot; further codes are counted in `overflow_samples`. A missing function is a separate counter. Snapshots at startup, every 60 s, on new anomalies (at most once per second), and explicit shutdown; the 64 MiB per-session log cap can suppress later snapshots (an explicit limit marker is written if the file is writable). No new allocation or log I/O per probe, no change to status classification. Logging disabled skips collection. A slot is not a physical identity; the times do not prove continuous failure between probes. The Hybrid stop barrier logs once after 2 s observed pending and on recovery without relaxing any stop or routing rule.

The Windows synthetic SDK probe also releases an independent COM scope during an admitted async enumeration, holds its callback context until owner completion, and checks no new callback is admitted. This is a facade regression test, not a comparison with the native Microsoft runtime.

Held remains experimental; see the scope and research gates below.

## Long-session diagnostics (schema rc5)

With logging enabled, every five seconds and at explicit shutdown, cumulative `adjacent` lines distinguish retained success/end, quiet-current end, current with other/global filter, previous, unavailable, and unknown (not in ring or current map) reference. `api_reads` counts calls to the v0 core (including v1 forwarding) and separately to v1 entry points; do not sum them to derive total calls. `history_window` reports global retained orders; `history_device` reports current logical generation, sequence (state changes including initial state), latest order, age since last change, count retained, presence of latest in the ring and whether sampled successfully on the last poll. Age is not input latency. Device IDs are session-local. No button or axis values, file paths or per-read log spam are added. Reports are aggregate snapshots rather than atomic counts across independent API counters. The per-process file name includes a start tick to avoid overwriting a reused PID; 64 MiB maximum per launch (not a total disk quota; all previous logs are retained; no automatic deletion or rotation), explicit `trace_limit_reached` marker on saturation, no automatic uploads. Logging can still be disabled with existing INI/environment options. The trace format identifier `rc5` denotes the existing schema, not the software version. A partial write stops further appends to avoid concatenating malformed records; the 64 MiB cap includes transferred bytes. Zero-byte failures receive at most one best-effort diagnostic. Shutdown summaries require explicit shutdown; an abrupt process exit may lack a final line.

## Candidate history

RC1 introduced observation and opt-in adaptive ownership; RC2 hardened per-lease partial frames, polling and configurable pulses; RC3 hardened callback lifecycle, temporal observation, motor-stop priority and review diagnostics; RC4 adds SDL recursion guard, whitelisted environment overrides and exclusive-XInput Held research; RC5 corrects quiet-current filtered traversal and adds long-session diagnostics. Detailed [changelog](https://github.com/sebastiencoudrain-max/gameinput2xinput/blob/Gameinput/CHANGELOG.md) and [integration history](https://github.com/sebastiencoudrain-max/gameinput2xinput/blob/Gameinput/INTEGRATION.md). Historical acceptance checklists remain in the repository; use `TEST_FR.md` for current testing.
