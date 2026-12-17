# XInput multidevice architecture — milestone 3 / Architecture multimanette

The four-device API and diagnostic passed CI on x86/x64 at 423a70a: https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49288889823 . This milestone improves reading semantics only in opt-in multi-device mode. Stable 1.1.0 and legacy default mode are unchanged.

## Modes and identity

- Default (unset or 0): legacy virtual device, first available XInput slot, legacy mutable reading and explicit-device behavior.
- `GAMEINPUT2XINPUT_MULTIPAD=1`: four fixed bindings to logical slots 0–3. One stable-in-process device and synthetic ID per slot. Only connected slots are announced at explicit enumeration. The callback runs synchronously outside the I/O mutex. Restart to change the setting.

A common slot bank and I/O lock serialize hardware access. Fixed bindings never switch to another slot if disconnected. FindDeviceFromId resolves logical IDs 2–5 (legacy ID 1), including disconnected slots. VID/PID and labels are virtual Xbox metadata, not physical identity. Rumble targets the explicit device, refreshes connectivity and mixes onto two motors.

## Current and next readings (multi mode)

- GetCurrentReading(GameInputKindGamepad, nullptr, ...) polls connected slots immediately and retries known-empty slots at most once per 100 ms during unfiltered reading. It selects the most recently observed changed sample. A device filter polls that slot only. Unsupported kinds return READING_NOT_FOUND; unknown devices return DEVICE_NOT_FOUND; an explicitly disconnected device returns DEVICE_DISCONNECTED.
- Each captured sample is immutable: buttons, axes, triggers, per-slot sequence and microsecond timestamp are copied together. Repeated acquisition of the same captured sample returns the same object with an additional reference. Call Release for each successful acquisition. The reading supports IUnknown/IGameInputReading QueryInterface and atomic reference counting. Device and GameInput objects still use the legacy lifetime scheme.
- GetNextReading uses the supplied reference, not a shared consumption cursor. It selects the earliest newer retained sample matching the filter. With no filter it may return another controller. Two callers starting at the same reference can retrieve the same next sample. A missing reference gives E_POINTER; an unrecognized/expired reference gives REFERENCE_READING_TOO_OLD. The held reading itself remains readable after eviction or disconnect.
- A monotonic internal observation ordinal resolves equal timestamps; public per-slot sequence counters remain independent. First observations in one scan are ordered by slot scan order. This is observation order, not actual hardware event time.
- Up to 64 captured samples are retained in a bounded journal, plus one latest cached snapshot per slot. Only samples obtained when a reading request polls a slot are captured; status/output/enum polls may observe state without creating a reading, and intermediate packets can be lost. Disconnected slots and old connection generations are excluded when choosing new readings. The journal is not a full native 500 ms history; GetPreviousReading and GetTemporalReading remain unsupported. A quiet slot's cached latest reading can still be used as a reference after journal eviction, unless a newer observation was evicted in the requested stream. A per-slot conservative watermark then returns REFERENCE_READING_TOO_OLD to force resync. Intermediate uncaptured events can still be missing.

Reference API design: https://learn.microsoft.com/en-us/gaming/gdk/_content/gc/input/overviews/input-readings . This is a conservative approximation, not complete native GameInput compliance.

## Limits and testing

Enumeration remains synchronous, one-shot, no live hotplug callbacks or real unregister. No aggregate-device creation, full device/COM ownership, newer GameInput ABI or physical identity guarantees. Mock tests check four objects/IDs, enumeration filters, per-slot input and rumble, current/next with and without filters, immutable snapshots, reference counting, ordered traversal, independent consumers, concurrent reads, disconnect/reconnect and eviction. Bank tests cover equal clock timestamps. No test hooks exported in DLL.

Set GAMEINPUT2XINPUT_MULTIPAD=1 and use gameinput_test.exe for list/watch and bounded rumble tests. Restart after changing connected devices to refresh its inventory. The current diagnostic uses explicit-device current readings; the new --stream mode traverses unfiltered current/next readings, with source attribution, measured diagnostic rates and optional CSV export. See [GAMEINPUT_TEST.md](../compatibility/GAMEINPUT_TEST.md). Real hardware routing and game compatibility remain unverified.

Explicit device reads, status, enumeration and rumble bypass the empty-slot cooldown. Connected devices are never intentionally throttled by this optimization. An unexpected Win32 backend error is returned for explicit reads; unfiltered reads skip failed slots when healthy samples exist, or return the first unexpected error if none are available. No persistent hotplug notification is added.
