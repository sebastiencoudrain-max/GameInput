# GameInput unified 1.4.0-rc.1 — GameInputInitialize and partial API v2

This community DLL is a partial GameInput v0/v1/v2 compatibility implementation, not Microsoft GameInput. **Stable 1.0.0 remains the recommended release.** This candidate includes 1.1 (`CreateDispatcher`), 1.2 (callback registrations) and 1.3 (focus policy).

## Changes

- **Focus handling is now optional and off by default.** The shipped `gameinput.ini` contains `[Input] FocusPolicy=Ignore`, which is also the value used when the key is missing or invalid: the controller is always delivered, as in 1.2. `FocusPolicy=Honor` enables the 1.3 behaviour (controller at rest and rumble stopped while another program is in front, only if the game asked for it). The 1.3 behaviour was confirmed by the maintainer on Shrek 2 Remastered and RENNSPORT.
- **`GameInputInitialize` is exported.** It is the entry point of the `GameInput.lib` shipped in recent Microsoft SDKs (API v3 and later): the game passes the IID of the `IGameInput` version it wants. The IIDs of v0, v1 and v2 return what `GameInputCreate` returns, in the requested version; any other version (v3, v4) returns `E_NOINTERFACE`, the documented answer of a runtime that is older than the requested version. Each request is logged with its IID (`GameInputInitialize iid=… api=… hr=…`), so real logs will tell which versions games ask for.
- **Partial GameInput API v2.** A game built with the v2 SDK calls `GameInputCreate` and then asks for the v2 interfaces; until now it received `E_NOINTERFACE` (`QueryInterface unsupported IID=bbaa66d2-…` in the log). `IGameInput`, `IGameInputReading` and `IGameInputDevice` v2 are now answered with exactly the v1 behaviour (gamepad, history, callbacks, rumble, dispatcher, focus). The v2 additions report that the feature is absent: no motion sensors (`GetSensorsState` returns false), no advanced haptics (`GAMEINPUT_E_HAPTIC_INFO_NOT_FOUND`), no `DirectInputEscape` (`E_NOTIMPL`). Evidence: `api v2 interface acquired`.
- The v2 declarations (`unified/gameinput_v2.hpp`) were written for this project from the public interface contract and cross-checked against Wine's independent declaration. No Microsoft header is in the repository: the archived official SDK v2 header is only used in CI to build an independent consumer that calls the DLL through the official v2 tables and checks the IIDs and the device description layout.

Unchanged: XInput, SDL3, Hybrid backends and pins, rumble defaults, keyboard/mouse/wheel readings (still not provided). The DLL still has KERNEL32 as its only static import.

Not provided: API v3 and v4. A game that embeds its own GameInput runtime (side-by-side deployment of recent SDKs) may not load this DLL at all; whether such a runtime works under Proton is unknown.

## Install

Same as 1.0.0: matching x64/x86 archive, back up existing files, copy `gameinput.dll`, `SDL3.dll` and `gameinput.ini` beside the actual executable, Steam launch options **`WINEDLLOVERRIDES="gameinput=n,b" %command%`**. See `INSTALL.md`. Players who liked the 1.3 behaviour must set `FocusPolicy=Honor` in the new `gameinput.ini`.

## Acceptance

Required before any promotion: green CI for the exact revision (Windows SDK v0/v1/v2 consumer, `GameInputInitialize` and default-focus log checks), then physical non-regression on RENNSPORT/Batocera 44/Proton and section M of `TEST_FR.md`. No game is known yet to use API v2 or `GameInputInitialize` with this DLL: real logs should confirm it. CI is not a physical certification.
