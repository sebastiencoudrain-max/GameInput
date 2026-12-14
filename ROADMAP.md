# Roadmap / Feuille de route

- **1.1.0 (master):** stable release accepted 2026-12-14; controlled compatibility testing after publication.
- **1.2.0 (dev):** next development target, simultaneous support for up to four XInput controllers. Standalone test utility and four-slot state bank passed x86/x64 CI. Opt-in multidevice mode now exposes connected fixed slots with distinct IDs, readings and rumble routing; legacy mode remains default. Four-device API tests passed x86/x64 CI (105854d / 423a70a). Implemented immutable multi-mode snapshots, optional device filtering, ordered next-reading and bounded observed history. Reading tests passed x86/x64 CI at 17cbfb9. Extended diagnostic with unfiltered stream traversal, source attribution, rate statistics and non-overwriting CSV reports. Next: validate diagnostic CI, audit 1.2.0 code and prepare controlled physical tests. Hotplug notifications remain deferred.
- Later provisional targets: 1.3.0 hotplug/reconnect; 1.4.0 configurable settings; 1.5.0 COM/API conformance; 1.6.0 device metadata. Order may change based on test results.
- Independent experiments: gameinput2steaminput (optional advanced rumble), gameinput2hid (read-only diagnostics/research), gameinput2sdl3 (planned SDL3 backend). No merge into stable without review.

Compatibility evidence is recorded in docs/COMPATIBILITY.md. Original upstream code remains archived on original.
