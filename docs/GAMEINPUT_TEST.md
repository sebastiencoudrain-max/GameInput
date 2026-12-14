# GameInput test utility / Outil de test GameInput

**Standalone console application, 1.2.0 development milestone.** Tests the project's bundled legacy GameInput ABI, not arbitrary Microsoft GameInput versions. It does not inject anything into a game or modify its files. The 1.1.0 and 1.2.0-dev DLLs can be tested using the same tool. Match the tool architecture to the DLL.

## Download / Téléchargement

From a successful dev Actions run, extract `gameinput-test-x64` or `gameinput-test-x86`. The development DLL archive also contains `tools/gameinput_test.exe`. Select a trusted project DLL explicitly; the utility executes that DLL's code. Do not use unrelated DLLs or newer unknown ABIs.

## Usage (Windows Developer Command Prompt or cmd)

```bat
gameinput_test.exe --help
gameinput_test.exe "C:\Test\gameinput.dll" --list
gameinput_test.exe "C:\Test\gameinput.dll" --watch 30
gameinput_test.exe "C:\Test\gameinput.dll" --rumble 1 low 0.5 500
gameinput_test.exe "C:\Test\gameinput.dll" --rumble 1 high 0.5 500
gameinput_test.exe "C:\Test\gameinput.dll" --rumble 1 left 0.5 500
gameinput_test.exe "C:\Test\gameinput.dll" --rumble 1 right 0.5 500
```

List reports all four XInput slot states and the GameInput devices announced by the selected DLL. Watch displays GameInput readings every 200 ms for 1–300 seconds: buttons by name and mask, axes, triggers, sequence and timestamp. Use Ctrl+C to stop watching. Neither mode sends vibration commands. The device index in a rumble command is the **one-based GameInput enumeration index**, not an XInput slot. The 1.1.0 DLL exposes only one virtual device, which can be announced even without hardware. The test does not claim that multiple GameInput devices are already supported.

Rumble is explicit, never automatic, and requires a valid gamepad reading. Select low, high, left, right or all; amplitude 0–1, pulse duration 50–2000 ms. It sends a zero and null stop after the pulse, including on normal Ctrl+C. Start at low intensity. Observe which physical controller vibrates; the void GameInput API cannot report physical success. On classic XInput, left/right trigger requests are folded into the main motors. The tool does not verify Steam Input initialization and cannot substitute for a game-based Steam Input test. Stop the test and switch off the controller if an effect persists. A crash, forced termination or hardware disconnect can prevent a stop from reaching the device.

## Batocera / Wine

Use a dedicated compatible test prefix/runner, not a game's active process. Example for ordinary Wine (adapt paths and runner):

```sh
wine gameinput_test.exe 'Z:\path\to\gameinput.dll' --list
wine gameinput_test.exe 'Z:\path\to\gameinput.dll' --watch 30
```

On Batocera use the Wine/Proton version you intend to test; a system Wine installation need not match the game runner. Supply the actual Windows path to the selected DLL (use winepath if available). Explicit DLL loading means no game override is needed solely for this standalone tool. Do not reset a game prefix to run it. Set GAMEINPUT2XINPUT_LOG=0 before starting if you want to avoid the DLL's own log. Redirect the console output to a text file if needed.

## Controlled test protocol / Protocole contrôlé

1. Connect one controller; run list on stable 1.1.0, then on dev. Compare announced device count and XInput slots.
2. Watch while pressing each button, moving both sticks to their limits and releasing them, and sweeping both triggers. Verify values and sequence changes.
3. Issue separate low/high/left/right pulses and record the actual motors. Repeat USB and Bluetooth separately.
4. Repeat watch with two, three and four controllers as later milestones implement multi-device support. Record the expected versus observed enumeration and independence. With the stable DLL or default dev mode, only one virtual GameInput device is expected; with the opt-in dev mode, expect one device per connected slot.
5. Record DLL version, commit, architecture, controller model, connection, runner version and outcomes; send results to the maintainer for docs/COMPATIBILITY.md. Never mark physical tests as passed based on CI alone.

## Build locally

From the matching Visual Studio 2022 Developer Command Prompt:

```bat
cl /nologo /EHsc /std:c++14 /MT /W4 tools\gameinput_test.cpp /Fe:gameinput_test.exe /link xinput.lib
```

CI builds and runs help/list/watch against the development DLL without requiring hardware. It verifies invalid argument rejection; it does not send physical vibration commands.

## Multidevice prototype / Prototype multimanette (dev)

Before launching the diagnostic or a test game, set `GAMEINPUT2XINPUT_MULTIPAD=1` (cmd: `set GAMEINPUT2XINPUT_MULTIPAD=1`; PowerShell: `$env:GAMEINPUT2XINPUT_MULTIPAD='1'`; Wine/Steam: add it to the existing environment). On Batocera add the variable to the existing ENV line without replacing overrides. Default 0 preserves one-device behavior. Restart after changing the setting or connecting additional controllers: the current implementation only enumerates connected slots at explicit registration, not live hotplug. `--list` and `--watch` should show up to four GameInput devices, each with a separate reading. `--rumble` indices are one-based enumeration order, not physical IDs. Compare with the stable DLL, which ignores this setting. See [MULTIDEVICE_ARCHITECTURE.md](MULTIDEVICE_ARCHITECTURE.md).

## Reading snapshots (latest dev milestone)

In opt-in multidevice mode, the DLL now returns immutable, reference-counted samples. The tool acquires and releases a reading for each displayed device at each poll. The displayed timestamps/sequence identify the captured sample, not the time of printing. A device may have disconnected after its sample was captured. A future diagnostic mode will traverse the unfiltered stream; current list/watch use explicit devices. The DLL's bounded observed journal is not a guarantee of lossless hardware event history.
