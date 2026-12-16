# GameInput2XInput 1.5.0 RC1

Candidate for maintainer's physical acceptance on Batocera 44. Not a stable release.

- SDK-audited v0/v1 COM identity and versioned API entry points, independent Win32 and x64 SDK clients.
- Immutable observed-gamepad readings in v1, current/next/previous history, bounded callback delivery; optional multi-controller mode, threshold-zero reading callbacks in v0 multi.
- Legacy v0 single-controller mode preserved for RENNSPORT; opt-in multi and autonomous hotplug unchanged in intent.
- Automated build, export, SDK, COM and simulated regression tests on x86 and x64 gate release publication.

[Physical acceptance checklist in French](docs/RC1_TEST_CHECKLIST_FR.md) · [API limitations](docs/GAMEINPUT_V1.md) · [Changelog](CHANGELOG.md)

Physical acceptance, full GameInput v1 implementation, concurrent multiplayer, other Linux distributions, and formal 1.4 validation are still pending. Latest stable remains 1.3.0. Do not replace the known-good DLL without backing up it and its configuration.
