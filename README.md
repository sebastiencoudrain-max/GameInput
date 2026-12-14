# gameinput2xinput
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

Multiplayer, real hotplug notifications, a redesign of COM object lifetime and reading snapshots, and new GameInput ABI versions are intentionally outside the 1.1.0 stabilization scope. Successful CI tests are not a substitute for tests with physical controllers under Wine/Proton.

Download the architecture-specific CI artifact and, on Linux, run `sha256sum -c SHA256.txt` from its extracted directory to verify the DLL.
