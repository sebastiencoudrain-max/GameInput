# Installation

[Français](../fr/INSTALLATION.md) · [Home](../../README.md)

## What you need

- The [keyB-mapping](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/keyb-mapping-0.6.1) archive, unpacked.
- A pad that Wine presents through XInput. The journal says `pad 0 found` when it is seen.
- The game folder, writable. For a packed game (`.wsquashfs`), add the files to the `.pc` folder before packing; this case is untested.
- A Steam Input profile (`.vdf`): see [Configuration](CONFIGURATION.md).

## Batocera, step by step

Type the commands over SSH, or in a Batocera terminal.

### 1. Check the game

```
sh check-game.sh "/userdata/roms/windows/My Game.pc"
```

The tool reads the game files; it runs nothing and changes nothing. It shows:

- the architecture of each executable: `x64` or `x86`;
- the game files that use `version.dll`;
- a `version.dll` **already present**, if any.

`version.dll` is a Windows DLL that reads the version number of files. Many games and engines use it, but not all: if no file is found, try anyway, then see whether the journal appears.

> **Is there already a `version.dll` in the folder?** It belongs to the game or to another mod. Do not overwrite it: the two cannot be used together.

### 2. Copy the DLL

Copy `x64/version.dll` or `x86/version.dll`, according to the architecture of the executable, **next to that executable**. Do not rename it.

### 3. Add the profile

Put the `.vdf` file in the same folder. Its name does not matter.

### 4. Edit `autorun.cmd`

For `version.dll`, Wine prefers its own to the one of the game folder. Without this line, keyB-mapping is not loaded:

```
CMD="MyGame.exe"
ENV=env WINEDLLOVERRIDES="${WINEDLLOVERRIDES};version=n,b"
```

- `n,b` means "native, then builtin": the DLL of the folder first, then Wine's.
- Keep `${WINEDLLOVERRIDES};` so that Batocera's own settings are not lost.
- **One single `ENV=` line.** In our tests a second `ENV=` line had no effect. Put every variable on the same line.
- This line is the same for every game.
- Save the file with Linux line endings (LF).

### 5. Start and check

Start the game. A file `keyb-mapping-<number>.log` appears next to the DLL. The line `mapper active` confirms that the profile is in use. Otherwise see [Troubleshooting](TROUBLESHOOTING.md).

## Other Wine environments

The DLL and the profile go to the same place. Only the way to declare the DLL changes. Menu names may vary between versions.

| Environment | Where to declare `version=n,b` |
|---|---|
| Wine on the command line | `WINEDLLOVERRIDES="version=n,b" wine MyGame.exe` |
| `winecfg` | Libraries tab → new override `version` → "Native then Builtin" |
| Lutris | Configure the game → Runner options → DLL overrides: key `version`, value `n,b` |
| Heroic | Game settings → environment variables: `WINEDLLOVERRIDES` = `version=n,b` |
| Proton started by Steam | Launch options: `WINEDLLOVERRIDES="version=n,b" %command%` |

With Steam, Steam Input already does this work: keyB-mapping is mainly useful for games started **without** Steam. If you use it anyway, disable Steam Input for that game, or the pad would be translated twice.

On Windows the principle is the same and no setting is needed, but this case is untested.

## Remove

Delete `version.dll` and take `;version=n,b` out of the `ENV=` line. You may also delete the `.vdf`, `keyb-mapping.ini`, `native-actions.ini`, `native-actions.template.ini` and the `keyb-mapping-*.log` files. Nothing else is changed.
