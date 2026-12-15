# Linux installation — GameInput2XInput 1.3.0

[Guide français](INSTALLATION_LINUX_FR.md) · [Stable release](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.3.0) · [Compatibility register](COMPATIBILITY.md)

## Scope and evidence

GameInput2XInput is a partial Windows GameInput-to-XInput library loaded by a Windows game running in Wine/Proton. It is not a Linux driver or a complete GameInput implementation. The game must use a supported GameInput ABI and XInput must work in the same runner. The DLL itself needs no Linux system package, root access, kernel change or global Wine/Proton modification.

| Target | Runner | Evidence for this fork |
|---|---|---|
| Batocera 44 | Wine/Proton, EmulationStation | RENNSPORT maintainer acceptance, one active controller |
| SteamOS / Steam Deck | Steam Proton | Not tested |
| Bazzite | Steam Proton, optional Lutris/Heroic | Not tested |
| Nobara | Steam Proton/GE-Proton, optional Lutris | Not tested |
| Linux Mint / Ubuntu | Steam Proton/Wine/third-party launchers | Not tested on either |
| CachyOS | Steam Proton/Proton-CachyOS | Not tested |
| ChimeraOS | Steam Proton | Not tested |

These are installation instructions, not new physical test results. The exact runner build, configuration flags and DLL checksum of the RENNSPORT hardware report were not recorded. Only use the adapter where DLL replacement is permitted; never bypass anti-cheat or integrity controls.

## Common preparation for all targets

1. Reproduce the input issue without the adapter. Record the game build, runner, prefix, controller and transport; keep those constant. Start with one controller connected before launch.
2. Download the matching runtime archive: [v1.3.0-x64.zip](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/download/v1.3.0/v1.3.0-x64.zip) or [v1.3.0-x86.zip](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/download/v1.3.0/v1.3.0-x86.zip). Do not use tools-only or HID research archives as a DLL replacement.
3. Identify the actual EXE loading GameInput, not necessarily its launcher. Run:

~~~sh
file "/path/to/game.exe"
~~~

PE32+ x86-64 means x64; PE32 Intel 80386 means x86. No ARM/ARM64 build is provided. Match the EXE architecture, not the Linux host.
4. Extract to a separate working directory and verify the included manifest there:

~~~sh
sha256sum -c SHA256.txt
~~~

