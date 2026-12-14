# Configuration roadmap — 1.3.0
Approved 2026-12-14. Preserve legacy defaults, Windows x86/x64 and the existing Proton environment conventions. No new runtime dependency intended.

## First implementation (CI pending)
Place an optional file named gameinput2xinput.ini next to the loaded gameinput.dll (not the working directory). Each separately installed DLL can have its own settings. The file is read once on first API use, not in DllMain. Restart the game to apply changes. No file is written by the DLL.

```ini
[General]
MultiPad=false
[Hotplug]
Enabled=false
PollingInterval=100
[Logging]
Enabled=true
```

Boolean INI values: true/false, yes/no or 1/0, case insensitive. Missing or invalid values use legacy defaults. PollingInterval is an integer 25–5000 milliseconds; default 100. Only autonomous discovery uses this interval; it does not change foreground read timing. Hotplug requires MultiPad and still pins the module until process exit.

Environment variables override the file: GAMEINPUT2XINPUT_MULTIPAD, GAMEINPUT2XINPUT_HOTPLUG, GAMEINPUT2XINPUT_LOG (exact 0 or 1; invalid explicit values retain historical defaults), GAMEINPUT2XINPUT_HOTPLUG_INTERVAL (valid range only; otherwise use INI/default). No global config or executable-specific override for shared DLL installs yet.

## Remaining stages
1. Validate configuration parser and actual DLL integration, including working directory independence and Unicode paths.
2. Extend per-game configuration for shared installs if needed; expose effective settings and provenance in diagnostics.
3. Logging severity and bounded rotation without changing default behavior.
4. Native graphical configuration editor with validation and explicit save.
5. Performance dashboard and compatibility diagnostics.
6. Final regression, ABI and memory audit; publish RC1 and separate maintenance branch. Physical Windows/Proton acceptance remains deferred.

Calibration/remapping stays in 1.4.0; COM/API expansion in 1.5.0. No claim of full GameInput compatibility.
