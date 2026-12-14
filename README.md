# gameinput2xinput — experimental Steam Input branch

**Experimental branch, not the stable 1.1.0 distribution.**
This library partially reimplements gameinput using xinput.

# Installation with wine
- Copy gameinput2xinput.dll to the same directory as the game's main executable, then rename it to gameinput.dll.
- add the following launch option to the game's properties: `WINEDLLOVERRIDES="gameinput=n,b" %command%`

# Tested games
- Stalker 2
- Kingdom Come: Deliverance II

## Development version 1.1.0 (not yet validated)

- Build with Visual Studio 2022 (MSVC v143), Release x64 or x86.
- To disable all compatibility-library logging, set `GAMEINPUT2XINPUT_LOG=0` before starting the game.
- This still exposes a single emulated gamepad backed by XInput; multiple devices and full GameInput callbacks are not implemented.

### Batocera / Wine-Proton

The upstream 1.0.3 DLL was reported working with RENNSPORT on Batocera 44. Version 1.1.0 still needs runtime validation. Back up the working DLL, then put the matching-architecture replacement next to the main game executable as `gameinput.dll`.

Preserve Batocera's DirectX DLL overrides when adding the GameInput native override. For example, in the game's `autorun.cmd` (adapt if your configuration differs):

```ini
ENV=env WINEDLLOVERRIDES="winemenubuilder.exe=;dxgi,d3d8,d3d9,d3d10core,d3d11,d3d12,d3d12core=n;nvapi64,nvapi=;gameinput=n"
```

This is an example of the RENNSPORT configuration used with upstream 1.0.3. Keep the actual overrides required by your own game and Batocera runner; merge the existing ENV settings rather than replacing them blindly. Optional: append `GAMEINPUT2XINPUT_LOG=0` to that line.

### Tests

From a Visual Studio Developer Command Prompt at the repository root:

```bat
cl /nologo /EHsc /std:c++14 tests\input_math_tests.cpp /Fe:input_math_tests.exe
input_math_tests.exe
```

CI also runs a DLL smoke test on x86 and x64 (no physical controller required). From a matching-architecture Visual Studio Developer Command Prompt, after building the DLL:

```bat
cl /nologo /EHsc /std:c++14 tests\dll_smoke_tests.cpp /Fe:dll_smoke_tests.exe
dll_smoke_tests.exe "%CD%\x64\Release\gameinput2xinput.dll"
```

Adjust the DLL path for x86. This verifies loading, the named export, basic API calls and the legacy one-shot virtual-device callback; it does not validate game compatibility or physical controller behavior. Full COM lifetime and real hotplug notifications remain future work.

### Branch policy

- `master`: stable source, updated only after runtime validation.
- `dev`: low-regression-risk XInput fixes for 1.1.0, with x86/x64 builds and automated tests.
- `gameinput2sdl3`: separate experimental SDL3 work. SDL3 is not a dependency of the XInput build.
- `gameinput2steaminput`: optional experimental four-channel Steam Input rumble, never required for the stable XInput DLL.
- `gameinput2hid`: direct HID research; separate diagnostics and hardware validation before any production integration.

Multiplayer, real hotplug notifications, a redesign of COM object lifetime and reading snapshots, and new GameInput ABI versions are intentionally outside the 1.1.0 stabilization scope. Successful CI tests are not a substitute for tests with physical controllers under Wine/Proton.

Download the architecture-specific CI artifact and, on Linux, run `sha256sum -c SHA256.txt` from its extracted directory to verify the DLL.

### Runtime dependencies and licenses / Dépendances et licences

Release x86 and x64 are configured for **static MSVC runtime linking (/MT)**. Debug configurations are unchanged and are not intended for distribution. The Release DLL is still a Windows DLL and requires the system XInput implementation (XINPUT1_4.dll) and Windows system APIs, including the corresponding implementations in Wine/Proton. The game itself can still require Visual C++ Redistributables.

CI checks direct and delay-loaded imports using DUMPBIN, rejects unexpected DLLs and dynamic CRT imports, and attaches DEPENDENCIES.txt and IMPORTS.txt to the output package. The initial static build (commit 26161d1) passed this strict allowlist on x86 and x64: KERNEL32.dll and XINPUT1_4.dll only. This audit does not enumerate transitive dependencies or libraries resolved dynamically at runtime.

To audit a local Release x64 build, run from a Visual Studio Developer Command Prompt at the repository root:

```bat
powershell -NoProfile -ExecutionPolicy Bypass -File scripts\audit-dependencies.ps1 -DllPath x64\Release\gameinput2xinput.dll -ReportDirectory dependency-audit
```

The earlier dynamic-runtime (/MD) reference is the tested CI build of commit da51e9e; it remains available in Git history. Check both architectures and test the static DLL under Wine/Proton before promoting it to master.

Le runtime C++ est lié statiquement dans les versions Release. L'audit automatique vérifie les imports directs et différés, et refuse toute nouvelle dépendance non approuvée. Le jeu peut néanmoins nécessiter ses propres bibliothèques Visual C++. Voir [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) pour les licences tierces et la confirmation de redistribution du mainteneur et les informations de provenance. Les notices et la référence exacte du code source sont incluses dans les archives CI.

Project license: [GPL-3.0](LICENSE). Third-party licenses and provenance: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

### Release candidate validation

See [VALIDATION.md](VALIDATION.md) for the automated and manual acceptance tests. The 1.1.0 feature scope is frozen; only confirmed defects and validation improvements belong on dev until the physical game tests pass. The conversion code is now shared with tests without changing the existing mapping. CI tests all 65,536 XInput button masks and 256 values for each trigger and runs the DLL smoke test with logging enabled and disabled.

Classic rumble retains the existing two-channel mix (low + left trigger, high + right trigger). Polling and rumble dispatch share a slot-selection lock to avoid changing the XInput slot during output. Zero and null requests are forwarded as stops when a slot is available. Independent trigger motors are outside the 1.1.0 scope.

## Experimental four-channel rumble / Vibrations Steam Input

Enable with `GAMEINPUT2XINPUT_STEAM_RUMBLE=1` before starting the game. Default is off. The adapter references the game's existing steam_api64.dll (x64) or steam_api.dll (x86), checks the public SteamInput006 flat exports, and uses TriggerVibrationExtended for Xbox One-type Steam Input handles. All four intensity channels are individually bounded and rounded. If the module, exports, interface, mapping or compatible type are unavailable, classic XInput is used. It neither loads Steam nor calls Init/Shutdown; the game must have initialized the interface. No Steamworks DLL or header bundle is shipped. Other controllers (including DualSense) retain classic rumble. A successful void Steam API call does not confirm physical vibration. Runtime behavior, ownership, possible backend transitions and reentrancy require testing with real games and controllers.

This is inspired by https://github.com/andrew-ld/gameinput2xinput/pull/6 but deliberately uses the public flat API and leaves Steam ownership to the game. Do not merge this experimental branch into dev without physical validation.
