# GameInput2XInput 1.1.0

Stable release accepted by the maintainer on 14 December 2026.

- Classic XInput, one virtual controller, x86 and x64.
- Static MSVC runtime, two verified direct/delay-loaded imports (KERNEL32.dll and XINPUT1_4.dll).
- Improved axes, timestamps, sequence tracking, rumble, pointer handling and optional logging.
- Automated builds, regression tests, dependency audit and bilingual documentation.
- No SDL3, Steam Input advanced rumble or direct HID backend in this release.

**Compatibility:** automated tests passed; controlled physical game and controller testing continues after release. Individual results are recorded in [the compatibility register](https://github.com/sebastiencoudrain-max/gameinput2xinput/blob/master/docs/COMPATIBILITY.md). The release decision does not imply all games or controllers have been tested.

Install only the DLL matching your game architecture, back up the original, and consult the French or English guide in the archive. See CHANGELOG.md, LICENSE, THIRD_PARTY_NOTICES.md and SOURCE.txt. The former master is preserved as original.

Version stable acceptée par le mainteneur le 14 décembre 2026. Les essais physiques seront documentés au fur et à mesure ; aucune compatibilité universelle n'est revendiquée.
