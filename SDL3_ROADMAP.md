# SDL3 roadmap / Feuille de route SDL3

**Status: no SDL3 code, dependency or functional SDL3 binary yet.** The branch retains an older XInput-based snapshot. Its build must not be presented as SDL3. No stable version 1.1.0 is affected.

## Design goals

Independent of Steam, multiple device identities, actual connection events, coherent reading snapshots and optional four-channel rumble. First validate a standalone SDL3 Windows test executable under the target Wine/Proton environment. A Windows SDL3 DLL under Wine may use Windows input APIs rather than native Linux SDL devices; do not assume direct hidraw access.

## Proposed stages (not implemented)

1. Bring forward validated common fixes from dev after review; isolate backend abstraction and versioning.
2. Select/pin SDL3 version and verify license and x86/x64 build/redistribution options. Prefer minimal dependencies; audit DLL imports and package distinct experimental artifacts.
3. Build a standalone enumeration/read test using SDL3 gamepad APIs and compare physical USB/Bluetooth visibility under Windows and Wine.
4. Implement stable device association, connection events and threading/event pumping; avoid duplicate devices and double input.
5. Map axes/buttons and expose proper GameInput readings; verify ordering and disconnect behavior using mock tests before game integration.
6. Evaluate SDL_RumbleGamepad, SDL_RumbleGamepadTriggers and capability queries on actual controllers; ensure bounded intensities, stop, and safe fallback.
7. Validate multiple controllers, reconnect, old GameInput ABI compatibility and comparison with classic XInput before considering any merge.

Reference: https://wiki.libsdl.org/SDL3/CategoryGamepad . SDL3 API and transport capabilities depend on the eventual pinned version and backend. No installation instructions for SDL3 are provided because no implementation is available.
