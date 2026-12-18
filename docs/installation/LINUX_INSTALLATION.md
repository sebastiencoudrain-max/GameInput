# Linux installation — GameInput2XInput 1.3.0

> **Archive — moteur GameInput2XInput indépendant / historical standalone XInput guide.** Pour la version unifiée actuelle, voir [installation FR](../installer/README.md) / [current unified installation (EN)](../../unified/INSTALL.md). Les versions et commandes historiques ci-dessous sont conservées pour référence.

[Guide français](INSTALLATION_LINUX_FR.md) · [Stable release](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.3.0) · [Compatibility register](../compatibility/COMPATIBILITY.md)

> This tutorial intentionally uses **stable 1.3.0** packages and commands. To test 1.5, download [RC1](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.5.0-rc1) and follow the [RC1 acceptance checklist (FR)](../compatibility/RC1_TEST_CHECKLIST_FR.md); do not use the 1.3.0 download URLs below as a 1.5 test. Published physical acceptance is for 1.3.0.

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


## Beginner walkthrough — copy-and-paste commands

**Filename:** official 1.3.0 ZIP files already contain `gameinput.dll`. Do not rename it. `gameinput2xinput.dll` is the intermediate build artifact; `gameinput2xinput.ini` remains the optional configuration filename.

### A. Open a terminal and identify the actual EXE

On KDE open Konsole; on GNOME/Cinnamon open Terminal (often Ctrl+Alt+T). On handheld/game-mode systems switch to desktop first; on Batocera use SSH as explained below. In Steam Library > right-click game > Manage > Browse local files. Locate the Windows EXE which loads GameInput, possibly under Binaries/Win64. An installer or launcher may not be the right executable.

Check available tools:

~~~sh
for tool in bash file realpath curl unzip sha256sum mktemp; do
  command -v "$tool" || echo "Missing: $tool"
done
~~~

If a tool is absent, use browser download, graphical extraction and available checksum utilities instead; do not unlock an immutable OS. On Mint/Ubuntu only, if needed and authorized: `sudo apt update && sudo apt install file curl unzip`.

Paste the next block. The first line opens Bash even if your usual shell is Fish. Keep the same terminal for the remaining steps. At the prompt paste the absolute EXE path without surrounding quotes, then Enter. Example only: `/home/deck/.local/share/Steam/steamapps/common/MyGame/Binaries/Win64/MyGame.exe`.

~~~sh
bash
~~~

Once Bash is open, paste the following block:

~~~sh
read -r -p "Full path to the Windows .exe (without quotes): " EXE
if [ -f "$EXE" ]; then
  EXE="$(realpath "$EXE")"
  GAME_DIR="$(dirname "$EXE")"
  file "$EXE"
else
  unset EXE GAME_DIR
  echo "STOP: executable not found. Repeat this step."
fi
~~~

On STOP, correct the path before continuing. Expected output is PE32+ ... x86-64 (64-bit) or PE32 ... Intel 80386 (32-bit). To list EXEs from the game's folder use `find . -type f -iname '*.exe' -print`. The loader trace is needed if the actual GameInput-loading process is unclear.

### B. Download and verify the official runtime ZIP

Paste the entire block. It selects the architecture, verifies the archive against the official checksum file, extracts and verifies the internal manifest. It does not modify game files. Stop on any error.

~~~sh
(
  set -e -o pipefail
  test -n "${EXE:-}"
  test -f "$EXE"
  case "$(file -b "$EXE")" in
    *PE32+*x86-64*) ARCH=x64 ;;
    *PE32*80386*) ARCH=x86 ;;
    *) echo "STOP: unsupported or unknown executable architecture"; exit 1 ;;
  esac
  BASE=https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/download/v1.3.0
  ZIP="v1.3.0-$ARCH.zip"
  WORK="$(mktemp -d "$HOME/gameinput2xinput-1.3.0.XXXXXX")"
  cd "$WORK"
  curl -fL --retry 2 "$BASE/$ZIP" -o "$ZIP"
  curl -fL --retry 2 "$BASE/v1.3.0-SHA256.txt" -o v1.3.0-SHA256.txt
  grep -F "  $ZIP" v1.3.0-SHA256.txt | sha256sum -c -
  unzip -q "$ZIP" -d package
  cd package
  sha256sum -c SHA256.txt
  file gameinput.dll
  printf '\nPackage ready: %s/package\n' "$WORK"
)
~~~

