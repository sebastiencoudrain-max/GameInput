# GameInput unified — 0.1.0-beta.4

**Experimental beta: simultaneous XInput and SDL3 inventory with conservative ownership.** One gameinput.dll, common GameInput v0/v1 COM facade. Stable GameInput2XInput 1.5.0 and specialized SDL3 POC 0.7 remain unchanged. Beta.3 Auto selected each priority successfully in maintainer-reported RENNSPORT tests. Physical beta.4 validation is pending.

## Installation & configuration

Use the archive matching the game's actual EXE architecture (x64 or x86). Back up the existing game-local DLL and INI. Copy **gameinput.dll, SDL3.dll (3.4.22) and gameinput.ini** beside the game EXE; retain the usual Wine/Proton gameinput=n,b override where needed. Never install to System32.

The supplied configuration selects Hybrid with XInput primary:

```ini
[Backend]
Mode=Hybrid
Priority=XInput,SDL3
Fallback=true

[Hybrid]
ManualOwnership=false
PrimaryExclude=none
SecondaryInclude=none

[SDL3]
ShareSDL=0

[Logging]
Enabled=1
```

- **Hybrid** initializes both providers and observes both on one owner thread. Both must initialize; Fallback is ignored. The first entry in Priority is the owner of all visible controllers by default. The other provider is observed and logged, not exposed or sent vibration. Swap Priority to SDL3,XInput to test the other owner. This is intentionally conservative: equal VID/PID, names, instance IDs, slot numbers or sampled input are not physical identity evidence. Even a healthy but empty primary does not automatically expose ambiguous secondary devices.
- **Auto** retains beta.3 behavior: tries the first backend at startup, and only if initialization fails and Fallback=true attempts the second. A healthy empty inventory is success. No simultaneous providers or runtime switching. Invalid priority/fallback fails explicitly. In Hybrid and Auto, Priority must contain the two distinct backend names; case and surrounding whitespace are ignored.
- **XInput** or **SDL3** forces one backend. Priority, Fallback and Hybrid options are ignored. Missing INI defaults to XInput. XInput alone needs no SDL3.dll. SDL3 or Hybrid requires the matching local SDL3.dll; the DLL is delay-loaded only when required. ShareSDL=1 is experimental and requires compatible same-module SDL already initialized on the caller main thread.
- Selection is immutable for a process. Do not edit the INI while the game is running; restart after changes.

### Experimental manual ownership (controlled fixture / research only)

ManualOwnership=true enables an explicitly asserted, session-local partition. PrimaryExclude lists native IDs to suppress from the first provider; SecondaryInclude lists native IDs to publish from the other provider. 'none' is empty. IDs are decimal, nonzero, unique; at most 16 per list. At least one included secondary is required; excludes may not outnumber includes. Missing IDs or incomplete initial inventory reject the partition and retain conservative primary-only visibility. These IDs are NOT persistent hardware identities and cannot safely be guessed or reused across processes. Do not enable this on real hardware without independently establishing the current mapping; there is no automatic correspondence proof. Any observed native connection, generation or inventory completeness change revokes manual ownership for the rest of the process; stops are retried before primary-only routing is restored. Undetectable native slot reassignment remains a limitation. Each published logical ID/epoch routes to exactly one backend; no cross-provider vibration broadcast.

## Diagnostics

gameinput-unified-PID.log records backend attempt/selection, hybrid inventory counts, completeness, partition and owner routes (bounded 256 KiB). Heartbeats split read failures into no_reading, old_reference, missing_device, stale_frame and other. no_reading can indicate that there is no newer reading (not necessarily a hardware error); no artificial repeated snapshots are generated. Counts describe instrumented cached read/find calls, not every unsupported API call. Diagnostic export GameInputUnifiedGetBackend(UINT32*): 0/S_FALSE = not active; 1 = XInput; 2 = SDL3; 3 = Hybrid. Pump/shutdown diagnostic exports remain.

## Architecture and limitations

Common facade derives from pinned SDL3 POC 0.7 v0/v1 runtime, with beta.1 value contract. XInput legacy four-to-two motor mixing is applied only to XInput-owned routes; SDL uses four channels where supported. Owner polls every 8 ms; pulses bounded 250 ms, explicit stop and shutdown; no guaranteed autonomous stop after process kill. XInput VID/PID unknown. No full GameInput API conformity, DirectInput, automatic physical deduplication, runtime hot switch, or new production release claimed. Generic DLL is independent of the private Batocera Bluetooth priority service.

CI: portable hybrid policy tests and x86/x64 isolated Windows fixture tests with real SDL virtual input and synthetic XInput, plus all beta.3 regression probes and independent specialized builds. Fixtures are never shipped. Physical RENNSPORT/Proton testing remains separate.

Next: validate both conservative primary orders on the arcade cabinet, compare heartbeat counters, and pursue independent physical identity/correlation before enabling automatic mixed ownership.
