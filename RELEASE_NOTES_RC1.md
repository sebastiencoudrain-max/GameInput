# GameInput2XInput 1.3.0-RC1

Release candidate, not stable. The corrected development baseline 03a036af1de8 passed both Windows builds, all tests and publication (CI 49330618127); the matching maintenance runtime 99cc74d3fe97 passed both builds (49330628473). The named candidate must pass its own final CI. Stable v1.1.0 remains unchanged.

## Changes since 1.2.0-RC1

- Confirmed logical-slot hotplug/reconnect transitions, bounded device subscription registry, stop/unregister and call-driven notifications in multi mode.
- Optional autonomous monitoring, lazy worker, configurable interval, idle parking and explicit module pin until process exit.
- Per-game DLL-local INI, environment precedence, logging levels and rotation, independent logs. Isolated concurrent log records.
- Seven-module native Test Center with Xbox Series-inspired controller visualization, hotplug history, graphical INI editor and resolved settings preview, API percentile charts, severity-filtered logs, PE/architecture/export/import/version/SHA-256 diagnostics and exportable report.
- Resizable scrollable main workspace, dark palette, optional Rich Edit log colors with plain fallback.
- Fix reported Windows 11 flicker and click-related crash: reusable GDI back buffer, guarded layout, reduced stack use and isolated window command handling. Extended native click/focus smoke tests; maintainer reported the corrected development build apparently resolves the issue.
- Expanded lifecycle, snapshot, concurrent logger, actual per-game DLL load/unload, GDI resource and ABI/import tests. See docs/AUDIT_1.3.0.md.

## Installation and testing

Select the actual game EXE architecture (x86 or x64), verify SHA256.txt in the full extracted package and preserve the original DLL. Copy gameinput.dll beside the executable that loads it. Optionally copy SHA256.txt and create gameinput2xinput.ini next to this DLL. Each game has its own DLL/INI/logs; no global installation or registry changes.

Default remains one legacy virtual controller, logging enabled, autonomous mode off. To test multiple controllers, enable MultiPad in the local INI; autonomous hotplug requires both MultiPad and Hotplug.Enabled. Restart the game after changes. Under Wine/Proton merge gameinput=n,b into existing overrides without removing others. See the French and English user guides. Test Center can inspect the DLL and edit configuration without loading it.

## Package and validation policy

The named tag v1.3.0-rc1 is created only after both candidate architecture jobs pass and checksums are verified. Full x86/x64 packages, tools-only x86/x64 packages, exact source archive and archive checksum manifest are published as a pre-release, never Latest. No existing release or tag is overwritten. No stable merge. Subsequent named candidates require a version bump and manual dispatch, not ordinary maintenance pushes.

## Remaining limitations

Partial legacy GameInput ABI; incomplete COM lifetime and API coverage; async enumeration approximated synchronously; bounded history and callback queues; XInput indices are logical slots, not physical identity. Autonomous mode intentionally pins the DLL until process exit. Client context/code must survive successful unregister. Console/file log writes are synchronous. API benchmarks do not measure physical input-to-display latency. The GUI uses a scrollable canvas, not full responsive or per-monitor DPI support. Physical Windows/Batocera/Proton acceptance and long-running process memory measurements remain pending. A candidate is not a stable recommendation; controlled physical tests are deferred to the maintainer's separate acceptance phase.
