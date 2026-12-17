# User guide — GameInput2XInput

**Current stable: 1.5.0.** For installation, use the [seven-target Linux guide](LINUX_INSTALLATION.md). Historical version-specific sections below do not supersede the [RENNSPORT acceptance report](COMPATIBILITY.md).

## Pick the correct variant

Use the [branch overview](../README.md) and its artifact links. Upstream 1.0.4 (original branch) is the historical XInput reference. The historical 1.1.0 stable release exposes one virtual gamepad with classic two-motor rumble and static MSVC Release runtime. Steam Input is an optional experimental four-channel adapter. HID is a standalone metadata probe, not a driver. The SDL3 branch is separate experimental development; it is not included in the stable XInput DLL.

The upstream 1.0.3 DLL was reported working in RENNSPORT on Batocera 44; upstream also lists Stalker 2 and Kingdom Come: Deliverance II. Do not treat those reports as validation of 1.1.0 or any experimental branch. Controlled tests will be documented individually; 1.5.0 is now stable on master; 1.3.0 remains available for rollback. See [COMPATIBILITY.md](COMPATIBILITY.md).

## Download, verify and install

Open a successful Actions run for the desired branch and download its artifact: gameinput-x86/x64 (master CI; prefer the stable Release archives), experimental-steaminput-x86/x64 (Steam Input), research-hid-probe-x86/x64 (HID). Sign in if needed; expired artifacts may need rebuilding. Match the architecture of the actual game executable, not Windows itself. On Linux, `file game.exe` reports PE32 (x86) or PE32+ x86-64 (x64). Windows developers can use `dumpbin /headers game.exe`.

Extract the archive. For packages with a checksum, run `sha256sum -c SHA256.txt` in the extracted folder on Linux, or compare `Get-FileHash .\gameinput.dll -Algorithm SHA256` with SHA256.txt in PowerShell. SOURCE.txt identifies the source commit. Preserve original notices, import reports and archive.

Close the game. Back up any existing gameinput.dll under a unique name. Copy the replacement next to the actual executable that loads it; Our official ZIP already includes gameinput.dll; no renaming is required. Do not install into system32/syswow64 or replace drivers. On Windows, local DLL loading depends on the game's loader; Wine overrides do not apply. This is a partial older GameInput ABI implementation, not a complete Microsoft runtime.

## Wine and Proton

For Steam launch options with no other required overrides:

```sh
WINEDLLOVERRIDES="gameinput=n,b" %command%
```

Merge with existing overrides instead of overwriting them. Native/builtin fallback is n,b; n forces native only. Keep the existing runner and prefix. For ordinary Wine only, an illustrative command is `WINEPREFIX="/path/to/prefix" WINEDLLOVERRIDES="gameinput=n,b" wine game.exe`. UMU/Proton require their own established launcher configuration.

Batocera 44 RENNSPORT example (adapt to actual runner; preserve DirectX overrides):

```ini
ENV=env WINEDLLOVERRIDES="winemenubuilder.exe=;dxgi,d3d8,d3d9,d3d10core,d3d11,d3d12,d3d12core=n;nvapi64,nvapi=;gameinput=n"
```

Edit the existing ENV line in autorun.cmd without dropping other settings. Put the DLL next to the real executable, not merely in the .pc directory. Wrong overrides can break DXVK/VKD3D.

## Logging and diagnosis

On recent 1.1.0-based branches, append GAMEINPUT2XINPUT_LOG=0 to the existing environment to disable logging. The value is read once per process; restart after changing it. Older versions may log to the working directory; 1.3.0 logs beside the DLL. Upstream may not recognize the option.

Temporarily use WINEDEBUG=+loaddll,+ginput,+xinput and inspect the runner's logs, including /userdata/system/logs/es_launch_stderr.log and es_launch_stdout.log when present on Batocera. Verify native gameinput.dll is loaded rather than only the builtin stub. Disable debug tracing after testing.

## Classic and advanced rumble

Classic XInput combines low-frequency + left trigger and high-frequency + right trigger into two bounded 16-bit motor values; it cannot drive trigger motors independently. The virtual device metadata does not prove physical capabilities.

Only on gameinput2steaminput, enable the optional adapter with:

```sh
GAMEINPUT2XINPUT_STEAM_RUMBLE=1 WINEDLLOVERRIDES="gameinput=n,b" %command%
```

For Batocera add the variable to the existing ENV line. Default off. Steam Input must already be initialized by the game, SteamInput006 flat exports must exist in the already-loaded architecture-specific Steam API module, and the XInput slot must map to an Xbox One-type Steam handle. Missing module, interface, mapping or type triggers classic fallback. No extra Steam DLL is required; the adapter does not initialize or shut down Steam. It does not implement DualSense adaptive effects or multiplayer. A successful void Steam API call cannot prove vibration. No dedicated backend-selection log exists yet.

Test the same scene with the option off/on, Steam Input enabled where applicable, one controller, and the game's vibration enabled. Check both motors, both triggers, stop requests and reconnect. If vibration persists, exit and turn off the controller if necessary; revert to the reference DLL.

