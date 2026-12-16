# GameInput unified — 0.1.0-beta.2

**Experimental installable beta, not a stable replacement.** One `gameinput.dll` with common GameInput v0/v1 COM facade and exactly one selected backend per process. Existing XInput 1.5.0 and SDL3 POC 0.7 remain separate unchanged reference implementations.

## Installation & configuration

Choose the archive for the game's executable architecture (x64 or x86). Back up the existing game-local DLL and INI. Copy `gameinput.dll` and `gameinput.ini` beside the actual game EXE; retain the usual Wine/Proton `gameinput=n,b` override where needed. Never install to System32. Default XInput:

```ini
[Backend]
Mode=XInput

[SDL3]
ShareSDL=0

[Logging]
Enabled=1
```

For SDL3 choose `Mode=SDL3` and copy the matching **SDL3.dll** (pinned 3.4.22) beside gameinput.dll. XInput mode does not load or require SDL3.dll. SDL3 requests without the matching local library, or invalid `Auto`/`Hybrid` values fail explicitly. No silent fallback or hot switching. INI is relative to the DLL, not current working directory. Successful mode selection is fixed until process exit. The optional ShareSDL=1 is only for a compatible already initialized same-module SDL owner; it is experimental. The optional 256 KiB log is gameinput-unified-PID.log; restore previous DLL/INI on failure.

## Architecture and limitations

- Facade derived from the exact pinned SDL3 POC 0.7 history/callback v0/v1 facade, kept separately here for review; the SDL3 subtree is unchanged. The shared portable interface from beta.1 drives either the real SDL3 port or XInput adapter with one worker and immutable readings/epochs. No claim of full GameInput API coverage.
- XInput dynamically resolves XInputGetState/SetState from Windows system directory (1.4, 1.3, 9.1.0). SDL calls use MSVC delay imports, resolved explicitly only after admission of the exact game-local SDL3.dll; mismatching already-loaded SDL module refused. No SDL code on the XInput execution path. SDL SDK and import library are only build dependencies until SDL mode is selected.
- Four logical XInput slots, no false vendor/product IDs or physical identity claims; current beta COM behavior is inherited from SDL3, not identical to stable XInput 1.5 (e.g. configuration/profile, identity and polling/journal semantics). XInput output preserves legacy four-to-two motor mixing at facade; SDL uses four separate channels where available. Owner polls every 8 ms; pulses bounded 250 ms, expire on owner polls. No guarantee of sustained vibration or stop after process kill; explicit stop/owner shutdown. Sticky mode and pinned DLL until process exit; diagnostic exports GameInputUnifiedPump and GameInputUnifiedShutdown, not required by the game. Existing SDL lifecycle limitations apply.
- No hybrid/automatic fallback, guide button, directinput, unsupported SDK methods or physical correlation introduced in this beta. No service-specific workaround or dependency.

## CI / verification

Windows x86/x64 builds with official archived SDK clients, priority tests for default/explicit XInput with no SDL3.dll, invalid INI and missing SDL failure, injected two-slot fixture (separate non-shipping DLL), SDL3 actual virtual gamepad autonomous SDK regression (both v0 and v1). The previously synchronized dedicated pipelines still build and test independently. CI artifacts contain only the production-beta runtime, sidecar, optional SDL dependency and reports/checksums; no fixture DLL or test injection. Real game/Proton/hardware tests are separate from CI; prior specialized validations do not transfer automatically to this unified DLL.

Next: validate beta.2 separately in RENNSPORT with both modes, compare differences against 1.5.0 and POC 0.7. Then beta.3 explicit automatic selection; later hybrid only after identity and routing proof.
