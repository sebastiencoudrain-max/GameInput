# 1.3.0 — hotplug and reconnect roadmap

Base: published 1.2.0-RC1 (b29b6db1c2a8aab1c0331970ebfdcaf41cc825ea), CI run 49303988963. Development only, no promotion of stable. Legacy default and opt-in multi-device mode must remain compatible.

## Stages

1. Implemented the confirmed-presence transition model in the shared XInput bank, fake-clock regression tests and proposed callback contract (below). CI pending.
2. Build a thread-safe subscription registry with unique tokens, filters, bounded lifetime and reentrant callbacks invoked outside the backend lock; define stop/unregister guarantees and timeout behavior. Test callbacks that call back into the API.
3. Integrate notifications with observed slot transitions. Evaluate bounded polling worker versus call-driven observation; no thread starts from DllMain. Design explicit safe shutdown/unload before choosing a worker. Test duplicate suppression, reconnection, generation changes and concurrent registration/cancellation.
4. Update diagnostic and graphical test center to display connected/disconnected transitions and notification history; compare polling latency and idle CPU usage. Keep XInput slot identity distinct from physical hardware.
5. Stress, regression, audit and package 1.3.0 candidate, then separate maintenance branch. Physical acceptance remains pending.

Do not claim physical identity across reconnects: XInput cannot establish it from the logical index alone. No complete native GameInput ABI or asynchronous behavior is promised until validated. The baseline build 44bf4f9 passed CI and was published; the first transition implementation is internal only.

## Milestone 1 — observed topology

Every existing Bank::Poll path (read, status, enumeration and fixed-slot rumble) observes the result. Presence starts Unknown, becomes Absent on ERROR_DEVICE_NOT_CONNECTED, Present on ERROR_SUCCESS. Initial absence is silent; first presence and subsequent confirmed transitions increment a global transition order. A confirmed connection increments the topology generation. Repeated state and unexpected errors do not create events. Unexpected errors still invalidate the readable sample and block output exactly as in RC1. Recovery from an unexpected error can advance the existing reading generation without changing the topology generation. Connection timestamp reuses the sample timestamp; a confirmed disconnect obtains a timestamp only once. The tracker stores the last transition per slot, not a queue; intermediate transitions between observations cannot be reconstructed. No new polling threads, external APIs, dependencies or changes to callback behavior in this milestone. Internal topology observation is available in both modes but the legacy virtual device stays unchanged.

## Proposed callback contract for milestone 2 (not yet implemented)

The committed header defines currentStatus/previousStatus and GameInputDeviceConnected (bit 1) vs GameInputDeviceNoStatus (zero); there is no separate disconnected bit. In opt-in multi mode, support Gamepad + Connected-bit filters, null device (all) or one known fixed device. Proposed notification criterion is a change of the Connected bit, including disconnect to zero. Blocking enumeration reports currently observed connected slots before returning; NoEnumeration subscribes only to later transitions. Async enumeration needs an explicit delivery design and should not be advertised as native async until implemented. The legacy one-device path remains compatible. A successful registration must own a unique token and a bounded subscription lifetime. Stop prevents new callback starts; unregister must wait for in-flight calls or return false on timeout. A callback unregistering itself must not deadlock; exact return semantics will be specified by implementation/tests. Callback code must run outside backend/registry locks. Do not add a background worker until shutdown and module lifetime are designed; GameInput/Device COM lifetime remains incomplete. These are project-subset design targets, not claims about full Microsoft ABI conformance.
