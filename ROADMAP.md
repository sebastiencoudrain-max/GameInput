# Roadmap / Feuille de route

- **1.1.0 (master):** stable release accepted 2026-12-14; controlled compatibility testing after publication.
- **1.2.0 (dev):** next development target, simultaneous support for up to four XInput controllers. Standalone test utility implemented; validate the new CI build and physical behavior. Next: isolate slot identity and per-device state, add mocked regression tests, then implement multi-controller enumeration and input/rumble. Preserve classic compatibility.
- Later provisional targets: 1.3.0 hotplug/reconnect; 1.4.0 configurable settings; 1.5.0 COM/API conformance; 1.6.0 device metadata. Order may change based on test results.
- Independent experiments: gameinput2steaminput (optional advanced rumble), gameinput2hid (read-only diagnostics/research), gameinput2sdl3 (planned SDL3 backend). No merge into stable without review.

Compatibility evidence is recorded in docs/COMPATIBILITY.md. Original upstream code remains archived on original.
