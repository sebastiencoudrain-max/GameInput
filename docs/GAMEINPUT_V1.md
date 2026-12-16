# GameInput v1 — initial adapter contract (1.5 development)

The archived v1 interfaces in Microsoft.GameInput 4.1.324 are used directly at compile time. The export remains the original v0 GameInputCreate, including the x86 alias; the official v1 SDK's inline factory obtains v1 via QueryInterface. No additional import or runtime is intended. v2+ are not advertised.

Each v0 object embeds a separate v1 interface view. Both return the same canonical IUnknown and share the same reference count. A v1 reading still retains its device through the v0 snapshot owner. Conversion uses QueryInterface and owned references, not cross-version pointer casts or reinterpretation of metadata.

| Area | Initial v1 behavior |
|---|---|
| Input, reading, device IUnknown | Both supported IIDs and canonical IUnknown; unsupported IIDs fail |
| Current/next gamepad reading | Forward to existing XInput engine; legacy remains mutable, multi uses retained snapshots |
| Device lookup by logical ID | Legacy ID 1, multi IDs 2–5; not physical hardware identifiers |
| Device info | Separate immutable v1 metadata; synthetic Xbox identity, gamepad only, two rumble motors, no promises about raw controller arrays or PnP identity |
| Device status and device callbacks | Typed v1 callback forwarded through registry; multi hotplug and cancellation; legacy one-shot enumeration |
| Rumble | Existing two-motor mixing and per-slot routing; null stops output |
| Previous reading, reading/system/keyboard callbacks, dispatcher, platform-string lookup | Explicit E_NOTIMPL with cleared output where relevant |
| Force feedback motor/effect | No independent force feedback effect; unsupported result |
| Mouse, keyboard, racing wheel, arcade/flight stick, generic controller arrays, UI navigation | Not implemented |
| Focus policy | No operation, as in v0 |

Enumeration in multi mode is still synchronous even when async enumeration is requested; in legacy mode no-enumeration subscriptions are unsupported and unregister is not implemented. Legacy acquisition can return its virtual reading without hardware and its timestamp updates when state is polled. Further semantics and missing method work belong to the next development milestone. Physical game compatibility, Proton and simultaneous multiplayer are not established by CI.

References: [Microsoft versioning](https://learn.microsoft.com/en-us/gaming/gdk/docs/features/common/input/overviews/input-versioning), [official archived SDK header](https://github.com/microsoftconnect/GameInput/blob/4a3150cbe27d5fa7bad98dbacd79a40152e4b05e/include/v1/GameInput.h). CI compiles production and independent v1 client against the pinned NuGet SDK, while preserving the original v0 ABI gate.
