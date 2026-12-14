# 1.2.0 — development validation

This version starts from the 1.1.0 stable baseline. The historical 1.1.0 validation and release decision remain on [master](https://github.com/sebastiencoudrain-max/gameinput2xinput/blob/master/VALIDATION.md). New physical compatibility results must identify the tested version and commit; do not extrapolate 1.1.0 results to 1.2.0.

## Planned gates

- [ ] Build/test x86 and x64 and retain the two-import audit.
- [x] Implement standalone GameInput test utility (source and documentation).
- [ ] Confirm latest diagnostic build/list/watch CI and physical testing.
- [x] Implement separate logical XInput slot state, timestamps, sequences and output routing.
- [ ] Confirm mocked four-slot regression tests in CI.
- [ ] Expose separate GameInput device identities and reading objects.
- [ ] Implement up to four XInput controllers while retaining single-device game compatibility.
- [ ] Verify device enumeration, simultaneous inputs and independent vibration with real controllers.
- [ ] Compare against stable 1.1.0 in controlled games and record regressions.

The DLL now uses a four-slot state bank internally, but still exposes the same single virtual GameInput device. Slot indices are not physical identities. Tests must verify the legacy selection behavior and subsequent multidevice API changes. See [GAMEINPUT_TEST.md](docs/GAMEINPUT_TEST.md).
