# GameInput2XInput 1.3.0 — stable

Maintainer accepted 14 December 2026. Runtime engine unchanged from RC1 bc860945d3a3, which passed x86/x64 CI and publication. This stable release is rebuilt with final metadata and full CI. Previous v1.1.0 remains available for rollback.

## Physical test report / Recette physique

RENNSPORT: Xbox One controllers, both arcade controllers, and Oniverse Walli XHD-9017 Wireless Controller correctly detected and usable. Disconnect/reconnect restores assignment; replacing a disconnected controller with another works. One controller in use at a time; multiplayer was not tested. See docs/COMPATIBILITY.md for scope and missing details.

## Changes

- Opt-in support for up to four XInput slots; legacy behavior default.
- Hotplug/reconnect callbacks; optional autonomous monitoring.
- Per-game INI, rotating logging and graphical Test Center (configuration, topology, performance, logs, compatibility and integrity checks).
- Windows 11 rendering and click-crash fixes; new regression tests.

## Known limits

Partial GameInput API/COM implementation. Logical slots are not persistent physical identity. Autonomous mode intentionally pins the DLL until process exit. Physical simultaneous multiplayer, vibration, latency and additional games remain to be tested. No HID correlation or calibration engine is included. See validation and audit documents. Choose package according to executable architecture, back up existing DLL and verify SHA-256. Stable promotion approved within documented scope, not a universal compatibility guarantee.
