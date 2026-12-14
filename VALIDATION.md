# 1.2.0 — development validation

This version starts from the 1.1.0 stable baseline. The historical 1.1.0 validation and release decision remain on [master](https://github.com/sebastiencoudrain-max/gameinput2xinput/blob/master/VALIDATION.md). New physical compatibility results must identify the tested version and commit; do not extrapolate 1.1.0 results to 1.2.0.

## Planned gates

- [ ] Build/test x86 and x64 and retain the two-import audit.
- [ ] Design a standalone GameInput test utility.
- [ ] Define and test slot identity and separate per-device input/rumble states.
- [ ] Implement up to four XInput controllers while retaining single-device game compatibility.
- [ ] Verify device enumeration, simultaneous inputs and independent vibration with real controllers.
- [ ] Compare against stable 1.1.0 in controlled games and record regressions.

Only the development version metadata and CI artifact naming have changed so far; the runtime is still the 1.1.0 implementation.
