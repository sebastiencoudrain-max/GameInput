# GameInput test utility / Outil de test GameInput

**Standalone console application.** Exercises the project's legacy GameInput v0 ABI, not arbitrary Microsoft GameInput versions or every 1.5 v1 method. It does not inject code into a game or modify its files. Match tool and DLL architecture; prefer the tools from the selected release.

## Download / Téléchargement

For ordinary diagnostics select tools from the [1.3.0 stable release](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.3.0); for 1.5 acceptance select the [RC1 tools](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.5.0-rc1). Both full runtime and tools-only archives include the executable; match x86/x64. Development archives are for explicitly identified development revisions. Actions artifacts may expire. Select a trusted project DLL explicitly; the utility executes that DLL's code. Do not use unrelated DLLs or unknown ABIs.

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

List reports all four XInput slot states and the GameInput devices announced by the selected DLL. Watch displays GameInput readings every 200 ms for 1–300 seconds: buttons by name and mask, axes, triggers, sequence and timestamp. Use Ctrl+C to stop watching. Neither mode sends vibration commands. The device index in a rumble command is the **one-based GameInput enumeration index**, not an XInput slot. The 1.1.0 DLL exposes only one virtual device, which can be announced even without hardware. Stable 1.3.0 and 1.5 support one virtual device by default, or up to four connected slots in opt-in multi mode. A virtual device is not proof of a physical controller.

Rumble is explicit, never automatic, and requires a valid gamepad reading. Select low, high, left, right or all; amplitude 0–1, pulse duration 50–2000 ms. It sends a zero and null stop after the pulse, including on normal Ctrl+C. Start at low intensity. Observe which physical controller vibrates; the void GameInput API cannot report physical success. On classic XInput, left/right trigger requests are folded into the main motors. The tool does not verify Steam Input initialization and cannot substitute for a game-based Steam Input test. Stop the test and switch off the controller if an effect persists. A crash, forced termination or hardware disconnect can prevent a stop from reaching the device.

## Batocera / Wine

Use a dedicated compatible test prefix/runner, not a game's active process. Example for ordinary Wine (adapt paths and runner):

```sh
wine gameinput_test.exe 'Z:\path\to\gameinput.dll' --list
wine gameinput_test.exe 'Z:\path\to\gameinput.dll' --watch 30
```

On Batocera use the Wine/Proton version you intend to test; a system Wine installation need not match the game runner. Supply the actual Windows path to the selected DLL (use winepath if available). Explicit DLL loading means no game override is needed solely for this standalone tool. Do not reset a game prefix to run it. Set GAMEINPUT2XINPUT_LOG=0 before starting if you want to avoid the DLL's own log. Redirect the console output to a text file if needed.

## Controlled test protocol / Protocole contrôlé

1. Connect one controller; run list with the stable 1.3.0 DLL, then with the exact candidate if testing 1.5. Compare announced device count and XInput slots.
2. Watch while pressing each button, moving both sticks to their limits and releasing them, and sweeping both triggers. Verify values and sequence changes.
3. Issue separate low/high/left/right pulses and record the actual motors. Repeat USB and Bluetooth separately.
4. Repeat watch with two, three and four controllers with opt-in multi-device mode enabled. Record the expected versus observed enumeration and independence. With default mode on stable or candidate, one virtual device is expected; opt-in multi mode expects one device per connected logical slot. Physical multiplayer remains unverified.
5. Record DLL version, commit, architecture, controller model, connection, runner version and outcomes; send results to the maintainer for docs/COMPATIBILITY.md. Never mark physical tests as passed based on CI alone.

## Build locally (1.5)

From the matching Visual Studio 2022 Developer Command Prompt, after setting GAMEINPUT_SDK_INCLUDE per the [development guide](../development/DEVELOPMENT.md):

```bat
cl /nologo /I"%GAMEINPUT_SDK_INCLUDE%" /EHsc /std:c++14 /MT /W4 tools\test_center\gameinput_test.cpp /Fe:gameinput_test.exe /link xinput.lib
```

CI builds and runs help/list/watch against the development DLL without requiring hardware. It verifies invalid argument rejection; it does not send physical vibration commands.

## Opt-in multidevice / Multimanette facultative (1.3 and 1.5)

