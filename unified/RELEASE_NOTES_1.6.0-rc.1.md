# GameInput unified 1.6.0-rc.1 — SDL3 mapping file and SDL device diagnostics

This community DLL is a partial GameInput v0/v1/v2 compatibility implementation, not Microsoft GameInput. **Stable 1.0.0 remains the recommended release.** This candidate includes 1.1 to 1.5.

The goal of this candidate: make Proton's raw HID mode (hidraw on, Proton SDL off) usable at least for wired controllers. In that mode, the Windows SDL3 inside this DLL has to recognise controllers from their raw data, and some (for example a HORI pad) came out with mixed-up buttons.

## Changes

- **`[SDL3] MappingsFile`** (SDL3 and Hybrid modes), set to `gamecontrollerdb.txt` in the shipped INI.
  - **The package now ships `gamecontrollerdb.txt`**: an exact, unmodified copy of the community [SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB) at commit `3fcd764` (17 December 2026), with 874 `platform:Windows` lines, including the HORI Horipad Mini 4. Its zlib licence is shipped as `SDL_GameControllerDB-LICENSE.txt`. Pin and SHA-256 are in `UPSTREAM_SOURCES.json` and checked by CI.
  - Points to a text file in the [SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB) format, next to `gameinput.dll` (for example `gamecontrollerdb.txt`) or as an absolute path.
  - Read once at startup and handed to SDL. Only `platform:Windows` lines apply, because this DLL runs SDL's Windows build even under Wine.
  - A mapping in the file replaces SDL's built-in one for the same controller; a joystick SDL did not recognise becomes a gamepad.
  - Never applied to an SDL shared with the game (`ShareSDL=true`), never blocks startup, files above 4 MiB are refused.
  - Log: one `sdl mappings file="…" status=… windows=… sdl_new=…` summary line (file name only, never the folder).
- **`sdl device` log lines** (logging on, SDL3 and Hybrid modes). One line per device SDL sees, even those the DLL does not present to the game:
  - role (gamepad or joystick), declared bus, SDL driver (`xinput`, `hidapi`, `directinput`…), VID/PID, gamepad type;
  - mapping source (`file`, `sdl` or `none`), GUID, name and path;
  - then `sdl device gone` when it disappears.
  - It shows whether a controller reaches SDL through Wine's XInput emulation (`driver=xinput`, `028e`) or as raw HID with its real identity, and gives the GUID needed to write a mapping line.
- **Unchanged:**
  - gamepad, joystick, force feedback and rumble paths;
  - XInput, SDL3 and Hybrid backends and pins (SDL 3.4.22);
  - XInput mode: the mapping file is not read.
- **Default configuration change:** the shipped INI loads the community file. With `MappingsFile=` empty, the only difference from 1.5 is the new log lines.
- **Not in this candidate:** Bluetooth controllers through Proton's raw HID mode (Proton does not pass them; to investigate later), SDL hint passthrough, per-button logging.
- **KERNEL32 remains the only static import.** SDL3 stays delay-loaded and is used only in the SDL3 and Hybrid modes.

## Install

Same as 1.0.0. Use the matching x64 or x86 archive and back up the existing files. Copy `gameinput.dll`, `SDL3.dll` and the new `gameinput.ini` beside the actual executable. On Steam, set the launch options to **`WINEDLLOVERRIDES="gameinput=n,b" %command%`**.

Copy `gamecontrollerdb.txt` too: the shipped INI expects it next to `gameinput.dll`. Without it, the log only says `status=missing` and SDL's built-in mappings are used. To update it later, replace it with a newer file from SDL_GameControllerDB.

## Acceptance

Before any promotion, two things are required:
- green CI for the exact revision, which covers:
  - the portable suite `sdl_mappings` (24 portable suites in all);
  - an SDK v1 probe in which the mapping file turns an SDL virtual joystick that SDL does not recognise into a working gamepad (button and stick), with a control run without the file and a run that loads the shipped community file through SDL;
  - the pin check of the shipped community file;
- the physical recipe in section O of `TEST_FR.md`: Proton raw HID mode with the maintainer's wired HORI and Xbox One pads.

CI uses virtual devices only; it is not a physical certification. Whether raw HID mode becomes reliable for the wired Xbox One pad under Proton is not verified; the new `sdl device` lines are there to find out.