Expected: v1.3.0-x64.zip: OK (or x86), gameinput.dll: OK and other manifest entries. Save the Package ready path. Browser alternative: download the runtime ZIP and v1.3.0-SHA256.txt from the [release page](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.3.0), extract into a separate directory and check the same hashes.

### C. Install gameinput.dll with a unique backup

Close the game and related launchers. Paste the block; enter the Package ready directory. It verifies checksums and architectures, rejects symlink destinations and saves the original state outside the game. Do not repeat installation without retaining the first original backup.

~~~sh
read -r -p "Package directory printed above (without quotes): " PKG
(
  set -e -o pipefail
  test -n "${EXE:-}"
  test -f "$EXE"
  test -f "$PKG/gameinput.dll"
  cd "$PKG"
  sha256sum -c SHA256.txt
  case "$(file -b "$EXE")" in
    *PE32+*x86-64*) ARCH=x64 ;;
    *PE32*80386*) ARCH=x86 ;;
    *) echo "STOP: unsupported EXE"; exit 1 ;;
  esac
  case "$(file -b gameinput.dll)" in
    *PE32+*x86-64*) DLL_ARCH=x64 ;;
    *PE32*80386*) DLL_ARCH=x86 ;;
    *) echo "STOP: unsupported DLL"; exit 1 ;;
  esac
  test "$ARCH" = "$DLL_ARCH" || { echo "STOP: architecture mismatch"; exit 1; }
  PKG="$(pwd -P)"
  cd "$(dirname "$EXE")"
  if [ -L gameinput.dll ] || { [ -e gameinput.dll ] && [ ! -f gameinput.dll ]; }; then
    echo "STOP: unexpected destination type"; exit 1
  fi
  BACKUP="$(mktemp -d "$HOME/gameinput2xinput-backup.XXXXXX")"
  printf '%s\n' "$(pwd -P)" > "$BACKUP/game-directory.txt"
  if [ -f gameinput.dll ]; then
    cp -p gameinput.dll "$BACKUP/original.dll"
  else
    touch "$BACKUP/no-original"
  fi
  sha256sum "$PKG/gameinput.dll" | cut -d ' ' -f 1 > "$BACKUP/installed.sha256"
  printf 'Keep this backup directory: %s\n' "$BACKUP"
  TMP="$(mktemp .gameinput-install.XXXXXX)"
  trap 'rm -f -- "$TMP"' EXIT
  cp "$PKG/gameinput.dll" "$TMP"
  mv -f -- "$TMP" gameinput.dll
  sha256sum gameinput.dll
  echo "Installed gameinput.dll"
)
~~~

Expected: Installed gameinput.dll. Keep the printed backup directory. Check with `ls -l "$GAME_DIR/gameinput.dll"` and `sha256sum "$GAME_DIR/gameinput.dll"`. Now set the appropriate launcher option below; do not run arbitrary Wine commands.

### D. Verify the Steam loader

If launch options were empty, paste `PROTON_LOG=1 WINEDEBUG=+loaddll WINEDLLOVERRIDES="gameinput=n,b" %command%` into Steam Launch Options, not the terminal. Otherwise merge while preserving existing variables/wrappers. Launch and close the game. In Bash:

~~~sh
find "$HOME" -maxdepth 1 -type f -name 'steam-*.log' -print
find "$HOME/.var/app/com.valvesoftware.Steam" -maxdepth 4 -type f -name 'steam-*.log' -print 2>/dev/null
read -r -p "Path to this game's steam-APPID.log: " LOG
grep -i 'gameinput\.dll' "$LOG" | tail -n 40
~~~

Use the configured PROTON_LOG_DIR if different. Look for native loading from the game directory; builtin only is not proof. Exact output varies by Wine. Remove temporary logging options after testing. List local logs:

~~~sh
find "$GAME_DIR" -maxdepth 1 -type f -iname '*.log' -print
~~~

Test buttons, sticks, triggers and reconnect against the baseline. Successful launch alone does not establish that the DLL was used.

### E. Uninstall using the backup from C

Close the game. Paste this block and enter the saved backup path. If the DLL changed since installation (for example after a game update), it stops rather than overwriting unknown files. Inspect manually or use the game's official verification feature.

