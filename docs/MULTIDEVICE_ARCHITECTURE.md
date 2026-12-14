# XInput multidevice architecture — milestone 1 / Architecture multimanette

The development DLL now stores four independent logical XInput slot states in xinput_slots.h. A state includes the last sample, connectivity, a monotonic per-slot sequence and microsecond timestamp. The bank takes injectable polling, clock and rumble functions for hardware-independent tests. Its owner serializes operations with the existing I/O mutex.

The existing legacy virtual device still selects the first available XInput slot and maintains a monotonic virtual-device sequence across reselection. It does not expose four devices yet. A rumble request targets its selected slot only; invalid and known disconnected slots reject output. XInput slot reuse does not establish a persistent physical device identity.

Next milestones: separate stable-in-process GameInput device objects and IDs per logical slot, independent reading state and explicit-device routing, enumeration of connected slots (with a reviewed compatibility strategy for single-device games), then controlled hardware testing. COM ownership, immutable reading history and asynchronous hotplug are not implemented by this refactor.

Tests cover distinct samples with identical packet numbers, unchanged packets, wraparound, disconnect/reconnect, per-slot routing, repeated stops and error propagation. CI does not verify physical routing. No additional DLL dependencies are intended.
