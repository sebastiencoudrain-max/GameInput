# GameInput unified 1.3.0-rc.1 — focus policy candidate

This community DLL is a partial GameInput v0/v1 compatibility implementation, not Microsoft GameInput. **Stable 1.0.0 remains the recommended release.** This candidate includes 1.1.0-rc.1 (`CreateDispatcher`) and 1.2.0-rc.1 (callback registrations) and implements `SetFocusPolicy`, until now a counted no-op (it was the only API gap in a clean Shrek 2 Remastered log).

## Changes

- **`SetFocusPolicy` (v0/v1)** is honoured, cautiously. Nothing changes until the game calls it. Afterwards, unless the game asked for `EnableBackgroundInput` (0x40), when the game window **loses focus to a window of another process**, the controller is presented at rest (neutral state: no buttons, sticks centred, triggers released) and vibrations are stopped; real input comes back on return to the foreground. This follows Microsoft's documented behaviour: background input off by default, haptics disabled when the app loses focus.
- **Fail-open detection**: the game is treated as being in the foreground whenever the state is uncertain — before a foreground window of this process has been seen once, when no window is in the foreground, or when the check fails. A game without a window, or a launcher in front at startup, therefore never loses input.
- **Genuine history**: the rest state and the restored state are new readings with higher sequence numbers and timestamps (no rewritten or fabricated past frames); reading callbacks and `GetNextReading` see the transition like any real change.
- **Vibrations**: entering the background queues a stop for every motor; start requests made while in the background are refused (counted as `output_denied`). Nothing restarts automatically on return.
- **Not implemented**: `ExclusiveForeground` (0x2) and the Guide/Share flags (0x4–0x20) have no effect; there is no system Guide button handling.
- **New setting** `[Input] FocusPolicy=Honor|Ignore` (default `Honor`, shipped in `gameinput.ini`). `Ignore` restores the 1.2 behaviour: input is always delivered.
- **Evidence**: `focus policy requested=0x… api=v0|v1 mode=honor|ignore` (first eight calls), `focus background|foreground policy=0x… neutral_input=0|1` on each transition, and an additive heartbeat line `focus policy=0x… requests=… mode=… seen_foreground=… background=… background_transitions=… background_ms=… final=…` emitted only after a request and only when changed or final. The public report keeps the `focus.*` counters. The `v0/v1_set_focus_policy` api_gap counters are retired.

Unchanged: XInput, SDL3, Hybrid backends and pins, rumble defaults, other INI keys, keyboard/mouse/wheel readings (still not provided). The DLL still has KERNEL32 as its only static import (`user32` is resolved dynamically).

## Install

Same as 1.0.0: matching x64/x86 archive, back up existing files, copy `gameinput.dll`, `SDL3.dll` and `gameinput.ini` beside the actual executable, Steam launch options **`WINEDLLOVERRIDES="gameinput=n,b" %command%`**. See `INSTALL.md`.

## Acceptance

Required before any promotion: green CI for the exact revision (portable suites including `focus_policy` under UBSan/ASan/TSan, Windows SDK v0 focus checks through the fixture-only foreground override), then physical non-regression on RENNSPORT/Batocera 44/Proton and an alt-tab test (section L of `TEST_FR.md`). Foreground detection under Wine/Proton, gamescope or Batocera has not been verified on real hardware: if the controller stops responding while the game is visible, set `FocusPolicy=Ignore` and report the log. CI is not a physical certification.
