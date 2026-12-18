# Using GameInput unified on Windows

🇫🇷 [Version française](../../installer/WINDOWS.md)

## First: do you need it?

**Probably not.** On Windows, Microsoft already provides GameInput, and games use it directly. Our project is mostly useful **on Linux** (see [How does it work?](../HOW_IT_WORKS.md)).

Using our file on Windows can make sense if:

- you want to **compare** our file's behavior with Microsoft's, on the same game and controller (very useful to the project);
- you have a **specific** controller problem with a GameInput game and want to try another approach (XInput or SDL3).

> ⚠️ **Testing status:** on Windows, version 1.0.0 has **not yet** been tested on real hardware. Your feedback is welcome: [Share your result](../SHARE_YOUR_RESULT.md).

## Install

1. Follow [Prepare the installation](PREPARE.md): choose x64/x86, download, extract, find the folder of the actual `.exe`, back up any existing `gameinput.dll`.
2. Copy the prepared files **next to the game's actual `.exe`**. If the game has its own SDL3.dll, keep it and choose XInput.
3. That's it. On Windows, **there's no line or variable to add** (`WINEDLLOVERRIDES` only applies to Linux).

**Never copy these files into `C:\Windows\System32` or `SysWOW64`**: you would replace GameInput for the whole computer. Our file must stay specific to a single game.

Our DLL isn't expected to need any extra system prerequisite; the game's own prerequisites still apply.

<a id="check"></a>
## Check

Launch the game, test the controller, quit. If a **`gameinput-unified-….log`** file has appeared in the game folder, the game called our DLL (if the log belongs to this session). In that log, the `runtime_info` line should show `wine=0`.

If the game **no longer starts**, first check the 64/32-bit version: on Windows, a file of the wrong version can prevent the game from starting. Remove our files to get back to normal.

**No `.log` file?** First check the logging setting, write access and the architecture. The game may be loading GameInput directly from Windows and **ignoring** a file placed in its folder. In that case our file simply isn't used: remove the files you added and restore the original state. There is no safe way to force otherwise, and we advise against trying.

## Antivirus and Windows Defender

Our file isn't digitally signed, so an antivirus may be suspicious of it. To make sure your file is the original, check its fingerprint (see "Check that the download is intact" in [Prepare](PREPARE.md#download)). Don't disable your antivirus to install it.

## Going back

Remove only the files you added and restore your backups. See [Uninstall](UNINSTALL.md).
