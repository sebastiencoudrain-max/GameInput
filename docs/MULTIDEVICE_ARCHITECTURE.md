# XInput multidevice architecture — milestone 2 / Architecture multimanette

The previous four-slot state bank and standalone diagnostic passed CI on x86 and x64 at 7293a06. The current milestone adds an **opt-in** multi-device API prototype on dev. No stable release is changed.

## Modes

- Default (unset or 0): legacy virtual device, first available XInput slot, legacy enumeration even without hardware.
- `GAMEINPUT2XINPUT_MULTIPAD=1`: four fixed bindings to logical slots 0–3. One stable-in-process GameInput device, ID and mutable reading object per slot. Only connected slots are announced at explicit enumeration. The callback runs synchronously outside the I/O mutex. The setting is read once on first GameInputCreate; restart to change.

A common slot bank and I/O lock serialize hardware access. Fixed bindings never switch to another slot if disconnected. Each binding has its own next-reading cursor; sequence and timestamp are taken from its slot. FindDeviceFromId resolves the synthetic slot ID, including a currently disconnected slot. IDs 2–5 are logical, not physical identity; the legacy ID is 1. VID/PID and labels remain the existing virtual Xbox metadata. Rumble targets the explicit device's slot and uses classic two-motor mixing. It refreshes slot connectivity before sending. XInput slot reuse cannot distinguish replacement hardware.

## Limitations

This is not full GameInput. Current/next readings require an explicit device and still use mutable reading objects; unsupported input kinds and reference-history semantics are not redesigned. Enumeration is a synchronous one-shot snapshot (including requests for asynchronous enumeration); no live hotplug callbacks or real unregister implementation. A no-enumeration request produces no callbacks in multi mode. Re-enumeration is necessary to discover changes. Full COM reference counting, aggregate readings, historical snapshots and newer ABI support are deferred. Some games may rely on these features; no claim of game compatibility until tested.

## Testing

Mock tests compile the same implementation with injected XInput functions, checking four distinct objects/IDs, enumeration filters, matching reading ownership, independent states/sequence cursors, isolated rumble and stops, disconnect/reconnect, no hardware and legacy behavior. No test hooks are exported by the DLL.

For physical tests set GAMEINPUT2XINPUT_MULTIPAD=1, use gameinput_test.exe with --list or --watch, compare against the four XInput slots, and test each device with explicit bounded --rumble pulses. Enumeration indices are not necessarily slot numbers. Restart the tool after changing connected controllers to refresh its inventory. See [GAMEINPUT_TEST.md](GAMEINPUT_TEST.md). Actual physical identity, motor routing and game compatibility remain unverified.
