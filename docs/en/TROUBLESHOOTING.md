# Troubleshooting

[Français](../fr/DEPANNAGE.md) · [Home](../../README.md)

Always start with the journal: `keyb-mapping-<number>.log`, next to the DLL. A new file is created at every start.

```
find /userdata/roms/windows -name 'keyb-mapping-*.log' -mmin -60
```

## Reading the journal

| Line | Meaning |
|---|---|
| `keyB-mapping 0.4.0 64-bit exe=… loaded_as=version.dll relay=16` | The DLL is loaded, under this name, and relays 16 functions |
| `profile x.vdf sets=2 bindings=79 usable=81` | Profile read; `usable` counts the controls and stick movements performed |
| `not performed: … x5` | Five elements of this kind are not performed |
| `profile x.vdf refused: …, line 12` | Damaged file, or not a Steam Input profile |
| `mapper active profile=… game_pad=…` | The profile is in use; see [what the game sees](HOW_IT_WORKS.md#5-virtual-or-hidden-pad) |
| `mapper idle: no usable profile` | No usable control: the DLL only relays |
| `pad 0 found` / `pad 0 gone` | Pad seen / lost |
| `foreground=1` / `foreground=0` | The game is in front or not |
| `alive … keys=… refused=0` | Counters every 10 seconds; `refused` must stay at 0 |

## No journal

The DLL is not loaded, or its folder is not writable.

1. Is it next to the **right executable**? Some games have a launcher, and a main executable in a subfolder.
2. Is the name in `WINEDLLOVERRIDES` that of the file, without `.dll`?
3. Does `autorun.cmd` hold **one single** `ENV=` line, with Linux line endings?
4. Does the architecture match (`x64` or `x86`)? Run `find-dll-name.sh` again.
5. Does the game load that name? Try `version`, or the check command of the [installation guide](INSTALLATION.md#1-find-the-architecture-and-the-name).

## The game no longer starts

Remove the DLL and its name from the `ENV=` line. If the game starts again, try another name or the other architecture. Check that you did not overwrite a DLL of the game.

## The journal is there, but nothing reacts

- **`mapper idle`**: the profile offers nothing usable. Read the `not performed` lines before it.
- **`native Steam Input action`**: the profile uses the game's own actions. Complete [`native-actions.ini`](CONFIGURATION.md#native-actions-native-actionsini).
- **`XInput output (needs an xinput DLL name)`**: the profile drives a pad. Install the DLL under an `xinput` name.
- **No `pad … found`**: Wine does not see the pad through XInput. Check it in another game.
- **`foreground=0`**: another window is in front of the game.

## A control acts twice

The game reads the pad too. Install the DLL under the `xinput` name that the game uses: with a keyboard and mouse profile, the pad will be hidden from it. You can also disable the pad in the options of the game.

If the game reads it another way (DirectInput, SDL, GameInput), keyB-mapping cannot hide it.

## The game no longer sees the pad

This is intended when the profile only uses keyboard and mouse (`game_pad=hidden`). To leave it visible: `HidePad=0` in `keyb-mapping.ini`.

## Wrong key

- The profile assumes the **default** keys of the game. If you changed them, edit the profile or `native-actions.ini`.
- Some games adapt their keys to the keyboard layout, others do not. Look in the options of the game for the expected key.

## Cursor too fast or too slow

Set `CursorSpeed` in `keyb-mapping.ini`. If the cursor moves by itself, raise `DeadZonePercent`.

## The radial menu is not visible

There is no on-screen display yet. The first entry is at the top, then the others follow clockwise.

## Reporting a problem

Give: the game, the version of Batocera or Wine, the pad, the name given to the DLL, the link or number of the profile, the `ENV=` line and the journal. Read the journal before publishing it: it holds the name of the executable and those of the profiles.
