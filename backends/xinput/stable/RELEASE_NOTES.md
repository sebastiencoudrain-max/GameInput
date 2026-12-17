# GameInput2XInput 1.5.0 — stable

Promoted by the maintainer from the physically tested [1.5.0 RC1](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.5.0-rc1) (source `6d94bf96389f2abaf70e95a548af5b7c8b416ac1`). Only release metadata, documentation and publication workflow are changed for 1.5.0. No new runtime or backend changes.

## Accepted scope — 16 December 2026

RENNSPORT, Batocera 44 / Proton, single-player gameplay. Maintainer reports three controllers responding individually (two Xbox 360 USB and one Xbox Wireless Bluetooth), both with and without the local Bluetooth-priority service, with `MultiPad=1` and `Hotplug.Enabled=0`. In-game Bluetooth and USB reconnection, physical vibration, and repeated game start/exit passed in this profile. The default legacy mono mode exposes only one virtual controller, as designed. For this game the recommended local INI is:

```ini
[General]
MultiPad=1

[Hotplug]
Enabled=0
```

Other games may need different settings. The default remains unchanged. This test does not establish simultaneous multiplayer, all controller types, physical motor-channel independence or vibration stop on exit, autonomous hotplug, Windows physical acceptance, other Proton distributions, complete GameInput ABI/API conformance or formal 1.4 acceptance. SDL3 POC and the Gameinput convergence branch are separate experimental work.

## Changes since 1.3.0

- v0 COM reference ownership, versioned v1 interface views sharing object identity.
- Versioned immutable observed-reading journal, current/next/previous, typed callbacks and explicit errors for unsupported behavior.
- Independent SDK clients and v0/v1 ABI, lifecycle, regression, dependency, packaging gates on x86 and x64.
- Partial APIs; see [limitations](docs/GAMEINPUT_V1.md). Backup any local DLL/config, choose game EXE architecture, use only permitted game-local loading. Restore [1.3.0](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.3.0) if needed.

[Physical validation record](docs/COMPATIBILITY.md) · [French installation guide](docs/INSTALLATION_LINUX_FR.md) · [Changelog](CHANGELOG.md)
