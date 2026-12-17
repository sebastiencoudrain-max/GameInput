# Configuration roadmap — 1.3.0
Approved 2026-12-14. Preserve legacy defaults, Windows x86/x64 and the existing Proton environment conventions. No new runtime dependency intended.

## First implementation (CI passed at 90b4fd3, run 49318757602)
Place an optional file named gameinput2xinput.ini next to the loaded gameinput.dll (not the working directory). Each separately installed DLL can have its own settings. The file is read once on first API use, not in DllMain. Restart the game to apply changes. No file is written by the DLL.

```ini
[General]
MultiPad=false
[Hotplug]
Enabled=false
PollingInterval=100
[Logging]
Enabled=true
Level=Info
MaxFileSizeMB=5
MaxFiles=3
Console=true
```

Boolean INI values: true/false, yes/no or 1/0, case insensitive. Missing or invalid values use legacy defaults. PollingInterval is an integer 25–5000 milliseconds; default 100. Only autonomous discovery uses this interval; it does not change foreground read timing. Hotplug requires MultiPad and still pins the module until process exit.

Environment variables override the file: GAMEINPUT2XINPUT_MULTIPAD, GAMEINPUT2XINPUT_HOTPLUG, GAMEINPUT2XINPUT_LOG (exact 0 or 1; invalid explicit values retain historical defaults), GAMEINPUT2XINPUT_HOTPLUG_INTERVAL (valid range only; otherwise use INI/default). Architecture confirmed by maintainer: one game installation = one local DLL = one local INI. Shared-DLL executable profiles, global configuration and registry-based settings are explicitly out of scope. The editor will select the game's DLL and edit only its adjacent INI.

## Remaining stages
1. Validate actual DLL configuration integration, including working directory independence and Unicode paths; parser CI passed.
2. Advanced logging implemented; CI pending. Expose effective settings and provenance in diagnostics.
3. Verify severity filtering, rotation and DLL-local file placement.
4. Native graphical configuration editor with validation and explicit save.
5. Performance dashboard and compatibility diagnostics.
6. Final regression, ABI and memory audit; publish RC1 and separate maintenance branch. Physical Windows/Proton acceptance remains deferred.

Calibration/remapping stays in 1.4.0; COM/API expansion in 1.5.0. No claim of full GameInput compatibility.

## Logging implementation (CI pending)
Levels Off, Error, Warning, Info, Debug, Trace select the existing log message threshold; additional debug/trace instrumentation is future work. GAMEINPUT2XINPUT_LOG_LEVEL overrides valid INI levels. Enabled=false or LOG=0 disables all logging; Level=Off also disables it. Console defaults to true. Log files are now appended beside the DLL rather than truncated in the working directory. File size limit 1–100 MiB, default 5; MaxFiles counts archived files (0–9, default 3), in addition to the active gameinput.log. Rotation shifts numbered archives. Existing older archives beyond a newly lowered retention setting are not automatically deleted. File errors drop the affected record, without failing the game API; console may still work. No shared-directory multiprocess writer guarantee. No runtime exports or dependency changes intended. Restart to apply settings.

## Local graphical configuration editor (development, CI pending)
Select an existing game DLL with Browse in the Test Center, then click Configuration. No DLL load is required to edit its adjacent gameinput2xinput.ini. The native dialog reads only stored settings and defaults, not temporary diagnostic environment overrides. It exposes multi mode, autonomous hotplug, interval, logging, severity, console, size and archive count. Defaults and Reload modify the form only; Cancel does not write; Save INI validates ranges and writes through a sibling temporary file before replacing the target, preserving unrelated keys via the Windows profile API. Restart the game to apply changes. The Test Center's existing Load DLL controls still explicitly override runtime modes and disable logging for diagnostic use. Effective-settings/provenance display is a later milestone. Editor currently uses native Windows controls, not a fully themed panel; saving is limited by the Win32 temporary-file path limit. CI exercises dialog creation and file persistence, not actual interactive use or Proton behavior.