~~~sh
read -r -p "Backup directory printed at installation (without quotes): " BACKUP
(
  set -e -o pipefail
  test -n "$BACKUP"
  test -f "$BACKUP/game-directory.txt"
  test -f "$BACKUP/installed.sha256"
  BACKUP="$(realpath "$BACKUP")"
  cd "$(cat "$BACKUP/game-directory.txt")"
  test -f gameinput.dll && test ! -L gameinput.dll
  CURRENT="$(sha256sum gameinput.dll | cut -d ' ' -f 1)"
  test "$CURRENT" = "$(cat "$BACKUP/installed.sha256")" || {
    echo "STOP: DLL changed since installation; inspect manually."; exit 1;
  }
  if [ -f "$BACKUP/original.dll" ] && [ ! -e "$BACKUP/no-original" ]; then
    TMP="$(mktemp .gameinput-restore.XXXXXX)"
    trap 'rm -f -- "$TMP"' EXIT
    cp -p "$BACKUP/original.dll" "$TMP"
    mv -f -- "$TMP" gameinput.dll
  elif [ -f "$BACKUP/no-original" ] && [ ! -e "$BACKUP/original.dll" ]; then
    rm -- gameinput.dll
  else
    echo "STOP: ambiguous backup"; exit 1
  fi
  echo "Original DLL state restored"
)
~~~

Restore original launch options, saved autorun.cmd and INI if changed. Never delete a prefix or game saves. This rollback block also works from a new Bash session because the backup records the game directory.

## 1. Batocera 44

From another computer on the same network, enable SSH in Batocera's Services settings if needed, find the actual address in Network settings, and run (replace the example address):

~~~sh
ssh root@192.168.1.130
~~~

Verify the host key and enter your configured password. On Batocera:

~~~sh
ls -ld /userdata/roms/windows
ls -1 /userdata/roms/windows
cd /userdata/roms/windows
find . -maxdepth 2 -iname autorun.cmd -print
cd "/userdata/roms/windows/MyGame.pc"
cat autorun.cmd
find . -type f -iname '*.exe' -print
pwd
~~~

Replace MyGame.pc with the actual folder name. Use the EXE path for blocks A–C. If the console lacks tools, download/verify on your PC and copy the DLL via SMB, preserving the original. Back up and edit autorun.cmd in the .pc directory:

~~~sh
cp -p autorun.cmd "autorun.cmd.original.$(date +%Y%m%d-%H%M%S)"
nano autorun.cmd
~~~

Use vi or a text editor via SMB if nano is missing. In nano, Ctrl+O, Enter, Ctrl+X. Change ENV only, then check:

~~~sh
grep -nE '^(DIR|CMD|ENV)=' autorun.cmd
~~~

After game launch/exit check:

~~~sh
grep -i 'gameinput\.dll' /userdata/system/logs/es_launch_stderr.log /userdata/system/logs/es_launch_stdout.log 2>/dev/null | tail -n 40
~~~

To roll back, exit the game, return to its .pc directory and run:

~~~sh
ls -l autorun.cmd.original.*
read -r -p "Exact autorun.cmd backup filename: " ORIGINAL_CMD
if [ -f "$ORIGINAL_CMD" ] && [ ! -L "$ORIGINAL_CMD" ]; then
  cp -p -- "$ORIGINAL_CMD" autorun.cmd
else
  echo "STOP: backup not found"
fi
~~~

Choose the backup made before this test, then use DLL rollback block E.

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

Switch to Desktop and open Konsole. Run A–C, then Steam > game Properties > General > Launch Options. If empty paste:

~~~sh
WINEDLLOVERRIDES="gameinput=n,b" %command%
~~~
If not empty, merge with existing settings as described above. Close Properties, launch, verify using D and return to Gaming Mode where applicable. Use E and restore old options to undo.

Switch to Desktop via Steam > Power > Switch to Desktop. Use Steam and Konsole/file manager to follow the common preparation and shared Steam procedure. Return to Gaming Mode to test. No read-only OS unlock or sudo is required. Record per-game Steam Input setting; compare changes separately. Test built-in controls and an external controller separately.

