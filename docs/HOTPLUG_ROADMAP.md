# 1.3.0 — hotplug and reconnect roadmap

Base: published 1.2.0-RC1 (b29b6db1c2a8aab1c0331970ebfdcaf41cc825ea), CI run 49303988963. Development only, no promotion of stable. Legacy default and opt-in multi-device mode must remain compatible.

## Proposed stages (not implemented)

1. Review the committed legacy GameInput ABI callback registration, stop and unregister semantics; define supported subset and failure behavior. Add a deterministic fake-clock transition model for connection, loss, reappearance and unexpected backend errors, preserving logical-slot IDs.
2. Build a thread-safe subscription registry with unique tokens, filters, bounded lifetime and reentrant callbacks invoked outside the backend lock; define stop/unregister guarantees and timeout behavior. Test callbacks that call back into the API.
3. Integrate notifications with observed slot transitions. Evaluate bounded polling worker versus call-driven observation; no thread starts from DllMain. Design explicit safe shutdown/unload before choosing a worker. Test duplicate suppression, reconnection, generation changes and concurrent registration/cancellation.
4. Update diagnostic and graphical test center to display connected/disconnected transitions and notification history; compare polling latency and idle CPU usage. Keep XInput slot identity distinct from physical hardware.
5. Stress, regression, audit and package 1.3.0 candidate, then separate maintenance branch. Physical acceptance remains pending.

Do not claim physical identity across reconnects: XInput cannot establish it from the logical index alone. No complete native GameInput ABI or asynchronous behavior is promised until validated. The first 1.3.0-dev build is a versioned RC1-derived baseline, not a hotplug implementation.