## HID and SDL3

Run hid_probe.exe as a standalone diagnostic, not as a DLL replacement. On Windows use `.\hid_probe.exe | Tee-Object hid-probe-local.txt`; ordinary Wine example: `wine hid_probe.exe > hid-probe-local.txt 2>&1`. Use a matching test runner/prefix on Batocera. Compare USB and Bluetooth individually; Linux lsusb and /sys/class/hidraw inventory can supplement the report. The probe opens interfaces for metadata only. Output-report length does not establish trigger support. See [HID research](https://github.com/sebastiencoudrain-max/gameinput2xinput/blob/gameinput2hid/HID_RESEARCH.md).

SDL3 is planning only. Do not install SDL3.dll or treat the current branch binary as an SDL3 build. See [SDL3 roadmap](https://github.com/sebastiencoudrain-max/gameinput2xinput/blob/gameinput2sdl3/SDL3_ROADMAP.md).

## Troubleshooting and rollback

| Symptom | Check |
|---|---|
| Loader error | Actual executable path, architecture, imports and overrides |
| Game crashes | Restore baseline; check graphical overrides and GameInput ABI |
| No controller input | Confirm XInput works in same runner/prefix, test one controller, check native load |
| Wrong controller | Classic mode: first available XInput slot; dev multi-device mode: check enumeration indices and XInput slots |
| No rumble | Game setting, controller capabilities and runner support |
| No trigger rumble | Steam adapter conditions, fallback may be active |
| HID probe empty | XInput may not expose an accessible HID interface |
| No log | Working directory and logging environment variable |

Close the game; remove only the installed test DLL and restore the saved original if present. Restore launch options. Never delete game saves or reset the prefix just to roll back this library. Report the exact commit and observations using [COMPATIBILITY.md](COMPATIBILITY.md).

## Build locally

Visual Studio 2022 Desktop development with C++, v143 and Windows SDK. Clone the repository, switch to the chosen branch, open gameinput2xinput.sln and choose Release x64 or x86. From a developer prompt:

```bat
git clone https://github.com/sebastiencoudrain-max/gameinput2xinput.git
cd gameinput2xinput
git switch master
msbuild gameinput2xinput.vcxproj /m /p:Configuration=Release /p:Platform=x64
```

Use Platform=Win32 for x86. Check MSBuild output for the intermediate developer artifact gameinput2xinput.dll. Packaging copies that binary to gameinput.dll, the filename already present in official runtime ZIPs. Recent 1.1.0 Release uses /MT; original and the SDL3 starting branch retain older settings. Do not distribute Debug builds. On branches with audit-dependencies.ps1, run it with DllPath and ReportDirectory from a prompt with dumpbin. The HID probe is a separate executable. CI verifies builds, mathematical/ABI tests and imports where configured, not actual game compatibility.

## Standalone controller diagnostic (1.2.0-dev)

See [GAMEINPUT_TEST.md](GAMEINPUT_TEST.md) for gameinput_test.exe, which can test the project DLLs including stable 1.1.0. It lists devices, watches inputs and requests bounded rumble pulses. The 1.2.0 dev prototype exposes up to four connected slots when GAMEINPUT2XINPUT_MULTIPAD=1 is set before launch. The one-device mode remains default. Physical validation is pending.

## 1.2.0-RC1 candidate

RC1 is a prerelease, not the stable release. Legacy mode remains default. Set `GAMEINPUT2XINPUT_MULTIPAD=1` before launching a game to test multiple controllers. The graphical Test Center compares direct XInput and a selected project DLL. Physical Windows and Batocera/Wine validation remains pending. See [GAMEINPUT_TEST_CENTER.md](GAMEINPUT_TEST_CENTER.md) and [INPUT_LATENCY.md](INPUT_LATENCY.md).

## Experimental autonomous discovery (1.3.0-dev)

Set `GAMEINPUT2XINPUT_MULTIPAD=1` and `GAMEINPUT2XINPUT_HOTPLUG=1` before the first GameInputCreate. The monitor starts only with a device subscription, attempts scans about every 100 ms (not a hard bound), and parks when no active subscriptions remain. **This optional mode pins the DLL until process exit; it cannot be unloaded/replaced mid-process.** Default call-driven mode is unchanged. Callbacks may run on the monitor thread; unregister successfully before freeing context. Restart to change mode. Physical and Wine validation remain pending.

## Local configuration (1.3.0)

Create gameinput2xinput.ini beside each game's DLL (see the French guide for a complete example), or use the Test Center Configuration page without loading the DLL. Default MultiPad and Hotplug.Enabled are false; logging is enabled with Info level, 5 MiB limit and three archives. Environment variables take precedence; restart after changes. Autonomous hotplug requires both MultiPad and Hotplug.Enabled and pins the module until process exit. Logs are local to the game. See COMPATIBILITY.md for the documented Batocera 44 RENNSPORT acceptance; other systems and modes remain untested.
