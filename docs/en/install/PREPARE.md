# Prepare the installation (all systems)

🇫🇷 [Version française](../../installer/PREPARER.md)

This page is **common to all systems**. It takes about 5 minutes. Don't skip step 4 (backup): it's what lets you go back without trouble.

**Contents:** [1. Is your game affected?](#affected) · [2. 64-bit or 32-bit?](#architecture) · [3. Download](#download) · [4. Find the game folder and back up](#folder) · [5. Copy the 3 files](#copy)

---

> **On a Steam Deck**, switch to **Desktop Mode** first: see [Steam Deck and SteamOS](STEAM_LINUX.md#steam-deck-and-steamos).

<a id="affected"></a>
## 1. Is your game affected?

Before installing anything, launch the game **without changing anything** and test your controller **in-game** (not just in the menus).

- ✅ **The controller already works?** Stop here: you don't need our file.
- ❓ **The game starts but completely ignores the controller**, even though it works in other games? GameInput is a possible cause, worth checking: continue if your game uses this interface.
- ❌ **The game doesn't start at all?** Our file usually doesn't fix that kind of problem. First check what other players say on [ProtonDB](https://www.protondb.com/).

> **Online game with anti-cheat?** First read the [FAQ question about anti-cheat](../FAQ.md#anti-cheat).

<a id="architecture"></a>
## 2. Is your game 64-bit or 32-bit?

There are two versions of our file: **x64** (64-bit) and **x86** (32-bit). You need the one that matches **the game**, not your computer.

**In the vast majority of cases, it's x64**: almost all recent games are 64-bit.

Quick hints, by looking at the game's folder:

| What you see | Version to get |
|---|---|
| A `Win64`, `x64` or `Binaries/Win64` folder | **x64** |
| A `Win32` or `x86` folder | **x86** |
| None of these | Check the executable's architecture (method below). |

<details>
<summary>Reliable method (optional, for the curious)</summary>

- **On Linux**, in a terminal: `file "/path/to/the/game.exe"`. If the output contains `PE32+` and `x86-64`, it's **x64**. If it contains `PE32` and `Intel 80386`, it's **x86**.
- **On Windows**, with the game running: open Task Manager (Ctrl+Shift+Esc), go to the Details tab, and show the Architecture or Platform column if available. Check the actual game's process, not the launcher's.

</details>

<a id="download"></a>
## 3. Download

Download **only one** file, based on step 2:

- 64-bit: **[gameinput-unified-1.0.0-x64.zip](https://github.com/sebastiencoudrain-max/GameInput/releases/download/gameinput-unified-1.0.0/gameinput-unified-1.0.0-x64.zip)**
- 32-bit: **[gameinput-unified-1.0.0-x86.zip](https://github.com/sebastiencoudrain-max/GameInput/releases/download/gameinput-unified-1.0.0/gameinput-unified-1.0.0-x86.zip)**

(Full release page: [GameInput unified 1.0.0](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/gameinput-unified-1.0.0).)

**Extract** the archive **into a new folder**: the archive has no folder inside it, and "Extract here" would scatter about thirty files across your Downloads folder.

- **Steam Deck, KDE (Dolphin)**: right-click the file → **Extract → Extract archive here, autodetect subfolder**.
- **GNOME, Cinnamon**: right-click → **Extract to…**, then choose or create a folder.
- **Windows**: right-click → **Extract All…**.

You get about thirty files. **Only 3 matter to you:**

- `gameinput.dll`
- `SDL3.dll`
- `gameinput.ini`

(1.6 and later candidates: also `gamecontrollerdb.txt`.)

The others (licenses, release notes, automated test results, the English `INSTALL.md` guide, the `unified-log-report.exe` tool) are there for information. Keep them in the download folder, **don't copy them into the game**.

<details>
<summary>Check that the download is intact (optional)</summary>

The **release page** provides a `SHA256SUMS.txt` file containing the "fingerprint" of each archive (a kind of checksum). A matching fingerprint confirms that your file is identical to the published reference file; it does not replace a provenance signature.

⚠️ The archive also contains a `SHA256SUMS.txt` file, which covers the files **inside** the archive. To check the archive itself, use the one from the **release page**.

- **Linux** (terminal, in the download folder): `sha256sum gameinput-unified-1.0.0-x64.zip`
- **Windows** (PowerShell): `Get-FileHash .\gameinput-unified-1.0.0-x64.zip`

Compare the result with the matching line. Upper and lower case don't matter (Windows shows uppercase). If even one character differs: don't use the file, download it again.

</details>

<a id="folder"></a>
## 4. Find the game folder, and make a backup

### Find the folder

- **Steam** (Linux or Windows): in the Library, **right-click the game → Manage → Browse local files**. A file manager opens on the game's folder.
- **Batocera**: see the [Batocera guide](BATOCERA.md#folder).
- **Lutris / Heroic / Bottles**: see [Other launchers](OTHER_LAUNCHERS.md).

### Find the *right* subfolder: the one with the actual game program

Our file must sit **next to the program (`.exe`) that actually runs the game**. That's not always the one in the main folder: many games have a small launcher at the root and the real program further down.

| What you see | Where to copy |
|---|---|
| A single `.exe` at the root | Next to it, at the root |
| A `Binaries/Win64/` folder containing an `.exe` often named `MyGame-Win64-Shipping.exe` (Unreal Engine games, very common) | **In `Binaries/Win64/`**, next to that `.exe` |
| A `bin/`, `x64/` or `Game/` folder containing the main `.exe` | In that folder |

Ignore installer, uninstaller and crash-report programs (`setup.exe`, `unins000.exe`, `CrashReporter.exe`, `UnityCrashHandler64.exe`…).

> Not sure which folder? Identify the executable that is actually launched. Don't scatter the DLLs across several folders. A new log confirms our DLL was called; its absence is not conclusive. See [Troubleshooting](../TROUBLESHOOTING.md#dll-loaded).

### Back up

Close the game and its launcher completely before moving or copying files. Write down the current launch options.

Check whether any of these files **already exists** in that folder: `gameinput.dll`, `gameinput.ini`, `SDL3.dll` (and, for the 1.6 and later candidates, `gamecontrollerdb.txt`).

- **None of them exists?** That's the most common case. Nothing to back up.
- **`gameinput.dll` or `gameinput.ini` exists?** **Don't overwrite it.** Back it up to a folder **outside the game** (for example `Documents/gameinput-backup/MyGame/`).
- **`SDL3.dll` already exists?** ⚠️ It most likely belongs to the game itself: **don't replace it**, the game may need it. In that case, at step 5, copy **only** `gameinput.dll` and `gameinput.ini`, then open `gameinput.ini` with a text editor and replace `Mode=Hybrid` with `Mode=XInput` (this mode doesn't need `SDL3.dll`). See [Settings](../SETTINGS.md).
- **`gamecontrollerdb.txt` already exists?** It belongs to the game: don't overwrite it. Copy ours under another name (for example `gameinput-gamecontrollerdb.txt`) and put that name in `MappingsFile=` (see [Settings](../SETTINGS.md#mappings)).

Close the game (and its launcher) completely before continuing.

<a id="copy"></a>
## 5. Copy the 3 files

Copy `gameinput.dll`, `SDL3.dll` and `gameinput.ini` **together** (from the 1.6.0-rc.1 candidate, also `gamecontrollerdb.txt`) into the folder found in step 4. Don't rename them. **Exception:** if the game already has its own `SDL3.dll`, leave it untouched, copy only our DLL and our INI, and select `Mode=XInput` as explained above. Write down which files you copied, for uninstalling later.

The unified DLL is already named `gameinput.dll`. Only the historical standalone distribution containing `gameinput2xinput.dll` requires renaming that file to `gameinput.dll`; don't mix distributions.

**Never copy them** into a system folder (`system32`, `syswow64`, the Proton or Wine folder): they must stay **specific to this game**.

---

**Next step:** go back to your system's guide for the last step (telling the game to use these files):
[Steam on Linux](STEAM_LINUX.md) · [Batocera](BATOCERA.md) · [Other launchers](OTHER_LAUNCHERS.md) · [Windows](WINDOWS.md)
