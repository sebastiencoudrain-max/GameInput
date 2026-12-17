# GameInput unified 0.1.0 — stable / première stable

First unified stable, promoted by the maintainer from RC5 (`e553a90`). Runtime logic, configuration defaults and backend pins are unchanged. Final packages are rebuilt with stable version metadata for Windows x86 and x64.

- Partial GameInput v0/v1 compatibility, XInput and SDL3 3.4.22, Auto and conservative Hybrid selection.
- Hotplug/reconnection, bounded history and RC5 quiet-current fix.
- Per-game INI, opt-in experiments (Held, adaptive ownership, shared SDL); shipped profile keeps Observe, XInput primary and Pulse 250 ms.
- Aggregate logs, capped at 64 MiB per launch; delete or archive earlier files as needed.

**Validated scope / Périmètre validé :** maintainer-reported RENNSPORT on Batocera 44 / Proton with one and two controllers, functional inputs, reconnection and vibration. This applies to the RC5 runtime, not an independent hardware test of the rebuilt stable binaries. Rumble intensity has not been quantified. Native Windows, other Linux distributions, other games, complete SDK conformance and simultaneous multiplayer are not certified. Experimental options are not part of stable acceptance.

**Installation :** choose the archive matching the actual game EXE architecture; back up the game-local DLL and INI, then copy gameinput.dll, SDL3.dll and gameinput.ini beside the game EXE where local DLL replacement is permitted. Preserve existing Wine/Proton override if needed. Never install into a system directory. [Guide](https://github.com/sebastiencoudrain-max/GameInput/blob/main/unified/README.md) · [Community compatibility](https://github.com/sebastiencoudrain-max/GameInput/blob/main/docs/compatibility/COMMUNITY_COMPATIBILITY.md).

The independently maintained [XInput stable 1.5.0](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/v1.5.0) remains available; [RC5](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/gameinput-unified-0.1.0-rc.5) remains a rollback reference. Community compatibility project, not the Microsoft GameInput runtime.
