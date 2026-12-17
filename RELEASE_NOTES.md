# GameInput2XInput 1.5.0-dev — development baseline

This development cycle targets GameInput interface and ABI compatibility. The
v0 COM milestone implements IUnknown identity and client references, preserving
the process/module-owned engine, embedded devices and legacy reading anchors.
Immutable snapshots own a device reference and keep their independent lifetime.
A module must remain loaded while callers hold references; autonomous mode
retains its existing opt-in process pin. v1 interfaces are exposed via QueryInterface with distinct SDK vtables and common identity. Current/next/previous immutable observed snapshots and typed gamepad reading callbacks are implemented in v1; v0 multi also receives previous reads and threshold-zero callbacks. The v0 legacy path is preserved. Support remains partial. The CI SDK inventory builds independent
clients against the checked-in header and official v0 and v1 headers, in
addition to the existing build, tests and PE checks. Independent v1 DLL and simulated controller tests gate publication. Reports and automated checks do not establish full runtime COM conformance or physical compatibility. See [v1 limitations](docs/development/GAMEINPUT_V1.md).

The named [1.5.0-RC1](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.5.0-rc1) was published after [exact-revision CI](https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49789024298). See [candidate notes](RELEASE_NOTES_RC1.md) and [acceptance checklist](docs/compatibility/RC1_TEST_CHECKLIST_FR.md). Physical acceptance is still pending. Later dev builds need not contain the identical candidate binaries.

Stable release: [v1.3.0](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.3.0).
Use the stable release for ordinary gameplay. Development builds are
pre-releases and do not replace Latest. See the changelog for subsequent work.
