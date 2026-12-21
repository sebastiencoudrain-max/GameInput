# GameInput unified — 1.7.2-rc.1

**Candidate on top of stable 1.0.0 (still recommended):** `CreateDispatcher` (v0/v1, 1.1) and [callback registrations](#callback-registrations-12-candidate) that no longer fail with `E_NOTIMPL` (1.2), an opt-in cautious [focus policy](#focus-policy-13-candidate) (1.3, off by default since 1.4), [`GameInputInitialize` with a partial API v2](#api-v2-14-candidate) (1.4), [system buttons, battery, motion, wheels, sticks and force feedback](#devices-15-candidate) (1.5), an [SDL3 mapping file with per-device SDL diagnostics](#mappings-16-candidate) (1.6), [registration of HID controllers with a per-controller driver choice](#hid-devices-17-candidate) (1.7), and a log hint when Hybrid hides SDL3-only HID gamepads (1.7.1). 1.7.2 hardens force feedback lifecycle and adds mixed HID inventory evidence. See the [1.7.2 release notes](RELEASE_NOTES_1.7.2-rc.1.md). The 1.0.0 description below remains valid.

**Major unified release source requested by the maintainer.** Incorporates the 0.1.1 concurrency/trace hardening, evidence-only API and correlation diagnostics, configurable session metrics, offline reports and stronger SDK fixture tests. XInput, SDL3, conservative Hybrid, ABI coverage and rumble defaults remain unchanged; no claim of full Microsoft GameInput equivalence. Prior 0.1.0 acceptance is historical. On 18 December 2026 the maintainer independently reported an overall successful physical 1.0.0 acceptance in RENNSPORT on Batocera 44/Proton, and DreamWorks Shrek 2 Remastered on the same system (vibration and reconnection verified); exact runner build and individual test details were not supplied. See [game register](../docs/compatibility/GAMES.md); no general platform, API or multiplayer certification.

## Installation

For a player-first French walkthrough, use the [installation index](../docs/installer/README.md). This page remains the detailed technical reference. If a game already supplies SDL3.dll, leave it intact and use exclusive XInput.

Use the archive matching the actual game EXE architecture (x64/x86). Back up the preceding game-local DLL and INI. Copy `gameinput.dll`, `SDL3.dll`, `gameinput.ini` and (from 1.6) `gamecontrollerdb.txt` beside the actual game EXE. Never install to System32. **For Steam / Proton, add the following to the game launch options:**

```sh
WINEDLLOVERRIDES="gameinput=n,b" %command%
```

For non-Steam Wine use `WINEDLLOVERRIDES="gameinput=n,b" wine ./Game.exe`; on Batocera/UMU set the same variable in the existing per-game runner. See the [complete installation guide](INSTALL.md) and [French physical acceptance checklist](TEST_FR.md).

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
; SDL3/Hybrid: extra controller mappings (SDL_GameControllerDB format), next
; to gameinput.dll. The package ships the community gamecontrollerdb.txt.
; Only platform:Windows lines apply. Empty: SDL built-in mappings only.
MappingsFile=gamecontrollerdb.txt
; Write controllers received as HID to [SDL3Devices] below (true/false).
RegisterDevices=true

[Logging]
Enabled=true
MaxFileMiB=64
HeartbeatMs=5000

[Input]
; Ignore (default): always deliver input. Honor (optional): follow the game's
; SetFocusPolicy request (controller at rest and rumble stopped in background).
FocusPolicy=Ignore
; SDL3/Hybrid: also present wheels, arcade/flight sticks and other controllers
; that SDL does not recognise as gamepads (false: gamepads only).
Joysticks=true

[Wheel]
; Set true if the pedals read pressed when released.
InvertPedals=false

[Rumble]
Mode=Pulse
PulseMs=250
HoldLivenessMs=300
HoldCapMs=30000

[SDL3Devices]
; Filled automatically (SDL3/Hybrid): VID:PID=hidapi|directinput ; name. See below.
```

- **Hybrid**: both providers initialize and poll on the same owner thread; both are required. The first entry in Priority is the default visible owner. Fallback is ignored for Hybrid. All secondary inventory that has no explicitly admitted route is hidden from the game.
- **Auto**: exclusive first-success startup selection; a healthy empty inventory does not cause fallback. Only startup failure and Fallback=true permits trying the second. No hot-switch in Auto.
- **XInput / SDL3**: force the selected provider. Missing INI defaults to XInput. XInput alone needs no SDL3.dll; SDL3 and Hybrid need the matching local DLL. ShareSDL=true (or 1) is an experimental same-module SDL owner option. Configuration is immutable for a process; restart between changes.

### RC4 per-process overrides and SDL guard

Valid `GAMEINPUT_BACKEND=XInput|SDL3|Auto|Hybrid` and `GAMEINPUT_LOGGING=0|1|false|true` override the corresponding INI values. Unset, oversized or invalid values leave the INI setting unchanged. No environment override of ownership, sharing or Held settings. Effective settings are logged when enabled; restart to change them. Example Steam launch options: `GAMEINPUT_BACKEND=XInput GAMEINPUT_LOGGING=1 %command%`.

Before initializing its own SDL instance, the facade disables both SDL GameInput and raw GameInput hints using override priority and checks effective values. This prevents a local SDL driver from recursively requesting this DLL. Already-initialized shared SDL is never reconfigured; sharing is rejected if the effective hints are enabled, but existing driver state cannot be guaranteed. No change to SDL's XInput/HID/WGI drivers, routing or pinned library.

### Experimental Held (exclusive XInput only)

Explicitly select `Backend.Mode=XInput` and `Rumble.Mode=Held` (or Auto when XInput wins). Pulse is the default, including in the shipped Hybrid config; SDL3/Hybrid run actual Pulse even when Held is requested, and trace requested/effective mode. Unknown rumble modes fall back to Pulse. `HoldLivenessMs` 100–2000 (default 300), `HoldCapMs` 1000–600000 (default 30000); invalid values use defaults. An initial nonzero request starts the PulseMs window from submission, not the owner drain. Only delivered current reads of the precise returned generation can extend it, up to the episode's original absolute cap. Repeated/changed requests never move deadlines; identical requests and credits make no extra motor writes. After expiry, fault or incomplete inventory, the episode is locked until explicit zero is acknowledged or the native generation retires. Stops are retained separately from coalesced starts, retries retain the existing global failed-stop barrier. No automatic restart from reads, no historical credits, no physical identity, focus or abrupt-kill guarantee. A long legitimate game effect may be cut deliberately; use Pulse if this policy does not suit the game.

See the [Held research specification](https://github.com/sebastiencoudrain-max/GameInput/blob/main/unified/research/HELD_RUMBLE.md) for remaining SDL and Hybrid gates. Windows fixture tests and portable fake-clock tests do not establish physical acceptance.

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

<a id="focus-policy-13-candidate"></a>
## Focus policy (1.3 candidate, opt-in since 1.4)

- `SetFocusPolicy` (v0/v1/v2) stores the requested flags atomically; nothing else changes until a game calls it. Since 1.4 the default is `[Input] FocusPolicy=Ignore` (missing or invalid values too): the request is logged with `mode=ignore` and input is always delivered. With the opt-in `FocusPolicy=Honor` (the 1.3 default), unless the policy contains `EnableBackgroundInput` (0x40), the owner suppresses input while **another process** owns the foreground window.
- Foreground detection is fail-open: `GetForegroundWindow`/`GetWindowThreadProcessId` are resolved dynamically from an already-loaded `user32.dll` (KERNEL32 stays the only static import); no foreground window, an unresolved function, or no foreground window of this process seen yet since the first request all count as foreground. Checked once per owner poll, only after a request.
- On entering the background, every current reading whose published state differs is republished as a new rest-state reading (zero buttons, axes and triggers) with a higher timestamp and sequence; on return, the real state is republished the same way. History, adjacency, reading callbacks and threshold filters see ordinary new entries; no earlier entry is rewritten. While suppressed, published state stays at rest even if the backend changes.
- Motors: entering the background queues a zero-motor stop on each lease (Held: retained stop); starts are refused and counted as `output_denied`, Held credits are cleared. No automatic restart on return.
- `ExclusiveForeground` (0x2) and the Guide/Share flags (0x4–0x20) are accepted and ignored. Test fixtures may force the state with `GAMEINPUT_UNIFIED_TEST_FOREGROUND=fg|bg|unknown` (diagnostic, not a player setting).
- Evidence: `focus policy requested=… api=… mode=…` (first eight), `focus background|foreground policy=… neutral_input=…`, and the additive heartbeat line `focus policy=… requests=… mode=… seen_foreground=… background=… background_transitions=… background_ms=… final=…` (only after a request, when changed or final). Portable logic: `unified/focus_policy.hpp`.

<a id="hid-devices-17-candidate"></a>
## HID controller registration and driver choice (1.7 candidate)

- **`[SDL3Devices]`** (SDL3/Hybrid, `[SDL3] RegisterDevices=true` by default). When SDL3 reports a controller through its `hidapi` or `directinput` driver (Proton raw HID mode, or a non-XInput HID controller), its VID:PID is written once to `gameinput.ini` as `0f0d:00ee=hidapi ; HORIPAD mini4`: the driver SDL used, then the device name as a comment. Controllers seen through `xinput` (Wine's usual Xbox 360 presentation), RawInput, WGI or virtual are not written. Writing happens on the owner thread when SDL's joystick list changes, through `WritePrivateProfileStringW`; failure (read-only folder) is only logged.
- **Driver choice.** At the next start every `directinput` entry is put into SDL's `SDL_HINT_HIDAPI_IGNORE_DEVICES` (`0xVVVV/0xPPPP,…`) before `SDL_INIT_GAMEPAD`. SDL's HIDAPI driver then leaves that controller, and SDL's DirectInput driver opens it (SDL's DirectInput enumeration skips devices HIDAPI handles). Its DirectInput line in `gamecontrollerdb.txt`, if any, then applies; HIDAPI-only features (PlayStation rumble, gyroscope, battery, touchpad) are lost for that controller. `hidapi` or no entry: SDL's default. A controller HIDAPI does not support stays on DirectInput whatever the entry. Xbox-type controllers (XInput) are refused by SDL's DirectInput driver, so `directinput` makes them disappear unless SDL's XInput driver sees them; a `045e` entry logs `sdl hidapi ignore warning`. A controller registered as `directinput` (SDL's own choice) stays on DirectInput even if HIDAPI could read it later. An `SDL_HIDAPI_IGNORE_DEVICES` value already set in the environment is kept and extended. Not applied to a shared host SDL (`ShareSDL=true` with an SDL already initialised). Restart required.
- **Player entries are never rewritten.** Before writing, the key is looked up in the INI (case-insensitive, even an empty or invalid value counts as present); keys found at startup are not looked up again. Deleting a line makes the controller detectable again. Duplicate keys: the first one wins, as with `GetPrivateProfileString`.
- Evidence: `sdl devices register=… entries=… directinput=… invalid=… truncated=… shared=…` at startup, `sdl hidapi ignore count=… devices=…`, then `sdl device registered key=… driver=…`, `sdl device kept key=…` or `sdl device register failed key=… win32=…`.
- **Hybrid hint (1.7.1).** With Hybrid and XInput first, a controller only SDL3 sees is never presented to the game. When XInput has no controller while SDL3 has gamepads received as HID (`hidapi`/`directinput`) for 3 s, the log says `hybrid hint sdl3_only_hid_gamepads=… xinput_devices=0: hidden from the game; use Mode=SDL3 or Priority=SDL3,XInput` (once per episode, at most 8 per session, logging on). Evidence only: routing is unchanged, because publishing SDL3-only devices automatically would duplicate controllers that XInput and SDL3 both see in Proton's usual mode. **1.7.2:** complete/current scans with both XInput and HID gamepads in SDL3 can instead log `hybrid hint mixed_inventory … identity=uncertain evidence_only=1`. Counts do not identify physical pads; both hints share the 3 s debounce and eight-line/session budget. Partial/failed scans, manual/adaptive routes or stop barriers cannot establish this hint.
- Portable logic: `unified/hid_preferences.hpp`. How Wine's profile functions preserve comments and layout when they append a key is not verified (Windows keeps them; CI checks that on Windows).

<a id="mappings-16-candidate"></a>
## SDL3 mapping file and SDL device diagnostics (1.6 candidate)

- **`[SDL3] MappingsFile`** (SDL3/Hybrid). The shipped INI sets `gamecontrollerdb.txt`, and the package ships that file: an exact, unmodified copy of the community [SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB) at commit `3fcd764` (17 December 2026, zlib licence, `SDL_GameControllerDB-LICENSE.txt`; pin and SHA-256 in `UPSTREAM_SOURCES.json`, checked by CI; 874 `platform:Windows` lines). Missing key or empty value: SDL built-in mappings only. A missing file only logs `status=missing`. A text file in the [SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB) format, relative to `gameinput.dll` or absolute with a drive letter (`Z:\…` for a Linux path under Wine; a path starting with `/` is relative to the current drive under Wine, not a Linux path). Read once at startup, after `SDL_INIT_GAMEPAD`, and handed to `SDL_AddGamepadMappingsFromIO` (UTF-8 BOM removed). As in SDL itself, only lines carrying `platform:Windows,` apply: this DLL runs SDL's Windows build even under Wine, so `platform:Linux` lines (the ones Batocera or Steam generate for the Linux side) are ignored, and lines without a platform field are ignored too. A file mapping for a GUID SDL already knows replaces the built-in one; a joystick SDL did not map becomes a gamepad (and leaves the joystick path). Never applied when SDL is shared with the host (`ShareSDL=true` with an SDL already initialised: `status=skipped_shared`), never fatal, files above 4 MiB refused. Restart required, like every setting.
- Evidence: `sdl mappings file="…" status=ok bytes=… lines=… comments=… windows=… other_platform=… no_platform=… malformed=… sdl_new=… bom=…` (`sdl_new` counts mappings for GUIDs SDL did not know; replaced ones are not counted), or `status=missing|open_failed|read_failed|too_large|utf16_unsupported|sdl_failed|skipped_shared|path_too_long`. As in SDL, a leading blank before the GUID makes a line useless (counted as malformed) and a `platform:` value that is a prefix of `Windows` is accepted. Only the file name is logged, never the folder.
- **`sdl device`** (logging on, SDL3/Hybrid): one line per SDL joystick instance, gamepad or not, including those this DLL does not publish: `sdl device id=… role=gamepad|joystick bus=usb|bluetooth|virtual|unknown|other driver=xinput|hidapi|rawinput|directinput|wgi|virtual|gameinput|other|unknown VID=… PID=… type=… mapping=file|sdl|none guid=… name="…" path="…"`, then `sdl device gone id=…`. `bus` is what the SDL driver declares (SDL's XInput and RawInput drivers always declare USB); `driver` comes from the GUID signature byte; `mapping=file` means the GUID matches a `platform:Windows` line of `MappingsFile` (same CRC/version rule as SDL; a heuristic that ignores `hint:` conditions and legacy GUID conversions). SDL compares the whole GUID, driver byte included: community lines mostly carry DirectInput GUIDs and do not match the same pad opened through HIDAPI, RawInput or WGI, which `driver=` shows. The `guid` is the value to put at the start of a mapping line. At most 256 device lines per session. Purpose: see whether a controller reaches SDL through Wine's XInput emulation (`driver=xinput`, often `028e`) or as raw HID (`hidapi`/`directinput`, real VID/PID) when Proton's hidraw mode is enabled, and why it is mapped or not.
- Portable logic: `unified/sdl_mappings.hpp` (summary, GUID source/bus/driver, path resolution, log safety). Not provided: per-button logging, SDL hint passthrough, Bluetooth through Proton raw HID (a Proton/Wine limitation outside this DLL).

<a id="devices-15-candidate"></a>
## System buttons, battery, motion, joysticks and force feedback (1.5 candidate)

- **Guide/Share.** XInput is read through `XInputGetStateEx` (ordinal 100 of `xinput1_4`/`xinput1_3`, same signature, falls back to `XInputGetState`), which adds the Guide bit; SDL3 pads report Guide and Share (`SDL_GAMEPAD_BUTTON_MISC1`). The owner samples them every poll; `RegisterGuideButtonCallback` (v0) and `RegisterSystemButtonCallback` (v1/v2, filtered by the requested buttons) now fire on press and release, never repeat while held, and never fabricate a release for a new generation. Device info reports `supportedSystemButtons`. While focus-suppressed, system buttons rest like every other input. The XInput read buffer has room for `XINPUT_STATE_EX`. A source without Guide keeps the 1.2 behaviour (real token, never fires). Guide never appears in `GameInputGamepadState`.
- **Battery.** `GetBatteryState` (v0) reports `XInputGetBatteryInformation` (wired: NotPresent; alkaline/NiMH: Discharging with four estimated levels 5/30/65/100 %) or `SDL_GetGamepadPowerInfo` (percentage, charging/charged). Capacities are fractions of a full charge (`fullChargeCapacity` 1, `remainingCapacity` 0..1), rates 0; no source: Unknown as before. Polled every 2 s and at arrival.
- **Motion sensors (API v2).** For SDL3 pads with an accelerometer/gyroscope (DualSense, DualShock 4, Switch Pro, …), sampling starts the first time the game asks for `GameInputKindSensors` through the v2 API or reads `GetSensorsState`; until then nothing changes for any game. Readings then carry acceleration in g and angular velocity in rad/s (SDL axes); v2 `GetInputKind` adds Sensors and the v2 device info `sensorsInfo`. No compass or fused orientation. Rest state (zero) while focus-suppressed. XInput sources have no sensors.
- **Joysticks (SDL3/Hybrid, `[Input] Joysticks=true` by default).** SDL3 joysticks that SDL does not map as gamepads (wheels, arcade/flight sticks, other controllers; at most 8) become GameInput devices with `ControllerAxis/Button/Switch` (axes 0..1, buttons, 8-way switches from hats) and, by SDL joystick type, `RacingWheel`, `FlightStick` or `ArcadeStick`. The family states are heuristic (SDL does not name axes): wheel = axis 0 (−1..1), throttle/brake/clutch = axes 1/2/3 (0..1, `[Wheel] InvertPedals=true` for pedals that read pressed at rest), hat = D-pad; flight stick = roll/pitch/yaw axes 0–2, throttle axis 3, hat, fire buttons 0/1; arcade stick = hat + six action buttons. Every element stays available through the generic controller readings. Readings, callbacks and enumeration are filtered by input kind: a game asking for `GameInputKindGamepad` never sees a joystick. Joystick devices have their own logical IDs/epochs, no rumble motors, and present a rest state (centred axes, released pedals) while focus-suppressed. Exclusive XInput mode has no joysticks. Evidence: `joystick connect … family=… axes=… buttons=… hats=… kinds=… ffb=…` and `joystick disconnect`.
- **Force feedback.** A joystick with an SDL3 haptic device exposes one motor (`forceFeedbackMotorCount=1`, supported effects and axes from `SDL_GetHapticFeatures`/`SDL_GetNumHapticAxes`; one axis = steering axis). `CreateForceFeedbackEffect` (v0/v1/v2) creates an SDL haptic effect: constant, ramp, sine/square/triangle/sawtooth, spring/friction/damper/inertia. Envelope durations are µs, gains 0..1, magnitude from the motor's first linear axis, `playCount` 0 plays once, periodic `phase` is a fraction of the cycle, conditions run until stopped. `SetState(Running/Stopped)` runs/stops the effect, `Paused` stops it (SDL has no per-effect pause), `SetGain`/`SetParams` update it (same effect kind only), `SetForceFeedbackMotorGain` uses `SDL_SetHapticGain` when available. All SDL haptic calls run on the owner thread (the SDL haptic subsystem is initialised with the gamepad one when `Joysticks=true`). With opt-in `FocusPolicy=Honor`, focus loss requests a stop of issued effects and starts are refused while suppressed. **1.7.2 change:** no automatic replay on return, even for conditions; the game must explicitly request Running. A failed SDL stop keeps the last logical state and blocks starts/updates for that joystick generation, with up to 8 attempts at intervals of at least 50 ms; an exhausted barrier persists until confirmed stop or retirement (a later explicit stop can open another bounded retry window). Release defers native destruction when necessary. Disconnect retires the logical state and does not transfer it to a new generation. GetState reads the owner-published logical state, not measured physical force; finite completion is estimated from the last successful start, and a live duration change disables the estimate until a new start. Failed parameter/gain updates do not commit. Finite delay between multiple repeats is unsupported and rejected; extreme durations saturate and finite iteration counts cannot become SDL infinity. Logs `ffb lifecycle event=stop_failed/stop_recovered/stop_exhausted/start_denied/run_failed` are bounded per event kind. Pads keep XInput/SDL rumble; their `CreateForceFeedbackEffect` still returns `E_NOTIMPL`. Evidence: `ffb effect created epoch=… kind=… sdl_id=… hr=…` (first sixteen).
- Not provided: keyboards, mice, touch, raw HID reports, pattern shifters/handbrakes as dedicated fields, per-effect pause, API v3/v4. Physical behaviour under Wine/Proton (which devices and haptics Wine exposes to the Windows SDL3) is not verified.
- Evidence line (heartbeat, when changed or final): `extras system_edges=… battery_updates=… motion_readings=… guide_devices=… battery_devices=… sensor_devices=… sensors_requested=… final=…`.

<a id="api-v2-14-candidate"></a>
## GameInputInitialize and API v2 (1.4 candidate)

- **`GameInputInitialize(REFIID, void**)`** is exported next to `GameInputCreate`. Since SDK v3 the `GameInput.lib` of the Microsoft NuGet package calls it (the IID selects the API version) and `GameInputCreate` is only an inline wrapper. The IIDs of `IGameInput` v0, v1 and v2 return what `GameInputCreate` returns (a new object on the shared per-process runtime, as before), queried for that IID. Any other IID (v3, v4, unknown) returns `E_NOINTERFACE`, the documented answer of a runtime older than the requested version; the runtime is still started so the request is logged. Evidence: `GameInputInitialize iid=… api=v0|v1|v2|unsupported hr=…` (first sixteen calls). Not verified: how the NuGet library locates the runtime DLL under Wine/Proton.
- **API v2 view** (`unified/gameinput_v2.hpp`, declarations written for this project from the public interface contract and cross-checked against Wine's independent `gameinput.idl`; no Microsoft header in the repository). `IGameInput`, `IGameInputReading` and `IGameInputDevice` v2 are answered by `QueryInterface` on the same objects, as for v1 (an SDK v2 game calls the legacy `GameInputCreate` and then `QueryInterface`). Gamepad readings, history, callbacks, rumble, focus and dispatcher behave exactly as in v1. v2 additions report absence: `GetSensorsState` returns `false` without a sensor source (since 1.5 it carries SDL3 accelerometer/gyroscope data, see [motion sensors](#devices-15-candidate)), `GetHapticInfo` returns `GAMEINPUT_E_HAPTIC_INFO_NOT_FOUND`, `DirectInputEscape` returns `E_NOTIMPL`; device info v2 carries the same identity as v1 with zero hardware/firmware versions, zero container ID and no PnP path. Evidence: `api v2 interface acquired` (once).
- **Not provided**: API v3 (`IGameInputMapper`, new device information) and v4 (device getters, `EnableBackgroundInput`, lighting, touch). A game that embeds its own GameInput runtime (side-by-side, 3.5+/4.x) may not load this DLL at all.
- CI: the archived official SDK v2 header is a build-only dependency of the independent consumer `tests/unified/facade_probe_v2.cpp`, which checks the three IIDs, calls every tested method through the official v2 method tables, compares the v2 device description with the v1 one, and exercises `GameInputInitialize` (v0/v1/v2 identity, refusal, null output).

<a id="callback-registrations-12-candidate"></a>
## Callback registrations (1.2 candidate)

- `RegisterReadingCallback` (v0) honours `analogThreshold`: per registration and per logical generation, a reading is delivered when it is the first one seen, when any button changed, or when any trigger/thumbstick moved by strictly more than the threshold since the last *delivered* reading (drift accumulates). Negative/NaN thresholds mean 0; +∞ means digital changes only; 0 is the unchanged 1.1 path. The reference state of a generation is dropped on its disconnect event. Owner thread only, no lock (`unified/reading_threshold.hpp`).
- `RegisterReadingCallback` and `RegisterDeviceCallback` with a kind that lacks `GameInputKindGamepad` are accepted with a real token (1.2); since 1.5, controller, racing wheel, flight stick and arcade stick kinds report SDL3 joysticks, and other kinds (keyboard, mouse…) never fire and enumerate nothing.
- `RegisterGuideButtonCallback` (v0) and `RegisterSystemButtonCallback` (v1) are accepted with a real token (1.2: never fired; since 1.5 they fire on press and release, see [system buttons](#devices-15-candidate)). Null callback: `E_INVALIDARG`; unknown device: `GAMEINPUT_E_DEVICE_NOT_FOUND`.
- These tokens follow the existing registry rules (stop, timeout/barrier unregistration, scope release, quota). The corresponding `api_gap` counters still record each request. `RegisterKeyboardLayoutCallback` remains `E_NOTIMPL`.

<a id="dispatcher-11-candidate"></a>
## Dispatcher (1.1 candidate)

`IGameInput::CreateDispatcher` (v0 and v1) returns a reference-counted dispatcher answering both interface identities. All GameInput work of this runtime (polling, history, callback delivery) already runs on its serialized owner thread, so a dispatcher never has queued work: `Dispatch(quota)` returns `false` immediately and ignores the quota; `OpenWaitHandle` returns a new caller-owned duplicate of a manual-reset event that is never signaled (null output: `E_POINTER`; duplication failure: Win32 HRESULT, null handle). Several dispatchers may coexist; a dispatcher stays a valid object after `GameInputUnifiedShutdown`. Deviation from Microsoft's model: callbacks are **not** delivered on the thread calling `Dispatch`. This matches the observable contract of the third-party Baldur's Gate 3 workaround (nexus-launcher issue 540) and is not a claim that any game works. Evidence: `dispatcher created api=… ordinal=…` (first eight per API version) and the additive heartbeat line `dispatcher created_v0=… created_v1=… create_failures=… dispatch_calls=… wait_handles=… wait_failures=… queued_work=0 callbacks=owner_thread final=…`, emitted only after a creation and only when changed or final.

## Known limitations and acceptance

- The default Pulse mode is 250 ms (configurable 1–1000 ms, restart required), with **no automatic rearm**. A game issuing a single continuous rumble request may experience premature cutoff; try `PulseMs=1000` in a controlled comparison. XInput mixes four requested channels into two motors; SDL supports separate channels when the device supports them. No guaranteed stop after process kill, hidden slot replacement or a blocked owner thread.
- Callbacks execute on the serialized owner worker (nominal 8 ms poll cadence). Slow or blocked game callbacks can delay input polling and rumble expiry; a caller must not hold locks needed by a callback while waiting for unregistration. Use `StopCallback` inside callbacks. Successful unregistration is the lifetime barrier; final COM Release is not a barrier for an already admitted invocation. The DLL cannot own or free game callback contexts.
- Persistent `unavailable` is incomplete/uncertain, not confirmed physical disconnection. No automatic quarantine, fabricated departure or change of status after a timer. Other topology may remain withheld until the inventory is complete. A prolonged loss of published observation is diagnostic only.
- No automatic physical deduplication for every controller, no seamless handoff, no full Microsoft GameInput conformance, DirectInput or guarantee on all games. The RENNSPORT and Shrek 2 Remastered 1.0.0 acceptances are scoped to the maintainer's reported configuration and does not demonstrate simultaneous multiplayer or other games.
- CI uses simulated clocks, archived SDK probes, actual SDL virtual pads and isolated synthetic XInput fixtures (never shipped). It is not hardware/Wine/Proton certification. Build CI creates artifacts only. A separate manual workflow verifies the exact source SHA and all required CI gates before publication; maintainer approval is required for stability.

## Diagnostics

gameinput-unified-PID-STARTTICK.log records inventories, routes, partition, adaptive planned count and stop_pending, correlation candidates (native ID/epoch, matches, distinct, confirmed), temporal topology hints and heartbeat. Correlation reports rate-limited to one per second. Candidate statistics are bounded; absence of a log entry is not proof of no input. Heartbeat errors excludes no_reading (normal absent new reading); legacy_errors is errors + no_reading; old_reference, missing_device, stale_frame, other remain distinct; partial_frames counts incomplete polls. API return values unchanged. GetBackend diagnostic returns 1 XInput, 2 SDL3, 3 Hybrid. Explicit diagnostic pump/shutdown remain.

Additional diagnostics: `observation unavailable` once per logical generation and gap reaching 2 s; `observation recovered` on the next successful publication; `uncertain_ms` measures that publication gap, not proven physical absence. `callback quota reached` is logged once per full-registry episode; a slow v1 unregister logs after 5 s and then at 30 s intervals while still blocked; final scope cancellation with an admitted invocation is logged. Diagnostics do not change SDK return values, cancellation behavior or route ownership.

With logging enabled, cumulative `xinput probes` and `xinput result` report raw XInputGetState codes per logical slot, count, first/last monotonic probe time and the longest observed consecutive run (sample count and span, independently maximized). Two normal codes are reserved and up to eight unexpected codes tracked per slot; further codes are counted in `overflow_samples`. A missing function is a separate counter. Snapshots at startup, every 60 s, on new anomalies (at most once per second), and explicit shutdown; the configurable per-session log cap (default 64 MiB) can suppress later snapshots (an explicit limit marker is written if the file is writable). No new allocation or log I/O per probe, no change to status classification. Logging disabled skips collection. A slot is not a physical identity; the times do not prove continuous failure between probes. The Hybrid stop barrier logs once after 2 s observed pending and on recovery without relaxing any stop or routing rule.

The Windows synthetic SDK probe also releases an independent COM scope during an admitted async enumeration, holds its callback context until owner completion, and checks no new callback is admitted. This is a facade regression test, not a comparison with the native Microsoft runtime.

Held remains experimental; see [Experimental Held](#experimental-held-exclusive-xinput-only) above.

## Advanced 1.0 diagnostics (backward-compatible extension of rc5)

`runtime_info` gives architecture, Wine indication (not a Proton distribution detector), exact CI build commit and nominal worker period. `session_poll` accumulates complete/partial/failed polls, backend poll duration and observed start-to-start interval average/max, intervals >=50 ms and clock regressions. These are independently sampled owner-loop timings, **not input-to-display latency**. `session_topology` counts connects/disconnects and mailbox busy refusals; `session_output` counts queued/coalesced/denied requests and drained/expired/rejected/error outcomes. Counters need not sum across asynchronous producers, and do not measure physical motor intensity or successful felt output. Existing XInput codes, Held, history and callback diagnostics remain.

`api_gap` identifies calls to 26 categories of partial or unimplemented behavior; a nonzero count means queried, not necessarily a failure or reason a game malfunctions. V1 forwarding is included in core v0 counters for delegated readings. `correlation rejections` reports observation-only reasons for ambiguity, mismatch, competing evidence, revocation, expiry and fail-closed scans; no decision consults the counters. `trace_health` gives bytes written, oversized records and write failures. `format=rc5` is retained for existing readers, `runtime_info schema=1` identifies the additive fields. No raw axis/button values are introduced. A partial write can end the journal; no counter can be reliably recorded after disk failure or cap saturation.

`[Logging] MaxFileMiB=64` (16–1024), `HeartbeatMs=5000` (1000–60000) are optional and backward-compatible. All sessions remain on disk; no automatic deletion. For extended debugging use 256 MiB / 1000 ms, after checking disk space. See [installation and reporting](INSTALL.md). The package also contains `API_COVERAGE.md` (heuristic method coverage, not certification) and offline `unified-log-report.exe` for bounded, allowlisted public summaries. Old logs can still be analyzed, but lack new metrics; keep raw journals private. Test Center lists up to 64 newest matching session logs plus legacy archives.

## Long-session diagnostics (legacy fields)

With logging enabled, at the configured heartbeat interval (five seconds by default) and at explicit shutdown, cumulative `adjacent` lines distinguish retained success/end, quiet-current end, current with other/global filter, previous, unavailable, and unknown (not in ring or current map) reference. `api_reads` counts calls to the v0 core (including v1 forwarding) and separately to v1 entry points; do not sum them to derive total calls. `history_window` reports global retained orders; `history_device` reports current logical generation, sequence (state changes including initial state), latest order, age since last change, count retained, presence of latest in the ring and whether sampled successfully on the last poll. Age is not input latency. Device IDs are session-local. No button or axis values, file paths or per-read log spam are added. Reports are aggregate snapshots rather than atomic counts across independent API counters. The per-process file name includes a start tick to avoid overwriting a reused PID; 64 MiB default maximum per launch (16–1024 MiB configurable, not a total disk quota; all previous logs are retained; no automatic deletion or rotation), explicit `trace_limit_reached` marker on saturation, no automatic uploads. Logging can still be disabled with existing INI/environment options. The trace format identifier `rc5` denotes the existing schema, not the software version. A partial write stops further appends to avoid concatenating malformed records; the configured cap includes transferred bytes. Zero-byte failures receive at most one best-effort diagnostic. Shutdown summaries require explicit shutdown; an abrupt process exit may lack a final line.

## Candidate history

RC1 introduced observation and opt-in adaptive ownership; RC2 hardened per-lease partial frames, polling and configurable pulses; RC3 hardened callback lifecycle, temporal observation, motor-stop priority and review diagnostics; RC4 adds SDL recursion guard, whitelisted environment overrides and exclusive-XInput Held research; RC5 corrects quiet-current filtered traversal and adds long-session diagnostics. Detailed [changelog](https://github.com/sebastiencoudrain-max/GameInput/blob/main/CHANGELOG.md) and [integration history](https://github.com/sebastiencoudrain-max/GameInput/blob/main/INTEGRATION.md). Historical acceptance checklists remain in the repository; use `TEST_FR.md` for current testing.
