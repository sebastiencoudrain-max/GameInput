# GameInput unified 1.0.0 — direct major milestone

This community DLL is a partial GameInput v0/v1 compatibility implementation, not Microsoft GameInput. The maintainer chose to combine 0.1.1 and the 0.2.0 evidence proposals in the 1.0.0 milestone. The previous 0.1.0 remains available for rollback.

## Install (Wine / Proton)

Choose x64/x86 to match the actual executable. Back up the old files then copy `gameinput.dll`, `SDL3.dll`, and `gameinput.ini` beside it. In Steam game launch options use **`WINEDLLOVERRIDES="gameinput=n,b" %command%`**. For non-Steam Wine use `WINEDLLOVERRIDES="gameinput=n,b" wine ./Game.exe`; configure the same variable in Batocera/UMU's existing per-game runner. Merge existing required overrides. See `INSTALL.md` inside the ZIP.

## Changes

- Published-state and trace-writer hardening from 0.1.1.
- Per-session build/architecture/host indication, poll timings, topology, output and trace health, 26 grouped API gaps and seven correlation refusal counters. Additive rc5 schema; no automatic deletion. Optional 16–1024 MiB log cap and 1000–60000 ms heartbeat.
- Offline `unified-log-report.exe`, API coverage matrix, unified journal browser in the independent Test Center build, improved installation and rollback guide.
- Concurrent SDK v0/v1 fixture through reconnect and explicit shutdown, two-session log retention and report checks; portable sanitizer suites.

No new production HID/Steam Input provider, expanded API coverage, adaptive default or change to Pulse/Held policies. The prior physical acceptance of 0.1.0 covers RENNSPORT/Batocera 44 only. 1.0.0 hardware, Wine/Proton and other games require independent reports, including reconnect and rumble. CI checks are not a physical certification. Report problems with precise version/configuration and a privately retained journal; share the offline summary only after review.
