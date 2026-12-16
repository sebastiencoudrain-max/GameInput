# GameInput unified — 0.1.0-beta.1

First integration beta milestone: **shared backend value contract**, not an installable unified gameinput.dll. Use the existing XInput stable 1.5.0 or SDL3 POC 0.7.0 for games; the two upstream runtime builds are intentionally unchanged.

## Boundary
- `backend.hpp` exposes the exact pinned portable SDL3 contract under the neutral namespace alias `gameinput_backend`. No SDL SDK or Windows dependencies at this boundary. There is one definition, not an independently maintained copy.
- `xinput_backend.hpp` implements this contract with injectable XInput transport. Four logical slots (IDs 1–4), connection epochs, state-change snapshots, explicit incomplete inventory, immutable reads, scoped leases and separate output outcomes.
- `xinput_win32.hpp` adapts actual native XInput function signatures through caller-provided function pointers. No static XInput or SDL imports; the eventual facade will control DLL loading and lifetime. Tests use synthetic functions, not physical hardware.
- The existing `gi_sdl::SdlPort` implements the very same interface. A cross-backend test compares actual SDL virtual inputs with injected XInput inputs through `InputSession`.
- XInput axes use the legacy normalization (no SDL Y inversion); triggers retain native 8-bit scaling. Native mapping parity is checked against the existing conversion function for all 65,536 button masks.
- VID/PID/revision are unknown for XInput, not fabricated. Slot and epoch are logical identities, not physical proof. Inventory errors preserve last confirmed snapshots with partial status. A confirmed disconnect invalidates its lease.
- The new XInput adapter supports two motor requests only and returns unsupported for trigger channels; old DLL's four-to-two mixing stays untouched. Shared facade compatibility policy is a later milestone. XInput has no hardware timeout in its API: pulse expiry is serviced by regular owner polling, and explicit close stops owned outputs. No autonomous scheduler is implemented here. If a stop fails, it is reported and the owning transport must retry before teardown. Never install this test adapter as a game runtime.

## Tests

Portable Linux:
```sh
g++ -std=c++17 -Wall -Wextra -Werror -pedantic -pthread unified/tests/xinput_backend_tests.cpp -o unified-tests
./unified-tests
```
Windows CI: same portable tests and injected Win32 adapter/mapping parity on x86/x64. SDL3 CI: shared boundary virtual-gamepad test and existing upstream SDL3 regression tests. No physical input or output tests in this milestone.

## Next beta milestones

1. Shared contract and XInput adapter (beta.1).
2. Shared COM facade v0/v1, preserve legacy behavior, exclusive INI selection, optional SDL3 load. Require XInput-only mode to succeed without SDL3.dll.
3. Auto-selection with explicit fallback policy, diagnostics and no hot switch by default.
4. Hybrid ownership only after identity/correlation validation; one input/output owner for each logical device.
5. Cross-backend stress, actual games and distribution tests before stable.

Continue independent specialized development; do not merge the beta branch into stable.
