# Installing on Batocera

🇫🇷 [Version française](../../installer/BATOCERA.md)

Batocera is **the only system on which the maintainer carried out historical hardware testing of the unified runtime**: the game RENNSPORT (single-player), Batocera 44 with Proton, one then two controllers, with RC5 (logic kept in 0.1.0). **Version 1.0.0 overall hardware acceptance was also confirmed by the maintainer on 18 December 2026 in RENNSPORT / Batocera 44 / Proton**; exact runner build and individual tests were not supplied. DreamWorks Shrek 2 Remastered is also confirmed there with 1.0.0 (including vibration and reconnection). Kingdom Come: Deliverance II was played there for several hours without any problem with 1.7.1-rc.1, whose code stable 1.7.1 reuses, including vibration and reconnection (reported on 1 January 2027). The principle below is the per-game override; the paths, menus and `autorun.cmd` syntax may vary depending on the runner and the Batocera version.

**You will need:** your Batocera machine switched on and connected to the network, and **another computer** (Windows, Mac or Linux) on the same network, to copy the files comfortably. No terminal is needed.

**Contents:** [1. Access the files](#access) · [2. Find the game folder](#folder) · [3. Copy the files](#copy) · [4. Edit autorun.cmd](#autorun) · [5. Check](#check) · [Going back](#going-back)

---

<a id="access"></a>
## 1. Access Batocera's files from another computer

Batocera automatically shares its data folder on the network.

- **Windows**: open File Explorer and type in the address bar: `\\BATOCERA\share`
- **macOS**: Finder → **Go → Connect to Server…** → `smb://batocera/share`
- **Linux**: in the file manager, address bar (Ctrl+L) → `smb://batocera/share`

If the name `BATOCERA` doesn't respond, use the Batocera machine's **IP address** (shown in **Main Menu → Network Settings**), for example `\\192.168.1.130\share`.

If Windows refuses access to the share, it's often because recent versions of Windows block password-less "guest" network shares. In that case, use a USB stick and the built-in file manager (below), or check Batocera's documentation.

> No other computer? Batocera has a built-in file manager (**F1** key with a keyboard plugged in, from the system list). It lets you copy files from a USB stick.

<a id="folder"></a>
## 2. Find the game folder

In the share, open `roms` → `windows`. Each Windows game has its own folder there, usually with a name ending in **`.pc`** (for example `MyGame.pc`).

If that folder has an **`autorun.cmd`** file, the procedure below applies to that format. Otherwise, use your existing runner's per-game environment setting: name `WINEDLLOVERRIDES`, value `gameinput=n,b` (without `%command%`). Don't create a launch file at random.

> ⚠️ **From a Windows PC, never double-click `autorun.cmd`**: Windows would try to run it. Use **right-click → Open with → Notepad** (or Edit).

Open it that way, without changing it for now. It contains lines such as:

```text
DIR=drive_c/Games/MyGame/Binaries/Win64
CMD=MyGame-Win64-Shipping.exe
```

- `DIR=` gives **the subfolder** containing the game's actual program.
- `CMD=` gives **the program's name**.

👉 The folder to copy our files into is: `MyGame.pc/` + whatever follows `DIR=`. In the example: `MyGame.pc/drive_c/Games/MyGame/Binaries/Win64/`. The exact values depend on how the game was installed. What matters is finding the folder that contains the file named after `CMD=`.

> **Your game isn't a `.pc` folder but a single file** (for example `.wsquashfs`)? That's a **read-only** compressed format: files can't be added to it. This case isn't covered by this guide yet; ask for help (see [Share your result](../SHARE_YOUR_RESULT.md)).
>
> **No `autorun.cmd` file?** This case isn't covered by this guide yet. Check the [Windows page of the Batocera wiki](https://wiki.batocera.org/systems:windows) or ask for help.

<a id="copy"></a>
## 3. Copy the files

In [Prepare the installation](PREPARE.md), do the following **on your other computer**:

1. step **1** (first test the game without changing anything);
2. steps **2 and 3** (choose x64 or x86, download, extract);
3. the **"Back up"** part of step 4, applied to the folder found above;
4. step **5**: copy the required files into that folder; keep any original SDL3.dll and select XInput in that case.

<a id="autorun"></a>
## 4. Configure the game's environment (`autorun.cmd`, if your runner supports it)

The `ENV=` examples below need checking against your version and your existing file. If the format is different, use the runner's per-game configuration. Don't use these examples in an ordinary Windows script.

1. **Make a backup copy** of `autorun.cmd` **on your other computer**, for example in a `Documents/batocera-backup/MyGame/` folder. (Avoid renaming a copy inside the game folder: Windows hides file extensions and the resulting name can be misleading.)
2. Open `autorun.cmd` with a plain text editor (**right-click → Open with**, never double-click on Windows).
3. Look for a line starting with **`ENV=`**.

**Case A — there is no `ENV=` line**: add this line, on its own, at the end of the file:

```text
ENV=env WINEDLLOVERRIDES="gameinput=n,b"
```

**Case B — there is already an `ENV=` line without `WINEDLLOVERRIDES`**: don't create a second `ENV=` line. Add ` WINEDLLOVERRIDES="gameinput=n,b"` (with the leading space) **at the end of the existing line**.

**Case C — the `ENV=` line already contains `WINEDLLOVERRIDES="…"`**: add `;gameinput=n,b` **just before the closing quote** if gameinput isn't already there; otherwise replace only its entry. Don't touch the rest of the line (it often contains graphics settings the game needs).

4. Save. **Don't change any other line** (`DIR=`, `CMD=`…).

<a id="check"></a>
## 5. Launch and check

1. Launch the game from the Batocera interface as usual.
2. Test the controller **in-game**, then quit.
3. Reopen the game folder from your other computer: look for a new **`gameinput-unified-….log`** file next to `gameinput.dll`. It confirms that the DLL was called, provided logging could write to that folder.

| What you see | What to do |
|---|---|
| `.log` file present **and** controller working | Success! [Share your result](../SHARE_YOUR_RESULT.md). |
| `.log` file present, controller not working | [Troubleshooting](../TROUBLESHOOTING.md#loaded-no-controller) |
| No `.log` file | Check the folder (`DIR=`) and the `ENV=` line, then [Troubleshooting](../TROUBLESHOOTING.md#no-log) |

> 💡 **Bluetooth priority service.** If you use a service that reorders Bluetooth controllers (for example *bluetooth_priority*), note whether it's active in your report, but **don't change it** for the installation.

<details>
<summary>Advanced diagnostics: Batocera launch logs</summary>

Temporarily add ` WINEDEBUG=+loaddll` at the end of the `ENV=` line, then launch and quit the game. Launch logs are in `share/system/logs/` (`es_launch_stderr.log` and `es_launch_stdout.log`). Search for `gameinput.dll`. **Then remove `WINEDEBUG=+loaddll`**: this setting slows the game down and produces huge logs.

</details>

<a id="going-back"></a>
## Going back

1. Delete only the files you added (and the logs, if you wish). Don't delete an original SDL3.dll.
2. Restore all backed-up files.
3. Put the copy of `autorun.cmd` saved on your other computer back into the game folder.

See also [Uninstall](UNINSTALL.md).