Stop on mismatch. Keep SOURCE.txt and the DLL checksum. Close the game and related processes. Back up the existing DLL, if any, under a unique non-loadable name or outside the game directory; preserve existing INI and launch options. Copy only gameinput.dll next to the actual EXE. The [French guide](INSTALLATION_LINUX_FR.md#2-préparation-commune-les-sept-cibles) has an optional guarded shell copy example. Use a file manager if preferred. Do not follow a destination DLL symlink blindly, and do not install in system32/syswow64, Proton, /usr/lib or a global Wine location.

## 1. Batocera 44

Use F1 file manager or the share/roms/windows SMB share to find /userdata/roms/windows/MyGame.pc/. Read autorun.cmd to identify DIR and CMD; the actual EXE may be nested. Copy the DLL there. Back up autorun.cmd. Merge the override into the existing ENV line; preserve every other environment variable and graphics override. Minimal example only when no other overrides are required:

~~~ini
ENV=env WINEDLLOVERRIDES="gameinput=n,b"
~~~

Historical RENNSPORT-specific example from our guide (only reuse if the existing graphics settings match):

~~~ini
ENV=env WINEDLLOVERRIDES="winemenubuilder.exe=;dxgi,d3d8,d3d9,d3d10core,d3d11,d3d12,d3d12core=n;nvapi64,nvapi=;gameinput=n"
~~~

Do not duplicate ENV lines or apply these DirectX overrides to other games indiscriminately. n,b prefers native then builtin; n forces native only. Launch from EmulationStation with the existing runner. For a temporary loader trace append WINEDEBUG=+loaddll to the existing ENV and inspect /userdata/system/logs/es_launch_stderr.log and es_launch_stdout.log when present. Remove tracing after testing. Record whether a controller-reassignment service (e.g. bluetooth_priority) is active; leave it unchanged for the installation.

Reference: [Batocera Windows/WINE wiki](https://wiki.batocera.org/systems:windows).

## Shared Steam/Proton procedure

For the six remaining targets, when the Windows game is managed by Steam:

1. In desktop mode if needed, Steam Library > right-click game > Manage > Browse local files (or Properties > Installed Files > Browse). Use this rather than assuming a library path; internal drives, SD cards and Flatpak locations vary.
2. Check Properties > Compatibility. Keep the working Proton runner. For a game with a native Linux build, force a compatibility tool only if intentionally testing the Windows build.
3. Copy the verified DLL as above. Save the existing Properties > General > Launch Options. If there are no other required options:

~~~sh
WINEDLLOVERRIDES="gameinput=n,b" %command%
~~~

Merge an existing WINEDLLOVERRIDES value instead of assigning it twice; replace conflicting gameinput entries only. Illustrative example preserving an already-required override and wrapper:

~~~sh
WINEDLLOVERRIDES="dinput8=n,b;gameinput=n,b" mangohud %command%
~~~

Do not add unrelated settings. Run the game from Steam using the same prefix. For temporary logging:

~~~sh
PROTON_LOG=1 WINEDEBUG=+loaddll WINEDLLOVERRIDES="gameinput=n,b" %command%
~~~

Again preserve existing settings. Check steam-APPID.log in PROTON_LOG_DIR or the runner's home directory (consider Flatpak isolation). Confirm native gameinput.dll was loaded, not only builtin. Remove tracing afterwards.

Reference: [Valve Proton runtime options](https://github.com/ValveSoftware/Proton#runtime-config-options).

## 2. SteamOS / Steam Deck

Switch to Desktop via Steam > Power > Switch to Desktop. Use Steam and Konsole/file manager to follow the common preparation and shared Steam procedure. Return to Gaming Mode to test. No read-only OS unlock or sudo is required. Record per-game Steam Input setting; compare changes separately. Test built-in controls and an external controller separately.

References: [Desktop FAQ](https://help.steampowered.com/en/faqs/view/671A-4453-E8D2-323C), [Steam Deck Proton guide](https://help.steampowered.com/en/faqs/view/7DD4-C618-182E-0E49).

## 3. Bazzite

In Gaming Mode editions switch to desktop from the power menu; desktop editions can open Steam directly. Follow common preparation and Steam procedure. Preserve existing gamescope/mangohud wrappers, do not modify the immutable OS. For existing non-Steam installations in Lutris/Heroic see below. Test the normal gaming session.

References: [Launch options](https://docs.bazzite.gg/Gaming/launch-options-env-variables/), [Game launchers](https://docs.bazzite.gg/Gaming/Game_Launchers/).

## 4. Nobara

Open Steam in the desktop session (switch from HTPC game mode if needed). Follow common preparation and Steam procedure. Keep existing Proton/GE-Proton version for the baseline, and use the per-game Lutris method below for an existing Lutris installation. No driver change or runner replacement is needed just to install the DLL.

Reference: [Nobara user guide](https://wiki.nobaraproject.org/en/new-user-guide-general-guidelines).

## 5. Linux Mint / Ubuntu

Use the installed Steam client to browse the actual library, whether classic package or Flatpak. Follow common preparation and Steam procedure. For an existing standalone Wine setup, use the same runner and prefix as below. No apt package is required by the DLL itself; normal runner dependencies still apply. Report Mint and Ubuntu results separately.

## 6. CachyOS

Open Steam from the desktop (including handheld edition), follow common preparation and shared Steam procedure. Keep the existing Proton-CachyOS, Proton-CachyOS SLR, Valve Proton or GE-Proton runner and record the precise version. Preserve existing game-performance/gamescope launch wrappers. No gaming meta-package is required just for the DLL.

Reference: [CachyOS gaming guide](https://wiki.cachyos.org/configuration/gaming/).

## 7. ChimeraOS

Switch to desktop from the Steam interface. Find the Windows game's actual install directory and follow the common preparation and shared Steam procedure. Return to the usual game session; verify that managed shortcuts or automatic game fixes did not replace the launch options. For Chimera-imported non-Steam games apply the Steam instructions only if the shortcut actually launches a Windows EXE via Proton and accepts those settings. Otherwise follow its owning launcher. Do not remount the OS writable.

References: [Getting started](https://github.com/ChimeraOS/chimeraos/wiki/Getting-Started), [FAQ](https://github.com/ChimeraOS/chimeraos/wiki/FAQ).

## Non-Steam launchers and standalone Wine

Use the existing runner/prefix. After copying the DLL, set the variable name WINEDLLOVERRIDES and value gameinput=n,b per game, merging any existing override list. Do not include %command% in an environment variable field. Menu labels vary:

| Launcher | Location |
|---|---|
| Lutris | Game > Configure > System options > Environment variables |
| Heroic | Game settings > Advanced > Environment variables |
| Bottles | Program/dedicated bottle settings > environment variables/overrides; avoid applying changes to shared game bottles |
| UMU | Existing launch script/launcher environment; preserve GAMEID, PROTONPATH, WINEPREFIX |
| Standalone Wine | Existing classic Wine prefix |

Standalone Wine only, with real paths:

~~~sh
cd "/path/to/game-exe-directory"
WINEPREFIX="/path/to/existing-prefix" WINEDLLOVERRIDES="gameinput=n,b" wine game.exe
~~~

Do not use system Wine as a substitute for Proton/UMU or reset a prefix. Preserve any other overrides. See [Heroic environment variables](https://github.com/Heroic-Games-Launcher/HeroicGamesLauncher/wiki/Environment-Variables). Ensure the game directory is accessible to its launcher including under Flatpak.

## Optional per-game configuration

1.3.0 reads gameinput2xinput.ini beside the DLL; optional, defaults shown:

~~~ini
[General]
MultiPad=false
[Hotplug]
Enabled=false
PollingInterval=100
[Logging]
Enabled=true
Level=Info
MaxFileSizeMB=5
MaxFiles=3
Console=true
~~~

Environment overrides take precedence. Restart after changes. Start with legacy mode (one virtual controller). MultiPad exposes up to four slots, tested in CI, not verified in physical simultaneous multiplayer. Enabling both MultiPad and Hotplug.Enabled selects autonomous monitoring and pins the DLL until process exit. Logs are local to the DLL directory if writable. The stable DLL contains no fallback HID backend.

## Verify, troubleshoot and roll back

Check native DLL loading in the runner trace, local log and checksum. Compare baseline and adapter, one controller first: buttons, sticks, triggers, D-pad, rumble, disconnect/reconnect and Bluetooth before/after launch. A successful launch does not prove that our DLL was used. If XInput is absent in the same runner, the stable adapter cannot supply the missing inputs. On a crash check executable architecture, placement, GameInput ABI and existing graphics overrides; restore original setup rather than bypassing integrity controls.

Close all game processes. Remove only the test DLL and restore the exact original backup if present. Restore original launch options, autorun.cmd, environment and INI (or remove the INI created for the test). Do not delete the prefix, saves or other user data. Game updates/file verification can replace the DLL; verify checksum before retesting.

Submit positive, negative or partial results via [GitHub Issues](https://github.com/sebastiencoudrain-max/gameinput2xinput/issues/new) using the [compatibility report template](COMPATIBILITY.md). Record distro/version, launcher (native or Flatpak), exact runner/game build, architecture and SHA-256, controller/transport, Steam Input, reassignment service, baseline/adapter outcome, loader trace and rollback. Redact personal paths, identifiers and serials.

Documentation revised 15 December 2026. No additional physical compatibility is claimed.
