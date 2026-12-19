# Uninstall: back to the original state

🇫🇷 [Version française](../../installer/DESINSTALLER.md)

Our file changes nothing outside the game folder and its launch settings. This procedure restores the backed-up files and settings; logs or files created by the game itself may remain.

Close the game completely before starting.

## 1. Remove the files from the game folder

In the folder where you copied them, delete **only the files you added**:

- `gameinput.dll`
- `SDL3.dll` (only if you added it)
- `gameinput.ini`
- `gamecontrollerdb.txt` (1.6 and later candidates, only if you added it)
- the `gameinput-unified-….log` log files (optional, but they can take up space: up to 64 MiB each with the default setting)

**Never delete the game's own original SDL3.dll if you left it in place**, especially in XInput mode.

If you had **backed up an older file** (a `gameinput.dll`, `SDL3.dll`, `gameinput.ini` or `gamecontrollerdb.txt` that already existed), put it back in place now.

## 2. Remove the line added at launch

| You installed with… | What to remove |
|---|---|
| **Steam** (Linux) | Game Properties → General → Launch Options. If you saved the previous content, put it back exactly. Otherwise, remove `WINEDLLOVERRIDES="gameinput=n,b"` (or only `;gameinput=n,b` if the variable existed before), any `GAMEINPUT_BACKEND=…` / `GAMEINPUT_LOGGING=…` you added, and `%command%` if the field was empty to begin with. |
| **Batocera** | Put back the copy of `autorun.cmd` you saved. |
| **Heroic / Lutris / Bottles** | Delete the `WINEDLLOVERRIDES` variable you added (or remove only `;gameinput=n,b` if it existed before), or the `gameinput` DLL override in Bottles. |
| **Windows** | Nothing to remove. |

## 3. (Optional) Verify the game files

Mostly useful if you **replaced a file that belonged to the game** (for example its own `SDL3.dll`). In Steam: game Properties → **Installed Files** → **Verify integrity of game files**. Steam re-downloads missing or modified game files. Normally it doesn't delete files you added: that's why you need to remove our files yourself (step 1).

---

Relaunch the game and check that it behaves as before.

Uninstalling because it didn't work? **Tell us**: a well-described failure moves the project forward as much as a success. → [Share your result](../SHARE_YOUR_RESULT.md)
