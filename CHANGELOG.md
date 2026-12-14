# Changelog

## 1.1.0 (unreleased)

- Fix NOMINMAX placement with precompiled headers.
- Normalize signed XInput thumbstick axes to the exact [-1, 1] range.
- Report QPC timestamps in microseconds and track changes including first sample, reconnect and packet wraparound.
- Compare reading sequence numbers instead of raw timestamps when looking for new gamepad readings.
- Move logging initialization out of DllMain, guard one-time logging and allow disabling logging via GAMEINPUT2XINPUT_LOG=0.
- Bound and round rumble values, including malformed floating-point inputs; continue mapping trigger effects onto two XInput motors.
- Add basic synchronization for polling and reading sequence tracking; this does not implement full COM ownership, immutable reading snapshots or hotplug callbacks.
- Embed file and product version metadata and add input math tests.
- Document Batocera usage and the reported RENNSPORT result with upstream 1.0.3.

Runtime validation on Batocera and Windows is pending. No new GameInput ABI or multiplayer support is claimed.
