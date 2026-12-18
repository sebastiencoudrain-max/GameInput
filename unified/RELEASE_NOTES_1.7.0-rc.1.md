# GameInput unified 1.7.0-rc.1 — HID controllers in the INI, driver choice per controller

This community DLL is a partial GameInput v0/v1/v2 compatibility implementation, not Microsoft GameInput. **Stable 1.0.0 remains the recommended release.** This candidate includes 1.1 to 1.6.

It continues the work on Proton's raw HID mode (hidraw on, Proton SDL off) for wired controllers. In that mode SDL3 may read a controller through its HIDAPI driver, which ignores the DirectInput line of `gamecontrollerdb.txt`. This candidate lets the player choose, controller by controller, whether SDL3 uses HIDAPI or DirectInput.

## Changes

- **Controllers received as HID are written to `gameinput.ini`.**
  - Applies to the SDL3 and Hybrid modes, with `[SDL3] RegisterDevices=true` (the default).
  - When SDL3 sees a controller through its `hidapi` or `directinput` driver, a line is added once under `[SDL3Devices]`: `0f0d:00ee=hidapi ; HORIPAD mini4` (VID:PID, the driver SDL used, then the name as a comment).
  - Controllers seen through Wine's usual XInput presentation (`028e`) are not written.
  - A comment in the shipped INI explains how to change an entry.
- **Driver choice.**
  - Changing `hidapi` to `directinput` keeps that controller away from SDL's HIDAPI driver at the next start, so SDL opens it through DirectInput and its DirectInput line of `gamecontrollerdb.txt` can apply.
  - Changing it back to `hidapi` restores SDL's default.
  - In `directinput`, HIDAPI-only features are lost for that controller (PlayStation rumble, gyroscope, battery, touchpad).
  - Applied at startup only, never to an SDL shared with the game.
- **Your edits are kept.** An entry already in the INI is never rewritten, whatever its value. Delete a line to have the controller detected again.
- **Log lines:**
  - `sdl devices register=… entries=… directinput=…`;
  - `sdl hidapi ignore count=… devices=…`;
  - `sdl device registered|kept|register failed`.
- **Unchanged:**
  - with no `directinput` entry, SDL3 behaves exactly as in 1.6;
  - XInput mode does not read or write `[SDL3Devices]`;
  - backends and pins (SDL 3.4.22);
  - the 1.6 community mapping database.
- **KERNEL32 remains the only static import.** SDL3 stays delay-loaded and is used only in the SDL3 and Hybrid modes.

## Install

Same as 1.6: copy `gameinput.dll`, `SDL3.dll`, the new `gameinput.ini` and `gamecontrollerdb.txt` beside the actual executable. The game folder must be writable for the INI to be updated; otherwise the log says `register failed` and nothing else changes. On Steam, set the launch options to **`WINEDLLOVERRIDES="gameinput=n,b" %command%`**.

## Acceptance

Before any promotion, two things are required:
- green CI for the exact revision, which covers:
  - the portable suite `hid_preferences` (25 portable suites in all);
  - fixture-DLL runs that check registration, preservation of a player entry and its comment, the HIDAPI ignore setting and `RegisterDevices=false`;
- the physical recipe in section P of `TEST_FR.md`: Proton raw HID mode with the maintainer's wired HORI and Xbox One pads.

CI uses virtual devices only; it is not a physical certification. Not verified: how Wine's profile functions keep comments when they append a line, and whether DirectInput fixes the HORI's buttons under Proton.
