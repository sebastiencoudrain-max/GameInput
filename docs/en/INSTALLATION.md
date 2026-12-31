# Installation

[Français](../fr/INSTALLATION.md) · [Home](../../README.md)

## What you need

- A pad that Wine presents through XInput. The journal says `pad 0 found` when it is seen.
- The game folder, writable. For a packed game (`.wsquashfs`), add the files to the `.pc` folder before packing; this case is untested.
- A Steam Input profile (`.vdf`): see [Configuration](CONFIGURATION.md).

## Batocera, step by step

Type the commands over SSH, or in a Batocera terminal.

### 1. Find the architecture and the name

```
sh find-dll-name.sh "/userdata/roms/windows/My Game.pc"
```

The tool reads the game files; it runs nothing and changes nothing. It shows:

- the architecture of each executable: `x64` or `x86`;
- the system DLL names the game uses;
- DLLs of that name **already present** in the folder.

Choose the first available name in this order:

| Order | Name | Effect |
|---|---|---|
| 1 | `xinput1_4`, `xinput1_3`, `xinput9_1_0`, `xinput1_2`, `xinput1_1` | The game reads the pad through this DLL. keyB-mapping can show it the remapped pad, or hide it. **Best choice.** |
| 2 | `version` | Many games load it. Keyboard and mouse only; the game still sees the real pad. |
| 3 | `winmm`, `winhttp`, `dinput8` | Same effect as `version`. |

If the game uses several `xinput` names, install a copy under each: one does the mapping, the others follow it. You can also combine `version` with an `xinput` name.

> **Never overwrite a DLL that is already present** in the game folder: it belongs to the game or to another mod. Use another name.

To check what a game really loads, start it, then type, with the name of its executable:

```
for p in $(pgrep -f MyGame.exe); do grep -o -i -E '[^/]*(xinput[0-9_]+|version|winmm|winhttp|dinput8)\.dll' /proc/$p/maps; done | sort -u
```

### 2. Copy the DLL

Take `x64/keyb-mapping.dll` or `x86/keyb-mapping.dll` according to the architecture of the executable, copy it **next to that executable** and rename it with the chosen name, for example `xinput1_4.dll`.

### 3. Add the profile

Put the `.vdf` file in the same folder. Its name does not matter.

### 4. Edit `autorun.cmd`

Wine prefers its own DLLs. It must be told to use yours first:

```
CMD="MyGame.exe"
ENV=env WINEDLLOVERRIDES="${WINEDLLOVERRIDES};xinput1_4=n,b"
```

- `n,b` means "native, then builtin": the DLL of the folder first, then Wine's.
- Keep `${WINEDLLOVERRIDES};` so that Batocera's own settings are not lost.
- **One single `ENV=` line.** In our tests a second `ENV=` line had no effect. Put every variable on the same line.
- For several names: `version,xinput1_4=n,b`.
- Save the file with Linux line endings (LF).

### 5. Start and check

Start the game. A file `keyb-mapping-<number>.log` appears next to the DLL. The line `mapper active` confirms that the profile is in use. Otherwise see [Troubleshooting](TROUBLESHOOTING.md).

## Other Wine environments

The DLL and the profile go to the same place. Only the way to declare the DLL changes. Menu names may vary between versions.

| Environment | Where to declare `xinput1_4=n,b` |
|---|---|
| Wine on the command line | `WINEDLLOVERRIDES="xinput1_4=n,b" wine MyGame.exe` |
| `winecfg` | Libraries tab → new override `xinput1_4` → "Native then Builtin" |
| Lutris | Configure the game → Runner options → DLL overrides: key `xinput1_4`, value `n,b` |
| Heroic | Game settings → environment variables: `WINEDLLOVERRIDES` = `xinput1_4=n,b` |
| Proton started by Steam | Launch options: `WINEDLLOVERRIDES="xinput1_4=n,b" %command%` |

With Steam, Steam Input already does this work: keyB-mapping is mainly useful for games started **without** Steam. If you use it anyway, disable Steam Input for that game, or the pad would be translated twice.

On Windows the principle is the same and no setting is needed, but this case is untested.

## Remove

Delete the renamed DLL and take its name out of the `ENV=` line. You may also delete the `.vdf`, `keyb-mapping.ini`, `native-actions.ini`, `native-actions.template.ini` and the `keyb-mapping-*.log` files. Nothing else is changed.
