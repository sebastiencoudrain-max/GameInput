# Installing with Lutris, Heroic, Bottles or Wine

🇫🇷 [Version française](../../installer/AUTRES_LANCEURS.md)

This guide covers Windows games launched **outside Steam**: Epic, GOG and Amazon games (often through **Heroic**), games installed with **Lutris** or **Bottles**, or launched directly with **Wine**.

The principle is the same as for Steam: **copy the required files next to the actual executable**, then set **one variable** for this game:

- **Name:** `WINEDLLOVERRIDES`
- **Value:** `gameinput=n,b`

⚠️ Unlike Steam, you **don't write** `%command%` here, and usually **no quotes** in the "Value" box.

> Exact menu names change from one version of these programs to the next. If you can't find a menu, look for "environment variables" in the **game's** settings.

---

## Step 1 — Prepare

Follow [Prepare the installation](PREPARE.md). To find the game folder:

- **Heroic**: game page → settings icon or ⋮ menu → the install location is shown there (Install path).
- **Lutris**: right-click the game → **Browse files**.
- **Bottles**: open the bottle → **Browse Files** → `drive_c` → the game's folder.

Then copy the files as described in Prepare; if the game ships its own SDL3, keep it and use XInput.

## Step 2 — Add the variable for this game

### Heroic Games Launcher

1. Game page → **Settings** (gear icon) → **Advanced** tab.
2. **Environment Variables** section: click **Add**.
3. Name: `WINEDLLOVERRIDES` — Value: `gameinput=n,b`
4. Save, close, and launch the game from Heroic.

### Lutris

1. Right-click the game → **Configure**.
2. **System options** tab → **Environment variables** section.
3. **Add**: key `WINEDLLOVERRIDES`, value `gameinput=n,b`.
4. **Save**, then launch the game from Lutris.

### Bottles

Bottles offers two options:

- **Recommended:** open the bottle → **Settings** → **DLL Overrides** → add `gameinput` and choose **Native, then Builtin**.
- Or, in the bottle's environment variables: `WINEDLLOVERRIDES` = `gameinput=n,b`.

Preferably use **one bottle per game**: the setting applies to every program in the bottle.

### Wine, from the command line

For those who already launch their game this way, from the game folder, with **the same prefix as usual**:

```sh
WINEPREFIX="/path/to/your/prefix" WINEDLLOVERRIDES="gameinput=n,b" wine MyGame.exe
```

Don't mix a Proton (Steam) prefix with the system's Wine.

### The game already has a `WINEDLLOVERRIDES` variable?

Don't create a second one: edit the existing value by adding `;gameinput=n,b` at the end if no gameinput entry exists yet; otherwise adjust the one that's there. Example: `dxgi=n` becomes `dxgi=n;gameinput=n,b`.

## Step 3 — Launch and check

Launch the game from the same launcher, test the controller **in-game**, quit. Look for a new **`gameinput-unified-….log`** file in the DLL's folder. The absence of the file doesn't prove the DLL wasn't loaded.

- Present and controller OK → success! [Share your result](../SHARE_YOUR_RESULT.md).
- Present but controller not working → [Troubleshooting](../TROUBLESHOOTING.md#loaded-no-controller).
- Absent → [Troubleshooting](../TROUBLESHOOTING.md#no-log).

> ⚠️ **Testing status:** these launchers haven't been tested by the team with version 1.0.0 yet.

## Going back

Restore the previous variable or DLL setting, remove only the files you added and restore your backups. See [Uninstall](UNINSTALL.md).
