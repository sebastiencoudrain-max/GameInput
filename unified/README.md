# GameInput unified — 0.1.0-rc.3

**Release candidate for physical testing, not a production release.** Common GameInput v0/v1 COM facade, XInput and pinned SDL3 3.4.22. The independently maintained stable GameInput2XInput 1.5.0 and specialized SDL3 0.7 remain unchanged. The beta.4 conservative hybrid is the previously tested baseline; RC1 adds observation and opt-in experimental adaptive ownership. Simulation/CI acceptance is not physical certification.

## Installation

Use the archive matching the actual game EXE architecture (x64/x86). Back up the preceding game-local DLL and INI. Copy gameinput.dll, SDL3.dll and gameinput.ini beside the game EXE, preserve the Wine/Proton gameinput=n,b override when needed. Never install to System32. See [French physical acceptance checklist](TEST_RC3_FR.md).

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
PulseMs=250
```

- **Hybrid**: both providers initialize and poll on the same owner thread; both are required. The first entry in Priority is the default visible owner. Fallback is ignored for Hybrid. All secondary inventory that has no explicitly admitted route is hidden from the game.
- **Auto**: exclusive first-success startup selection; a healthy empty inventory does not cause fallback. Only startup failure and Fallback=true permits trying the second. No hot-switch in Auto.
- **XInput / SDL3**: force the selected provider. Missing INI defaults to XInput. XInput alone needs no SDL3.dll; SDL3 and Hybrid need the matching local DLL. ShareSDL=true (or 1) is an experimental same-module SDL owner option. Configuration is immutable for a process; restart between changes.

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

## RC2 — targeted hardening

- XInput samples active slots and transient failures every owner tick (8 ms); only slots confirmed disconnected are backed off for 100 ms. First full probe is immediate; reconnect is observed at the next eligible tick. This is a reduced number of calls, not a measured physical CPU/latency gain.
- In exclusive XInput and conservative hybrid with XInput primary (Off/Observe, no manual ownership), an incomplete scan can publish an already committed lease's **successfully sampled current** reading. An unavailable or observed-disconnected lease cannot return a cached current sample. New arrivals/departures wait for a complete inventory. History retains real previous samples; no synthetic releases or fabricated frames. No new motor start during incomplete inventory; explicit stop remains allowed on a valid lease. A failed motor stop, manual or adaptive ownership retains the fail-closed barrier. No SDL3 per-device partial freshness claim.
- `Logging.Enabled` and `SDL3.ShareSDL` accept true/false or 1/0, case-insensitive; missing/invalid logging defaults enabled, missing/invalid sharing defaults disabled. `Rumble.PulseMs` accepts 1–1000; invalid/missing values use 250. No automatic rearm or unbounded held vibration; changing pulse length requires restart.
- SDL3 pin, both backend selection policies, correlation thresholds, manual/adaptive transfer barriers and ABI are unchanged.

## Diagnostics

gameinput-unified-PID.log records inventories, routes, partition, adaptive planned count and stop_pending, correlation candidates (native ID/epoch, matches, distinct, confirmed), temporal topology hints and heartbeat. Correlation reports rate-limited to one per second. Candidate statistics are bounded; absence of a log entry is not proof of no input. Heartbeat errors excludes no_reading (normal absent new reading); legacy_errors is errors + no_reading; old_reference, missing_device, stale_frame, other remain distinct; partial_frames counts incomplete polls. API return values unchanged. GetBackend diagnostic returns 1 XInput, 2 SDL3, 3 Hybrid. Explicit diagnostic pump/shutdown remain.

## Limitations and CI

One common facade, owner poll 8 ms; pulses bounded to configured 1–1000 ms (default 250), XInput four-to-two output mix and SDL distinct four channels where supported. No guaranteed output stop after process kill; native slot reassignment invisible to backend remains a limitation. No full Microsoft GameInput conformance, DirectInput, other games or physical validation implied. No dependency on private service mechanisms. CI uses portable deterministic simulated clocks and independent archived SDK probes; Windows hybrid tests use actual SDL virtual gamepads and isolated synthetic XInput DLL fixture (never shipped). No release tag or stable promotion is automated by this branch.

## RC3 callback lifecycle

The unified facade now uses its own registry without changing the pinned SDL3 source. v0 UnregisterCallback respects the supplied microsecond timeout, including zero; timeout returns false and retains an inactive token for retry. v1 UnregisterCallback waits for the admitted invocation to complete. Unregistration inside a callback returns false without changing registration; StopCallback is the nonblocking operation for callback code. Stopping does not release the registered token. Successful unregistration outside callbacks is the context lifetime barrier; final COM Release cancels the scope, but does not wait for already executing user code, and cannot manage game-owned context memory. Callbacks still run on the existing serialized owner worker. No separate callback thread or routing changes. CI exercises gated concurrent delivery through both archived SDKs and the portable registry. Physical acceptance pending.

## RC3 follow-up — freshness and output cancellation

- Temporal reads retain access to real journaled changes. An unavailable/disconnected logical generation cannot extrapolate its last known reading beyond its final successful poll, even if a different device is still freshly readable. Held/unchanged inputs from a currently confirmed device remain valid; no synthetic history samples are added. Adjacent reads still navigate genuine journal entries. This is a conservative compatibility policy, not full reconstruction of unknown intervals; reads still require a non-stale published frame.
- XInput retries a failed zero-motor command at the next owner poll, without waiting for the original pulse deadline. A failed start is also potentially effective and requires cleanup. Pending failed stops block new starts, including on another slot in the same frame; a successful scan after retry re-enables output. Hybrid uses its existing stop barrier for provider output errors and may stop other **owned** outputs conservatively before restoring routing. Explicit stops are drained before starts on the owner. No commands are sent to a known disconnected lease; no guarantees after process kill or a blocked owner thread. The default 250 ms pulse and INI range are unchanged.
- Persistent `unavailable` is still incomplete, not a confirmed physical disconnect. No automatic quarantine or fabricated departure after a timer: this remains an open policy decision requiring explicit tests of uncertainty, manual/adaptive routing and failed motor stops. No rearm/continuous rumble until per-generation activity is validated.
