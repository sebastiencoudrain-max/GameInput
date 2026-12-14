# GameInput2XInput 1.2.0-RC1

Release candidate / version candidate — not stable. Publication is gated by successful x86 and x64 jobs. The existing stable v1.1.0 remains the recommended default and is not modified.

## Changes since 1.1.0

- Optional four-slot logical XInput support with independent GameInput device IDs and input/output routing. Default behavior is the legacy one-device mode.
- Immutable reference-counted gamepad readings in multi mode, bounded 64-sample observed journal, current/next traversal and conservative expiry detection.
- Known-empty slot probing limited to one retry per 100 ms in global scans; active devices are not intentionally throttled.
- Snapshot lifetime, mixed contention and API regression suites; audited PE imports, architecture and public exports.
- Native graphical GameInput Test Center (Xbox Series-inspired original artwork), console diagnostic with CSV and API timing, synthetic benchmark and generated controller preview.

## Packages

The named tag v1.2.0-rc1 is created only after both build jobs succeed. Full x86/x64 archives include gameinput.dll, three test executables, docs, benchmark report, ABI/import reports, SHA256.txt and SOURCE.txt. Tools-only archives are provided separately, plus exact source and archive checksums. The candidate is immutable once published; further fixes require a new candidate or development identifier.

## How to test

Choose the architecture of the game executable. Back up the existing DLL. For opt-in multidevice testing, set GAMEINPUT2XINPUT_MULTIPAD=1 before process start; set GAMEINPUT2XINPUT_LOG=0 for timing. Default mode preserves the legacy one-device model. Double-click tools/gameinput_test_center.exe to test direct XInput or select a trusted matching project DLL. See the French and English guides.

## Outstanding limitations

No full native GameInput implementation, no persistent hotplug callbacks, no complete COM lifetime management, no lossless asynchronous reading history, no physical identity guarantee across logical slot reuse. Classic rumble mixes four requested channels into two physical XInput channels. Guide and Share are decorative. No claim of physical input lag, Wine UI compatibility, or game/controller acceptance. Controlled physical testing is deferred to a separate phase at the maintainer's request. CI cannot replace it.

Do not promote to stable until the maintainer makes a separate release decision after reviewing evidence. Record individual test results in docs/COMPATIBILITY.md.
