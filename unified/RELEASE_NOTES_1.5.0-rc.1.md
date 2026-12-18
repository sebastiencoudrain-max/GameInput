# GameInput unified 1.5.0-rc.1 — wheels, sticks, force feedback and complete pads

This community DLL is a partial GameInput v0/v1/v2 compatibility implementation, not Microsoft GameInput. **Stable 1.0.0 remains the recommended release.** This candidate includes 1.1 to 1.4 and is the largest step since 1.0.

## Changes

- **Xbox/Guide and Share buttons.**
  - Guide is read through `XInputGetStateEx` (XInput) or SDL3; Share comes from SDL3 only.
  - Games registering a Guide (v0) or system-button (v1/v2) callback now receive press and release events. Until now these registrations were accepted but never fired.
- **Battery.** `GetBatteryState` reports the XInput battery (wired, or four estimated levels) or the SDL3 battery (percentage, charging) instead of always "unknown".
- **Motion sensors (API v2).** Accelerometer and gyroscope of SDL3 pads (DualSense, DualShock 4, Switch Pro…).
  - Sampling starts only when a game asks for sensors, so nothing changes for other games.
  - Requires `Mode=SDL3` or a pad owned by SDL3 in Hybrid.
- **Racing wheels, arcade and flight sticks, generic controllers.** Devices that SDL3 sees as joysticks but not as gamepads become GameInput devices. This requires the SDL3 or Hybrid mode, and the new `[Input] Joysticks=true` setting, which is on by default.
  - Every such device reports generic controller axes, buttons and switches.
  - Depending on the SDL joystick type, it also reports a racing wheel, flight stick or arcade stick state. These mappings are heuristic: on a wheel, axis 0 is steering and axes 1, 2 and 3 are the pedals. Use `[Wheel] InvertPedals=true` when the pedals read pressed at rest.
  - Readings and callbacks are filtered by input kind, so a game that only asks for gamepads never sees a wheel.
- **Force feedback.** A joystick with an SDL3 haptic device exposes one force feedback motor and real `IGameInputForceFeedbackEffect` objects (v0/v1/v2).
  - Supported effects: constant, ramp, sine, square, triangle and sawtooth, plus spring, friction, damper and inertia, depending on what the hardware supports.
  - Run, stop, gain and parameter updates go to the device; "pause" stops the effect.
  - Effects stop when the game loses focus, but only with the opt-in `FocusPolicy=Honor`.
- **Evidence in the log:**
  - `joystick connect/disconnect` with family, axes, buttons, hats and force feedback mask;
  - `ffb effect created`;
  - `sensors requested` and `sensors enabled`;
  - additive heartbeat line `extras …`.
- **Unchanged:**
  - gamepad input and rumble paths;
  - XInput, SDL3 and Hybrid backends and pins;
  - focus handling, still off by default;
  - keyboard and mouse (still not provided).
- **KERNEL32 remains the only static import.** SDL3 stays delay-loaded and is used only in the SDL3 and Hybrid modes.

## Install

Same as 1.0.0. Use the matching x64 or x86 archive and back up the existing files. Copy `gameinput.dll`, `SDL3.dll` and the new `gameinput.ini` beside the actual executable. On Steam, set the launch options to **`WINEDLLOVERRIDES="gameinput=n,b" %command%`**.

For a wheel, keep `Mode=Hybrid` (the default) or use `Mode=SDL3`. If you liked the 1.3 behaviour, keep `FocusPolicy=Honor`.

## Acceptance

Before any promotion, two things are required:
- green CI for the exact revision, which covers:
  - the portable suites `device_extras`, `joystick_state` and `force_feedback`;
  - the SDK v0 checks for Guide and battery, the SDK v2 sensor layout check, and the SDK v1 checks with an SDL3 virtual racing wheel;
- the physical recipe in section N of `TEST_FR.md`, with the maintainer's Xbox 360, Xbox One/Series and PlayStation/Switch pads and wheel.

What Wine/Proton exposes to a Windows SDL3 is not verified for any of these: wheel type, haptics, gyroscope and battery. CI uses virtual devices and fixtures only; it is not a physical certification.
