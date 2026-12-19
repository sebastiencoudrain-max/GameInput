# GameInput 1.5 — v0/v1 coverage and limitations

Both interfaces use the archived Microsoft.GameInput 4.1.324 header contract; production v0 keeps the pinned historical header. Separate v1 views share identity and references with v0. The official SDK is a build-only dependency, not a linked runtime. Since unified 1.4.0-rc.1 a partial v2 view and `GameInputInitialize` are also provided (see `unified/README.md`); v3+ are not advertised. The table below describes the standalone XInput 1.5 DLL; the unified candidates 1.1–1.5 add dispatcher, focus policy, Guide/system-button callbacks, sensors and wheels (see `unified/README.md`).

| API/behavior | v0 default (one virtual device) | v0 multi | v1 default | v1 multi |
|---|---|---|---|---|
| IUnknown and factory/QI | Supported | Supported | Supported | Supported |
| Device enumeration | One-shot virtual device | Logical slot events | One-shot virtual device | Typed logical slot events |
| Current/next gamepad reading | Historical mutable object, explicit device | Immutable journal | Real immutable journal, optional filter | Immutable journal |
| Previous reading | E_NOTIMPL | Observed journal | Observed journal | Observed journal |
| Reading callbacks | E_NOTIMPL | Zero analog threshold | Observed readings | Observed readings |
| Reading callback delivery | — | On capture; optional autonomous scan | On modern capture | On capture; optional autonomous scan |
| Stop/unregister callbacks | Historical device one-shot | Bounded registry | Bounded reading registry; one-shot device | Bounded shared registry |
| GetDeviceInfo / ID | Synthetic v0 info; legacy lookup E_NOTIMPL | Logical slot IDs | Immutable v1 info, logical ID 1 | Immutable v1 info, logical IDs 2–5 |
| Rumble | Two-motor mix | Per-slot two-motor mix | Same | Same |
| Raw reports, keyboard, mouse, wheel, sensor, guide/system button callbacks, focus, dispatcher | Not implemented / no-op per signature | Same | Same | Same |
| Raw axis/buttons, UI navigation, independent trigger motors | Historical v0 metadata can advertise capabilities not implemented | Same | Not advertised | Not advertised |
| Temporal reading (v0 only), platform-string lookup, force feedback effect, nonzero analog threshold | Not implemented | Not implemented | Not implemented where applicable | Not implemented where applicable |

A client that obtains the v1 view of an already-created **v0 legacy mutable reading** still has the same object and mutable semantics; v1 factory acquisition uses its immutable journal. History is 64 observed captures total, plus current per-slot cache. It is not the native continuously sampled half-second stream. Eligible readings stay within the current connection generation, expired references produce an explicit error. No false successful v1 reading when no XInput sample is available. The v0 legacy mode intentionally retains the historical virtual-device enumeration and mutable reading behavior for compatibility; v1 default virtual enumeration is also not a physical inventory.

Reading callbacks receive a borrowed reading; retain it with AddRef if needed. Queue references are owned until delivery or cancellation. A single shared registry with 64 subscriptions and 32 events per subscription keeps device/reading tokens distinct. Overflow stops the affected subscription rather than fabricating a complete stream. A token is required for retained subscriptions. Call-driven polling is default; a game depending exclusively on callbacks may need opt-in multi + autonomous hotplug, which pins the module until game exit. Autonomous scans use the existing configured interval, not native high-frequency streaming. Reentrant unregister cancels future delivery and returns false while executing; retry after return. Multi-mode asynchronous enumeration still delivers the initial enumeration synchronously (documented limitation); legacy device subscriptions remain one-shot.

Tests: official independent clients, simulated current/next/previous, immutable snapshot/ownership, disconnected and expired states, v0/v1 callbacks, reentry/concurrent cancellation and historical stress/ABI/GUI gates. No claim of complete Microsoft API conformance. Physical Windows/Proton and game compatibility require separate testing. See [RC acceptance checklist](../compatibility/RC1_TEST_CHECKLIST_FR.md) and [Microsoft API versioning](https://learn.microsoft.com/en-us/gaming/gdk/docs/features/common/input/overviews/input-versioning).
