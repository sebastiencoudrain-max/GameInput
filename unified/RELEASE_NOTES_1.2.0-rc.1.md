# GameInput unified 1.2.0-rc.1 — callback registration candidate

This community DLL is a partial GameInput v0/v1 compatibility implementation, not Microsoft GameInput. **Stable 1.0.0 remains the recommended release.** This candidate includes 1.1.0-rc.1 (`CreateDispatcher`) and removes three cases where a game asking for a callback received `E_NOTIMPL`, which some games treat as fatal.

## Changes

- **`RegisterReadingCallback` with a nonzero `analogThreshold`** (v0): accepted. The threshold is honoured per registration and per device generation: a reading is delivered when it is the first for that device, when a button changes, or when an analog value moved by strictly more than the threshold since the last delivered reading. Negative or NaN thresholds are treated as 0 (every reading); 0 keeps the exact 1.1 behaviour.
- **`RegisterReadingCallback` / `RegisterDeviceCallback` with a kind that does not include Gamepad** (keyboard, mouse, generic controller…): accepted with a real token; the callback never fires and enumeration reports no device, because this runtime only publishes gamepads.
- **`RegisterGuideButtonCallback` (v0) and `RegisterSystemButtonCallback` (v1)**: accepted with a real token; they never fire because the Guide/system buttons are not read. A null callback is rejected with `E_INVALIDARG`; an unknown device with `GAMEINPUT_E_DEVICE_NOT_FOUND`.
- All of these tokens behave like any other registration for `StopCallback`, `UnregisterCallback`, scope release and the callback quota.
- Evidence unchanged in format: the existing `api_gap` counters (`v0_reading_callback_threshold`, `v0_device_callback_non_gamepad`, `v0_guide_button_callback`, `v1_system_button_callback`) still count these calls; registration trace lines now show `gamepad=` and `analog_threshold=` or `inert=1`.

Unchanged: XInput, SDL3, Hybrid, rumble defaults, INI, keyboard/mouse/wheel readings (still not provided), backend pins.

## Install

Same as 1.0.0: matching x64/x86 archive, back up existing files, copy `gameinput.dll`, `SDL3.dll` and `gameinput.ini` beside the actual executable, Steam launch options **`WINEDLLOVERRIDES="gameinput=n,b" %command%`**. See `INSTALL.md`.

## Acceptance

Required before any promotion: green CI for the exact revision (portable suites including `reading_threshold`, Windows SDK v0/v1 registration checks), then physical non-regression on RENNSPORT/Batocera 44/Proton (sections J and K of `TEST_FR.md`). No game is known yet to need these changes: they come from code review, and real logs (`api_gap` lines) should confirm them. CI is not a physical certification.