Before launching the diagnostic or a test game, set `GAMEINPUT2XINPUT_MULTIPAD=1` (cmd: `set GAMEINPUT2XINPUT_MULTIPAD=1`; PowerShell: `$env:GAMEINPUT2XINPUT_MULTIPAD='1'`; Wine/Steam: add it to the existing environment). On Batocera add the variable to the existing ENV line without replacing overrides. Default 0 preserves one-device behavior. Restart the CLI after changing the setting or connecting additional controllers to refresh its initial inventory. The DLL can deliver hotplug events in opt-in multi mode; this CLI is not a live topology dashboard. Use the Test Center for live observation. `--list` and `--watch` should show up to four GameInput devices, each with a separate reading. `--rumble` indices are one-based enumeration order, not physical IDs. Only historical versions lacking multi-device support (e.g. 1.1.0) ignore this setting. See [MULTIDEVICE_ARCHITECTURE.md](../development/MULTIDEVICE_ARCHITECTURE.md).

## Reading snapshots (1.3 and 1.5)

In opt-in multidevice mode, the DLL now returns immutable, reference-counted samples. The tool acquires and releases a reading for each displayed device at each poll. The displayed timestamps/sequence identify the captured sample, not the time of printing. A device may have disconnected after its sample was captured. List/watch use explicit devices; the stream mode traverses unfiltered current/next readings. The DLL's bounded observed journal is not a guarantee of lossless hardware event history.

## Stream and CSV / Flux et export CSV

Activate multi mode before launching the program. Windows cmd example:

```bat
set GAMEINPUT2XINPUT_MULTIPAD=1
set GAMEINPUT2XINPUT_LOG=0
gameinput_test.exe gameinput.dll --stream 30 20
gameinput_test.exe gameinput.dll --stream 60 10 --csv test-usb.csv
```

PowerShell: `$env:GAMEINPUT2XINPUT_MULTIPAD='1'`. For ordinary Wine, with a matching architecture and test prefix:

```sh
GAMEINPUT2XINPUT_MULTIPAD=1 GAMEINPUT2XINPUT_LOG=0 wine gameinput_test.exe gameinput.dll --stream 30 20 --csv test-usb.csv
```

Use the established Batocera runner and Windows path to the DLL if needed. The first number is duration in seconds (1–300), the second is the delay between drain cycles in milliseconds (10–1000). Ctrl+C stops the diagnostic. The first sample is the latest observed reading; subsequent samples come from GetNextReading. The console identifies the originating device, sequence, timestamp, buttons, axes and triggers. Device #0 means a device was not in the initial enumeration, not XInput slot zero. Reconnect/slot reuse may change the physical device; restart to refresh inventory. The output shows the latest observed input source, not a proof of which player is actively using the game.

A summary reports elapsed time, API calls per second, delivered samples per second, empty results, expired-reference resynchronizations and per-device counts. These rates are measured at the diagnostic, not actual controller polling rate or latency. No hardware is required; an empty stream is valid. Old DLLs or legacy mode may return E_NOTIMPL: use --watch instead. A bounded journal and polling can miss intermediate changes. The optional CSV contains numeric fields in the documented header, one row per valid delivered sample; it is created only if the destination does not exist. An empty stream has a header only. Redirect console output separately to capture summary, errors and device inventory. Use a new filename per test, and record the DLL commit, runner, model and transport alongside the report.

Le mode `--stream` permet de suivre les entrées de toutes les manettes sans sélectionner un périphérique au préalable. L'export CSV est facultatif et n'écrase aucun fichier existant. Les statistiques mesurent les lectures observées par l'outil, pas la fréquence physique des manettes. Les vibrations restent exclusivement accessibles par la commande explicite `--rumble`, avec arrêt temporisé. Aucun mode de surveillance n'émet de vibration. Le [Test Center graphique](GAMEINPUT_TEST_CENTER.md) est complémentaire ; le CLI reste disponible pour les usages scriptés.

CI exercises cursor traversal, device attribution, CSV rows and expired references against the real implementation with simulated controllers, plus a bounded hardware-free stream and CSV collision rejection using the actual DLL. Physical tests remain pending.

## API latency / Latence des appels

Use `gameinput_test.exe --xinput-latency 0 20000` for direct XInput and `gameinput_test.exe gameinput.dll --latency 1 20000` for filtered GameInput (device 0 for unfiltered multi mode). Results separate successful and unavailable calls and report QPC timing in microseconds. See [INPUT_LATENCY.md](../development/INPUT_LATENCY.md) for controlled comparisons with 1.1.0 and camera-based physical input-lag testing. No controller-to-display latency is inferred from API service times.

## Graphical alternative / Interface graphique

Double-click `gameinput_test_center.exe` for interactive controller visualization, selection, vibration and API timing. See [GAMEINPUT_TEST_CENTER.md](GAMEINPUT_TEST_CENTER.md). The console interface remains available for scripted tests and CSV.
