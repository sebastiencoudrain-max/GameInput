# GameInput2XInput 1.5.0-RC1

**Published candidate; not stable.** Exact release: [v1.5.0-rc1](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.5.0-rc1), commit 6d94bf96389f2abaf70e95a548af5b7c8b416ac1. [CI 49789024298](https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49789024298) passed x86 and x64 and published the six release assets. All ten internal binary checksums were verified. Physical acceptance is pending; [1.3.0](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.3.0) is still Latest stable.

## Changes since 1.3.0

- Separate official archived SDK v0 and v1 interfaces with shared COM identity and ownership.
- Immutable observed current/next/previous reading journal in v1, single- and multi-device modes; v0 multi has previous reads and threshold-zero callbacks. Historical default v0 path preserved.
- Typed reading callbacks, bounded queues, cancellation and reentrant/concurrent regression checks; optional existing autonomous monitor.
- Independent SDK clients on x86 and x64, import/ABI checks, historical stress and diagnostics.

## Testing

Choose the game executable architecture, verify SHA-256, save the original DLL and config, copy gameinput.dll beside the actual executable and preserve runner/overrides. Start with legacy/default single-controller mode. Follow the [frozen French checklist](https://github.com/sebastiencoudrain-max/gameinput2xinput/blob/v1.5.0-rc1/docs/RC1_TEST_CHECKLIST_FR.md). Do not use a newer development ZIP in a purported test of RC1.

See [v0/v1 limitations](docs/development/GAMEINPUT_V1.md): partial compatibility, bounded observed history, no raw/force-feedback implementation or independent trigger motors, and no claim of native continuous sampling. Simultaneous physical multiplayer, new games and runners remain unverified. Only promote stable after maintainer acceptance.

Historical [1.3.0-RC1 release notes](https://github.com/sebastiencoudrain-max/gameinput2xinput/blob/v1.3.0-rc1/RELEASE_NOTES_RC1.md) remain available via the original tag. Development quality changes after RC1 are documented in [CHANGELOG.md](CHANGELOG.md), not represented as part of the frozen candidate.
