# User guide — GameInput2XInput

> **Archive — moteur GameInput2XInput indépendant / historical standalone XInput guide.** Pour la version unifiée actuelle, voir [installation FR](../installer/README.md) / [current unified installation (EN)](../../unified/INSTALL.md). Les versions et commandes historiques ci-dessous sont conservées pour référence.

**Stable: [1.3.0](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.3.0)** for ordinary use within the documented scope. **[1.5.0-RC1](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.5.0-rc1)** is a release candidate: automated CI passed, physical acceptance is pending. Development and experimental builds do not replace stable or the RC being tested.

## Pick the correct release

| Purpose | Release |
|---|---|
| Ordinary use | [1.3.0 stable](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.3.0) |
| Controlled 1.5 acceptance | [1.5.0-RC1](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.5.0-rc1) and [frozen FR checklist](https://github.com/sebastiencoudrain-max/gameinput2xinput/blob/v1.5.0-rc1/docs/RC1_TEST_CHECKLIST_FR.md) |
| Development, research or historical rollback | [Development and branches](../development/DEVELOPMENT.md) |

The upstream 1.0.4, 1.1.0 and 1.2.0-RC1 are historical references. Steam Input, HID and SDL3 are independent research branches, not recommended game installations. Do not mix DLLs. See [compatibility evidence](../compatibility/COMPATIBILITY.md) and the [detailed stable Linux guide](LINUX_INSTALLATION.md).

## Download, verify and install

Use the chosen release's runtime x86/x64 ZIP, or matching tools-only ZIP for diagnostics. Match the actual game EXE, not the host OS: on Linux `file game.exe` reports PE32 (x86) or PE32+ x86-64 (x64). Windows developers can use `dumpbin /headers game.exe`. Verify the archive-level SHA-256 manifest before extraction; temporary Actions artifacts are not equivalent to a published release.

Extract the archive. For packages with a checksum, run `sha256sum -c SHA256.txt` in the extracted folder on Linux, or compare `Get-FileHash .\gameinput.dll -Algorithm SHA256` with SHA256.txt in PowerShell. SOURCE.txt identifies the source commit. Preserve original notices, import reports and archive.

Close the game. Back up any existing gameinput.dll under a unique name. Copy the replacement next to the actual executable that loads it; our official ZIP already includes gameinput.dll; no renaming is required. Do not install into system32/syswow64 or replace drivers. On Windows, local DLL loading depends on the game's loader; Wine overrides do not apply. This is a partial GameInput implementation (v0 in the stable baseline, v0/v1 coverage in 1.5), not a complete Microsoft runtime.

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

## Experimental research: HID and SDL3

Run hid_probe.exe as a standalone diagnostic, not as a DLL replacement. On Windows use `.\hid_probe.exe | Tee-Object hid-probe-local.txt`; ordinary Wine example: `wine hid_probe.exe > hid-probe-local.txt 2>&1`. Use a matching test runner/prefix on Batocera. Compare USB and Bluetooth individually; Linux lsusb and /sys/class/hidraw inventory can supplement the report. The probe opens interfaces for metadata only. Output-report length does not establish trigger support. See [HID research](https://github.com/sebastiencoudrain-max/gameinput2xinput/blob/gameinput2hid/HID_RESEARCH.md).

SDL3 is planning only. Do not install SDL3.dll or treat the current branch binary as an SDL3 build. See [SDL3 roadmap](https://github.com/sebastiencoudrain-max/gameinput2xinput/blob/gameinput2sdl3/SDL3_ROADMAP.md).

## Troubleshooting and rollback

| Symptom | Check |
|---|---|
| Loader error | Actual executable path, architecture, imports and overrides |
| Game crashes | Restore baseline; check graphical overrides and GameInput ABI |
| No controller input | Confirm XInput works in same runner/prefix, test one controller, check native load |
| Wrong controller | Classic mode: first available XInput slot; opt-in multi-device mode: check enumeration indices and XInput slots |
| No rumble | Game setting, controller capabilities and runner support |
| No trigger rumble | Steam adapter conditions, fallback may be active |
| HID probe empty | XInput may not expose an accessible HID interface |
| No log | DLL directory and logging environment variable (working directory on historical builds) |

Close the game; remove only the installed test DLL and restore the saved original if present. Restore launch options. Never delete game saves or reset the prefix just to roll back this library. Report the exact commit and observations using [COMPATIBILITY.md](../compatibility/COMPATIBILITY.md).

## Diagnostic and development

Use the [graphical Test Center](../compatibility/GAMEINPUT_TEST_CENTER.md) for controller visualization, topology, rumble and logs, or [gameinput_test.exe](../compatibility/GAMEINPUT_TEST.md) for scripted tests and CSV. Select matching release tools and use a test runner/prefix. The stable DLL supports opt-in multi-device mode; simultaneous physical multiplayer is unverified. For 1.5, follow the [RC1 checklist](../compatibility/RC1_TEST_CHECKLIST_FR.md). Tool timing does not measure physical input-to-display latency.

See the [development reference](../development/DEVELOPMENT.md) for the Visual Studio build, the pinned 1.5 SDK, branches and tests.

## Optional autonomous discovery (1.3.0 and 1.5)

Set `GAMEINPUT2XINPUT_MULTIPAD=1` and `GAMEINPUT2XINPUT_HOTPLUG=1` before the first GameInputCreate. The monitor starts only with a supported subscription (device, and reading in applicable 1.5 modes), attempts scans about every 100 ms (not a hard bound), and parks when no active subscriptions remain. **This optional mode pins the DLL until process exit; it cannot be unloaded/replaced mid-process.** Default call-driven mode is unchanged. Callbacks may run on the monitor thread; unregister successfully before freeing context. Restart to change mode. Physical and Wine validation remain pending.

## Local configuration (1.3.0 and 1.5)

Create gameinput2xinput.ini beside each game's DLL (see the French guide for a complete example), or use the Test Center Configuration page without loading the DLL. Default MultiPad and Hotplug.Enabled are false; logging is enabled with Info level, 5 MiB limit and three archives. Environment variables take precedence; restart after changes. Autonomous hotplug requires both MultiPad and Hotplug.Enabled and pins the module until process exit. Logs are local to the game. See COMPATIBILITY.md for the documented Batocera 44 RENNSPORT acceptance; other systems and modes and 1.5 physical acceptance remain untested.
