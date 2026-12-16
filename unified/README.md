# GameInput unified — 0.1.0-beta.3

**Experimental beta: automatic or manual exclusive backend selection.** One `gameinput.dll`, GameInput v0/v1 common COM facade, exactly one active backend in a process. Stable GameInput2XInput 1.5.0 and specialized SDL3 POC 0.7 remain unchanged. The preceding beta.2 is the accepted manual-mode gameplay baseline; this new beta requires its own real game tests.

## Installation & configuration

Use the archive matching the game's EXE architecture (x64 or x86). Back up the existing game-local DLL and INI. Copy `gameinput.dll` and `gameinput.ini` beside the actual game EXE; retain the usual Wine/Proton `gameinput=n,b` override where needed. Never install to System32.

The supplied configuration selects Auto:

```ini
[Backend]
Mode=Auto
Priority=XInput,SDL3
Fallback=true

[SDL3]
ShareSDL=0

[Logging]
Enabled=1
```

- **Auto** attempts the first backend at startup. Only if its **initialization** fails and `Fallback=true` will it try the second. Priority must name both different backends (`XInput,SDL3` or `SDL3,XInput`). Case and surrounding ASCII whitespace are ignored. Fallback accepts true/false or 1/0. Missing Auto options default to the values above. Invalid values fail explicitly; when both attempts fail, the last startup error is returned.
- **XInput** or **SDL3** forces that backend; Priority/Fallback are ignored. Explicit modes never fall back, preserving beta.2 behavior. A missing INI defaults to XInput.
- A healthy backend with **zero controllers** is successful. Transient/incomplete reads do not trigger failover. The choice is fixed until process exit, even if controllers connect/disconnect or the INI changes. Auto does not mix backends, rank connected controllers or hot-switch.
- Copy matching SDL3.dll (3.4.22) beside gameinput.dll when SDL3 is desired. If XInput wins as first choice, no SDL import is resolved. If SDL3 fails *after* admitting the module, its loaded reference may be retained for delay-IAT lifetime; the fallback XInput runtime does not call SDL or own its input. Explicit SDL3 with missing local file fails. Explicit XInput does not load it.
- Optional ShareSDL=1 only for compatible already initialized same-module SDL owner; experimental. Log gameinput-unified-PID.log records requested mode, attempt sequence, HRESULT failures and selected backend (bounded 256 KiB).
- Diagnostic export `GameInputUnifiedGetBackend(UINT32*)`: 0/S_FALSE = not active; 1/S_OK = XInput; 2/S_OK = SDL3. Diagnostic pump and shutdown remain; no game needs these exports.

## Architecture and limitations

Common facade derives from the exact SDL3 POC 0.7 v0/v1 runtime, with shared beta.1 adapter contract. Windows CI verifies x86/x64 using independent archived SDK clients. XInput dynamically resolves system-library functions and preserves legacy four-to-two motor mixing at facade; SDL uses separate main/trigger outputs where available. Owner polls every 8 ms; pulses bounded 250 ms, explicit stop and shutdown; no guaranteed autonomous output stop after process kill. XInput VID/PID unknown, logical connection epochs not proof of physical identity. Behavior is not identical to stable 1.5 (metadata, profile/config, journal, polling). No full GameInput API conformity, DirectInput, hybrid/deduplication or hot switching claimed. No dependency on private service mechanisms.

## CI / verification

Portable policy tests cover priority permutations, successful first startups (including empty inventories), fallback on failure, disabled fallback, invalid options and failure propagation. Windows tests cover native XInput without SDL, explicit/manual modes, Auto both priority orders, actual missing dependency, fixture-only XInput failure/empty inventory, sticky selection after INI edit, both failures, disabled fallback, independent SDK v0/v1 and real SDL virtual input/callback probes. Test fixtures never ship in the production-beta package. Real games/Proton/hardware tests remain separate.

Next: validate Auto with both priorities in RENNSPORT; hybrid ownership and duplicate detection only after identity/correlation validation.
