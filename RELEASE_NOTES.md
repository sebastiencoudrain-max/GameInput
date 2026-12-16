# GameInput2XInput 1.5.0-dev — development baseline

This development cycle targets GameInput interface and ABI compatibility. The
v0 COM milestone implements IUnknown identity and client references, preserving
the process/module-owned engine, embedded devices and legacy reading anchors.
Immutable snapshots own a device reference and keep their independent lifetime.
A module must remain loaded while callers hold references; autonomous mode
retains its existing opt-in process pin. No v1 interface is exposed yet. The CI SDK inventory builds independent
clients against the checked-in header and official v0 and v1 headers, in
addition to the existing build, tests and PE checks. Reports are not proof of
runtime COM conformance or physical compatibility.

Stable release: [v1.3.0](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.3.0).
Use the stable release for ordinary gameplay. Development builds are
pre-releases and do not replace Latest. See the changelog for subsequent work.
