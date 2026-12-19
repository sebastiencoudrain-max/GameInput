# Installing with Steam on Linux

🇫🇷 [Version française](../../installer/STEAM_LINUX.md)

This guide applies to **every Linux system where the game is launched by Steam with Proton**: Steam Deck / SteamOS, Bazzite, CachyOS, Nobara, ChimeraOS, Linux Mint, Ubuntu, Pop!_OS, Fedora, Arch… The principle is the same everywhere; menus and runners may vary between versions. Only the way to reach the desktop differs: see the [system-specific notes](#systems) at the bottom of the page.

On the normal path, no terminal and no system change are needed. The menu labels below may differ slightly on your version.

> ⚠️ **Testing status:** on these systems, version 1.0.0 has **not yet** been tested on real hardware by the team. The method below is the standard Proton method. Your feedback is therefore especially useful: [Share your result](../SHARE_YOUR_RESULT.md).

---

<a id="steam-deck-and-steamos"></a>
## Step 0 — Steam Deck and SteamOS: switch to Desktop Mode

- **Switch to Desktop Mode:** **Steam** button → **Power** → **Switch to Desktop**.
- **File manager:** *Dolphin* (it opens by itself from "Browse local files").
- **Extract the ZIP:** right-click (left trigger) on the file → **Extract → Extract archive here, autodetect subfolder** (see [Prepare](PREPARE.md#download)).
- **On-screen keyboard in Desktop Mode:** **Steam + X**.
- **Back to Gaming Mode:** the **"Return to Gaming Mode"** icon on the desktop.
- Launch options set in Desktop Mode **stay active** in Gaming Mode.
- Game installed on a **microSD card**: no difference, "Browse local files" opens the right location.
- **Browser for downloading:** in Desktop Mode, use the browser already installed, or install one (for example Firefox) from the **Discover** software center.

*(Other systems: how to reach the desktop is shown in the [notes at the bottom of the page](#systems).)*

## Step 1 — Prepare

Follow [Prepare the installation](PREPARE.md) all the way through: at the end, the required files are **copied next to the actual executable**. If the game has its own SDL3, keep it and use XInput mode as explained in the preparation.

(To open this folder: Steam Library → **right-click the game → Manage → Browse local files**.)

## Step 2 — Tell Proton to use our files

1. In the Steam Library, **right-click the game → Properties…**
2. On the **General** tab, find the **Launch Options** field.
3. **If the field is empty**, paste exactly:

   ```text
   WINEDLLOVERRIDES="gameinput=n,b" %command%
   ```

4. Close the window (it saves automatically).

<details>
<summary><strong>The "Launch Options" field already contains something?</strong></summary>

Don't erase it. **First copy its current content into a text file** (so you can put it back later), then:

- If it already contains `%command%` (for example `gamemoderun %command%` or `mangohud %command%`): add `WINEDLLOVERRIDES="gameinput=n,b"` **at the very beginning**, followed by a space.
  Example: `WINEDLLOVERRIDES="gameinput=n,b" mangohud %command%`
- If it already contains `WINEDLLOVERRIDES="…"`: **don't create a second one**. Add `;gameinput=n,b` **inside the quotes**, at the end, only if gameinput isn't already there; otherwise edit the existing entry.
  Example: `WINEDLLOVERRIDES="dinput8=n,b"` becomes `WINEDLLOVERRIDES="dinput8=n,b;gameinput=n,b"`
- If it contains other options without `%command%` (for example `-dx11` or `-skipintro`): those are game options. Write `WINEDLLOVERRIDES="gameinput=n,b" %command% -dx11` (your options **after** `%command%`).

</details>

## Step 3 — Launch and check

1. Plug in or turn on your controller **before** launching the game (for the first try).
2. Launch the game from Steam as usual.
3. Test the controller **in-game**.
4. Quit the game, then reopen the game folder (**Manage → Browse local files**).

**A new `gameinput-unified-….log` file has appeared?** 🎉 The game called our DLL (if the log belongs to this session). You still need to check that the controller responds.

| What you see | What to do |
|---|---|
| `.log` file present **and** controller working | Success! Please [share your result](../SHARE_YOUR_RESULT.md). |
| `.log` file present but controller not working | [Troubleshooting → The DLL is loaded but the controller doesn't respond](../TROUBLESHOOTING.md#loaded-no-controller) |
| **No** `.log` file | [Troubleshooting → No log file](../TROUBLESHOOTING.md#no-log) |
| The game no longer starts | Restore the original options and remove only the files you added ([Uninstall](UNINSTALL.md)), then see [Troubleshooting](../TROUBLESHOOTING.md#no-longer-starts) |

> 💡 **Steam Input.** Steam can "translate" your controller itself (the **Steam Input** setting in the game's Properties → Controller). For a first try, **don't change anything**. If you see the controller twice, or not at all, then try toggling this setting, **one change at a time**, and write down what you did.

---

<a id="systems"></a>
## System-specific notes

The method above is the same everywhere. Here is only how to reach the **desktop** and the **file manager** on each system. Steam Deck: see [step 0](#steam-deck-and-steamos).

### Bazzite

- **"Deck" edition / Gaming Mode:** switch to the desktop from Steam's power menu, as on the Steam Deck.
- **Desktop edition (KDE or GNOME):** open Steam directly.
- Read-only system: **not a problem**, our files go into the game folder, not into the system. Don't use `sudo`.
- If you already use options such as `gamescope` or `mangohud`, keep them (see "The Launch Options field already contains something?" above).

### CachyOS

- Open Steam normally (or switch to the desktop on the "Handheld" edition).
- If the game uses **Proton-CachyOS**, keep it for the first try; note its version in your report.

### Nobara

- Open Steam normally (or switch to the desktop on the HTPC/Deck edition).
- Keep the Proton (or GE-Proton) version already chosen for this game for the first try.

### ChimeraOS

- Switch to the desktop from the gaming interface menu, then open Steam.
- After returning to the gaming interface, check that your **launch options are still there**.

### Linux Mint, Ubuntu, Pop!_OS, Fedora, Arch and others

- Open Steam normally: the method applies as is.
- **Steam installed as a Flatpak** (from your software store / Flathub): no difference for you, "Browse local files" opens the right folder.
- No extra package is needed.

---

## Game bought elsewhere, but added to Steam

If you added a "non-Steam" game to your library and forced Proton in **Properties → Compatibility**, the method is the same: copy the 3 files next to the actual `.exe`, then add the line in **Launch Options**.

## Going back

See [Uninstall](UNINSTALL.md): remove only the files you added, restore your backups and the original options.

<details>
<summary>Going further: check loading in Proton's logs (advanced)</summary>

If your options contain nothing else, temporarily replace the line with the example below. Otherwise, add only the diagnostic variables to your existing options, and save those options first:

```text
PROTON_LOG=1 WINEDEBUG=+loaddll WINEDLLOVERRIDES="gameinput=n,b" %command%
```

Launch and quit the game. A `steam-<game ID>.log` file (where <game ID> is the game's Steam App ID) is created in your home folder (with Flatpak Steam: in `~/.var/app/com.valvesoftware.Steam/`). Search it for `gameinput.dll`: a line mentioning the **game folder's path** and `native` confirms our file was loaded. **Then put the normal line back**: this log grows very quickly.

</details>