References: [Desktop FAQ](https://help.steampowered.com/en/faqs/view/671A-4453-E8D2-323C), [Steam Deck Proton guide](https://help.steampowered.com/en/faqs/view/7DD4-C618-182E-0E49).

## 3. Bazzite

Open Konsole/Terminal from the application menu. Run A–C, then Steam > game Properties > General > Launch Options. If empty paste:

~~~sh
WINEDLLOVERRIDES="gameinput=n,b" %command%
~~~
If not empty, merge with existing settings as described above. Close Properties, launch, verify using D and return to Gaming Mode where applicable. Use E and restore old options to undo.

In Gaming Mode editions switch to desktop from the power menu; desktop editions can open Steam directly. Follow common preparation and Steam procedure. Preserve existing gamescope/mangohud wrappers, do not modify the immutable OS. For existing non-Steam installations in Lutris/Heroic see below. Test the normal gaming session.

References: [Launch options](https://docs.bazzite.gg/Gaming/launch-options-env-variables/), [Game launchers](https://docs.bazzite.gg/Gaming/Game_Launchers/).

## 4. Nobara

Open Konsole/Terminal in the desktop session. Run A–C, then Steam > game Properties > General > Launch Options. If empty paste:

~~~sh
WINEDLLOVERRIDES="gameinput=n,b" %command%
~~~
If not empty, merge with existing settings as described above. Close Properties, launch, verify using D and return to Gaming Mode where applicable. Use E and restore old options to undo.

Open Steam in the desktop session (switch from HTPC game mode if needed). Follow common preparation and Steam procedure. Keep existing Proton/GE-Proton version for the baseline, and use the per-game Lutris method below for an existing Lutris installation. No driver change or runner replacement is needed just to install the DLL.

Reference: [Nobara user guide](https://wiki.nobaraproject.org/en/new-user-guide-general-guidelines).

## 5. Linux Mint / Ubuntu

Open Terminal (Ctrl+Alt+T). Run A–C, then Steam > game Properties > General > Launch Options. If empty paste:

~~~sh
WINEDLLOVERRIDES="gameinput=n,b" %command%
~~~
If not empty, merge with existing settings as described above. Close Properties, launch, verify using D and return to Gaming Mode where applicable. Use E and restore old options to undo.

Use the installed Steam client to browse the actual library, whether classic package or Flatpak. Follow common preparation and Steam procedure. For an existing standalone Wine setup, use the same runner and prefix as below. No apt package is required by the DLL itself; normal runner dependencies still apply. Report Mint and Ubuntu results separately.

## 6. CachyOS

Open Konsole/Terminal; block A starts Bash even on Fish. Run A–C, then Steam > game Properties > General > Launch Options. If empty paste:

~~~sh
WINEDLLOVERRIDES="gameinput=n,b" %command%
~~~
If not empty, merge with existing settings as described above. Close Properties, launch, verify using D and return to Gaming Mode where applicable. Use E and restore old options to undo.

Open Steam from the desktop (including handheld edition), follow common preparation and shared Steam procedure. Keep the existing Proton-CachyOS, Proton-CachyOS SLR, Valve Proton or GE-Proton runner and record the precise version. Preserve existing game-performance/gamescope launch wrappers. No gaming meta-package is required just for the DLL.

Reference: [CachyOS gaming guide](https://wiki.cachyos.org/configuration/gaming/).

## 7. ChimeraOS

Switch to desktop from Steam and open Terminal. Run A–C, then Steam > game Properties > General > Launch Options. If empty paste:

~~~sh
WINEDLLOVERRIDES="gameinput=n,b" %command%
~~~
If not empty, merge with existing settings as described above. Close Properties, launch, verify using D and return to Gaming Mode where applicable. Use E and restore old options to undo.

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

**Lutris/Heroic example:** click Add variable, enter WINEDLLOVERRIDES in Name/Key and gameinput=n,b in Value (without quotes). Save, close settings and launch from the same launcher. For temporary loader tracing add WINEDEBUG with value +loaddll, then remove that diagnostic variable after testing. Edit an existing WINEDLLOVERRIDES value instead of creating duplicates.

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

Submit positive, negative or partial results via [GitHub Issues](https://github.com/sebastiencoudrain-max/gameinput2xinput/issues/new) using the [compatibility report template](../compatibility/COMPATIBILITY.md). Record distro/version, launcher (native or Flatpak), exact runner/game build, architecture and SHA-256, controller/transport, Steam Input, reassignment service, baseline/adapter outcome, loader trace and rollback. Redact personal paths, identifiers and serials.

Documentation revised 15 December 2026. No additional physical compatibility is claimed.
