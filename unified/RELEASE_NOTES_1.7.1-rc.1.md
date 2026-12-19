# GameInput unified 1.7.1-rc.1 — Hybrid hint for controllers received as HID

This community DLL is a partial GameInput v0/v1/v2 compatibility implementation, not Microsoft GameInput. **Stable 1.0.0 remains the recommended release.** This candidate includes 1.1 to 1.7.

## Why

With the shipped setting (`Mode=Hybrid`, `Priority=XInput,SDL3`), only controllers seen by XInput are presented to the game; SDL3 observes. In Proton's raw HID mode (hidraw on, Proton SDL off), XInput sees no controller at all, so the game gets none, while SDL3 sees the controller. Publishing SDL3-only controllers automatically is not safe: in Proton's usual mode, the same pad is often seen by both XInput and SDL3 (for example a HORI pad), and the game would get it twice.

## Changes

- **Log hint, no routing change.** In Hybrid with XInput first, when XInput has no controller while SDL3 has gamepads received as HID (SDL drivers `hidapi` or `directinput`) for 3 seconds, the log says:
  `hybrid hint sdl3_only_hid_gamepads=1 xinput_devices=0: hidden from the game; use Mode=SDL3 or Priority=SDL3,XInput`
  - Once per episode (again only after the situation cleared), at most 8 times per session, with logging on.
  - What the game receives is unchanged.
- **Documentation.** For controllers received as HID, the docs now give both solutions:
  - `Mode=SDL3`;
  - or Hybrid with `Priority=SDL3,XInput`, where SDL3 presents the controllers and XInput observes. The maintainer's logs with that order (DreamWorks Shrek 2 Remastered and RENNSPORT, Xbox pads) show no error.
- **Unchanged:** everything else from 1.7.0-rc.1, including the default `Priority=XInput,SDL3`.

## Install

Same as 1.7.0-rc.1: copy `gameinput.dll`, `SDL3.dll`, `gameinput.ini` and `gamecontrollerdb.txt` beside the actual executable. On Steam, set the launch options to **`WINEDLLOVERRIDES="gameinput=n,b" %command%`**.

## Acceptance

Before any promotion, two things are required:
- green CI for the exact revision, which covers:
  - the hint logic in the `hid_preferences` suite;
  - a fixture-DLL run in Hybrid with an empty XInput, which checks that the SDL3-only gamepad stays hidden and that exactly one hint is logged;
- section P of `TEST_FR.md`, including the Hybrid hint check.

CI uses virtual devices only; it is not a physical certification.
