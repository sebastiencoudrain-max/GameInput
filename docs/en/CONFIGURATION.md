# Configuration

[Français](../fr/CONFIGURATION.md) · [Home](../../README.md)

Four files, all next to the DLL. Only the first one is required.

| File | Role |
|---|---|
| `*.vdf` | The Steam Input profile: it defines the controls |
| `keyb-mapping.ini` | Options (optional) |
| `native-actions.ini` | What the keys of the game do: makes official profiles work and names the menus (optional) |
| `menu-labels.ini` | Other names for the radial menus, if you want some (optional) |

## Finding a profile

**On [SteamInputDB](https://www.steaminputdb.com/):** search for the game, open a configuration, then click **Download .vdf**. The address of a page looks like `https://www.steaminputdb.com/config/<number>`.

**From your own Steam:** a configuration you created or saved is also a `.vdf` file, in the Steam folders.

How to choose:

- Take a profile for an **Xbox 360, Xbox One or generic** pad. Those made for the Steam Deck, the Steam Controller or the DualSense use trackpads, a gyroscope or back buttons that an XInput pad does not have.
- "Keyboard Inputs" and "Mouse Inputs" profiles suit games without pad support.
- "Gamepad" profiles suit games that read the pad through XInput.
- **Official** profiles often use the game's own actions: see below.

A profile belongs to its author: do not redistribute it without permission.

## Which profile is used

1. The one named by `Profile=` in `keyb-mapping.ini`;
2. otherwise `keyb-mapping.vdf`;
3. otherwise, among all the `.vdf` files of the folder, the one offering the most usable controls.

The journal states the choice and, for each file, what is not performed.

## `keyb-mapping.ini`

```ini
[KeyBMapping]
; Name of the profile to use (plain file name, no folder)
;Profile=my_profile.vdf
; Cursor speed with the stick at full, in pixels per second (50 to 10000)
CursorSpeed=1100
; Dead zone of the stick used as a mouse, in percent (0 to 90)
DeadZonePercent=24
; 1 hides the real pad from the game when the profile only uses keyboard and
; mouse, 0 leaves it visible
HidePad=1
; Radial menus on screen: 1 yes, 0 no
MenuOverlay=1
; Size of a menu, in percent of the height of the game (20 to 90)
MenuSize=50
; Colour of the entry you aim at, as on the web (red, green, blue)
MenuColor=FFB938
; 1: the pieces move, 0: they change at once
MenuAnimation=1
```

`CursorSpeed` is multiplied by the sensitivity written in the profile (100 = unchanged).

## Native actions: `native-actions.ini`

Some games are designed for Steam Input. Their official profiles do not say "key G" but "dig". Only Steam can deliver those actions to the game. keyB-mapping replaces them with the key or mouse input that **you** choose.

1. Start the game once with the profile. If some actions have no equivalent, the DLL writes `native-actions.template.ini`, with the list of actions and their titles.
2. Fill the right side with the keys of the game (its Options menu, or its manual).
3. Save the file as `native-actions.ini`.

```ini
[NativeActions]
; one key
dig_tool = key_press G
; a combination
radiation_overlay = key_press LEFT_SHIFT + key_press F4
; the mouse; hold_repeats repeats while the button is held
select = mouse_button LEFT
zoom_in = mouse_wheel SCROLL_UP hold_repeats
; a stick: four keys (up down left right) or the cursor (pixels per second)
Camera = keys W S A D
Cursor = cursor 1100
; left empty: action ignored on purpose
photo_mode =
```

An action without an equivalent stays inactive. Nothing is guessed.

You can add lines for keys that the profile does not call by an action, for example `base = key_press 1`: they are used to name the [radial menus](#radial-menus).

**Key names:** `A` to `Z`, `0` to `9`, `F1` to `F12`, `SPACE`, `RETURN`, `ESCAPE`, `TAB`, `BACKSPACE`, `INSERT`, `DELETE`, `HOME`, `END`, `PAGE_UP`, `PAGE_DOWN`, `UP_ARROW`, `DOWN_ARROW`, `LEFT_ARROW`, `RIGHT_ARROW`, `LEFT_SHIFT`, `RIGHT_SHIFT`, `LEFT_CONTROL`, `RIGHT_CONTROL`, `LEFT_ALT`, `RIGHT_ALT`, `DASH`, `EQUALS`, `COMMA`, `PERIOD`, `SEMICOLON`, `FORWARD_SLASH`, `BACKSLASH`, `LEFT_BRACKET`, `RIGHT_BRACKET`, `SINGLE_QUOTE`, `BACK_TICK`, `KEYPAD_0` to `KEYPAD_9`, `KEYPAD_PLUS`, `KEYPAD_DASH`, `KEYPAD_ENTER`. **Mouse:** `LEFT`, `RIGHT`, `MIDDLE`, `BACK`, `FORWARD`. **Wheel:** `SCROLL_UP`, `SCROLL_DOWN`, `SCROLL_LEFT`, `SCROLL_RIGHT`.

## Radial menus

A menu is shown as long as you hold the button that opens it. The entry you aim at slides out of the wheel and lights up; its name is repeated in the centre. A menu placed directly on a stick is shown once you push the stick. When both sticks have a menu, they are shown side by side.

### Names are found automatically

Many profiles only give a key, without a name. keyB-mapping then looks for what this key does. For each entry, it takes the first name found in this order:

1. the label of the entry in the profile, or the title of the native action;
2. the label of the same key elsewhere in the profile;
3. the action using this key in `native-actions.ini`: `oxygen_overlay = key_press F1` names the F1 entry "Oxygen overlay";
4. the label of the same key in another `.vdf` profile of the folder;
5. otherwise, the key itself.

A word repeated by most entries of a menu ("overlay", "tool"…) is dropped. Names are in the language of the profile, most often English. The `menu names` line of the journal tells where they come from.

A game without labels, without `native-actions.ini` and without another profile therefore shows its keys: a small `native-actions.ini` is then enough to name the menus of every profile of that game.

### Choosing other names (optional)

`menu-labels.ini` comes before everything else, for example to translate. When some names are missing, the DLL writes `menu-labels.template.ini`, which can be used as a starting point.

```ini
; number of the group in the profile
[19]
1 = Base
2 = Oxygen
```

## What is supported

| Profile element | State |
|---|---|
| Buttons, D-pad, sticks, triggers (soft and full pull), stick outer ring | Yes |
| Keys, combinations, mouse buttons and wheel | Yes |
| Stick as mouse, stick as D-pad | Yes |
| Normal, soft, long, double, start and release presses; repeat; cycle | Yes |
| Mode shifts, action set change, reference groups | Yes |
| Action layers: apply, hold, remove | Yes |
| Radial menus on a stick, four activation styles, on-screen display | Yes |
| Pad buttons, sticks and triggers (`xinput_button`…) | Yes, if the game reads the pad through XInput |
| The game's native actions | Yes, with `native-actions.ini` |
| Files of version 2 and 3 | Yes |
| Chords, touch menus | Not yet |
| Trackpads, gyroscope, back buttons | No: absent from an XInput pad |
| Steam's own commands (screenshot, on-screen keyboard…) | No |

What is not performed is counted in the journal, never replaced by something else.

## Points deduced from real files

Valve does not document the whole format. These rules come from observing profiles and may prove wrong in some cases:

- the entries of a radial menu run clockwise, the first one at the top;
- menu activation styles are numbered 0 to 3 in the order of Valve's documentation;
- in a layer, a group marked `layer` only replaces the controls it defines; without that mark, it replaces the whole group;
- a control already held when a layer applies keeps its action until it is released;
- `CHANGE_PRESET 32766` means the other action set when there are exactly two;
- a normal press waits for a possible long or double press to be ruled out, unless the profile says it is not interruptable; default times: 0.5 s and 0.3 s.

If a profile behaves differently in Steam, report it with the number of the profile.
