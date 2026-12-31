# Troubleshooting

[Français](../fr/DEPANNAGE.md) · [Home](../../README.md)

Always start with the journal: `keyb-mapping-<number>.log`, next to the DLL. A new file is created at every start.

```
find /userdata/roms/windows -name 'keyb-mapping-*.log' -mmin -60
```

## Reading the journal

| Line | Meaning |
|---|---|
| `keyB-mapping 0.7.0 64-bit exe=… relay=16/19 xinput_hooks=14` | The DLL is loaded, relays 16 of the 19 functions (the others do not exist in this Wine) and has redirected XInput |
| `profile x.vdf sets=2 bindings=79 usable=81` | Profile read; `usable` counts the controls and stick movements performed |
| `not performed: … x5` | Five elements of this kind are not performed |
| `profile x.vdf refused: …, line 12` | Damaged file, or not a Steam Input profile |
| `mapper active profile=… game_pad=…` | The profile is in use; see [what the game sees](HOW_IT_WORKS.md#5-virtual-or-hidden-pad) |
| `mapper idle: no usable profile` | No usable control: the DLL only relays |
| `pad 0 found` / `pad 0 gone` | Pad seen / lost |
| `foreground=1` / `foreground=0` | The game is in front or not |
| `alive … keys=… refused=0 menus=3` | Counters every 10 seconds; `refused` and `menu_failures` must stay at 0; `menus` counts the menus shown; `menu_slowest_us` is the longest drawing, in microseconds |
| `menu names: … game_actions=36 … keys_only=1` | Where the names of the menus come from; `keys_only` counts the entries without a known name |

## No journal

The DLL is not loaded, or its folder is not writable.

1. Is it next to the **right executable**? Some games have a launcher, and a main executable in a subfolder.
2. Does the `ENV=` line contain `version=n,b`?
3. Does `autorun.cmd` hold **one single** `ENV=` line, with Linux line endings?
4. Does the architecture match (`x64` or `x86`)? Run `check-game.sh` again.
5. Does the game use `version.dll`? Start it, then type, with the name of its executable:

   ```
   for p in $(pgrep -f MyGame.exe); do grep -o -i '[^ ]*version\.dll' /proc/$p/maps; done | sort -u
   ```

   No result: this game does not load it, and keyB-mapping cannot work with it. A single path, in `system32` or in the Wine folder: Wine's own DLL is used, check the `ENV=` line.

## The game no longer starts

Remove `version.dll` and `;version=n,b`. If the game starts again, check the architecture, and that you did not overwrite a `version.dll` of the game or of another mod.

## The journal is there, but nothing reacts

- **`mapper idle`**: the profile offers nothing usable. Read the `not performed` lines before it.
- **`native Steam Input action`**: the profile uses the game's own actions. Complete [`native-actions.ini`](CONFIGURATION.md#native-actions-native-actionsini).
- **`XInput output`** and `xinput_hooks=0`: the profile drives a pad, but XInput could not be redirected.
- **No `pad … found`**: Wine does not see the pad through XInput. Check it in another game.
- **`foreground=0`**: another window is in front of the game.

## A control acts twice

The game also reads the pad through a path that keyB-mapping does not redirect: DirectInput, SDL, HID or GameInput (see the [limits](HOW_IT_WORKS.md#5-virtual-or-hidden-pad)). Disable the pad in the options of the game, if they allow it.

Also check that `keyb-mapping.ini` does not contain `HidePad=0`.

## The game no longer sees the pad

This is intended when the profile only uses keyboard and mouse (`game_pad=hidden`). To leave it visible: `HidePad=0` in `keyb-mapping.ini`.

## Wrong key

- The profile assumes the **default** keys of the game. If you changed them, edit the profile or `native-actions.ini`.
- Some games adapt their keys to the keyboard layout, others do not. Look in the options of the game for the expected key.

## Cursor too fast or too slow

Set `CursorSpeed` in `keyb-mapping.ini`. If the cursor moves by itself, raise `DeadZonePercent`.

## The radial menu is not visible

- **`menus=0` in the journal:** no menu was opened, or `MenuOverlay=0` in `keyb-mapping.ini`. Check that the profile has a radial menu on a stick.
- **`menus` increases, but nothing on screen:** the game covers the menu. Use the borderless window mode rather than exclusive full screen.
- **`menu_failures` increases:** the window could not be created. Report it.
- **A trace stays for an instant behind a moving piece:** the game has not redrawn that spot yet. If it bothers you, set `MenuAnimation=0`.

The controls of the menu work even without display: the first entry is at the top, the others follow clockwise.

## The menu shows keys instead of names

Neither the profile, nor `native-actions.ini`, nor another profile of the folder tells what these keys do. Add them to `native-actions.ini`, for example `map = key_press M`: see [Radial menus](CONFIGURATION.md#radial-menus).

## Reporting a problem

Give: the game, the version of Batocera or Wine, the pad, the link or number of the profile, the `ENV=` line and the journal. Read the journal before publishing it: it holds the name of the executable and those of the profiles.
