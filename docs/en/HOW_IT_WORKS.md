# How it works

[Français](../fr/FONCTIONNEMENT.md) · [Home](../../README.md)

## Overview

```
pad ──► Wine's XInput ──► keyB-mapping ──► keyboard and mouse (SendInput) ──► game
                               ▲      └──► remapped pad (XInput) ───────────► game
                         .vdf profile
```

Everything happens inside the game process. Nothing runs outside it, and everything stops with it.

## 1. Being loaded by the game

A Windows game asks for some DLLs by name. `version.dll`, which reads the version number of files, is one of the most requested, by the game itself or by its engine. By carrying that name, keyB-mapping is loaded without changing the game.

Windows takes the DLL of the game folder first. Wine prefers its own for this name; `WINEDLLOVERRIDES="version=n,b"` reverses that preference, for this name only.

`version.dll` also has the advantage of being small: about twenty functions to relay, unrelated to the picture, the sound or the controls of the game.

## 2. Relaying the real DLL

The game still needs the original functions. When loaded, keyB-mapping loads the real `version.dll` from the system folder and passes every call to the original function, without touching its parameters. A function missing from the system answers with a clean error instead of crashing the game.

The list is in `src/exports.txt`; `tools/generate_exports.py` turns it into the relay table.

## 3. Reading the profile

The `.vdf` file uses Valve's KeyValues text format. It is read in three steps:

1. **Parsing** (`src/vdf.hpp`): the text becomes a tree. Size, depth and number of elements are limited. `#include` directives are never followed.
2. **Compiling** (`src/profile.hpp`): a Steam file keeps old, disabled groups. Only active groups are kept, with their references, mode shifts and layers. What cannot be resolved is reported.
3. **Running** (`src/mapper.hpp`): the engine applies the profile to the state of the pad.

## 4. Translating the pad

A worker thread reads the pad about every 8 ms, through the system XInput DLL.

- **Keys and mouse** are sent with `SendInput`. Every key is counted: if two buttons hold the same key, the game gets one press and one release.
- **Keyboard:** the virtual key and the hardware code are sent together. With the hardware code alone, Wine 9.0 delivered an unknown key in our tests.
- **Mouse:** movements are cut into small steps, to stay under the pointer acceleration threshold.
- **Action layers:** the last layer applied wins. Applying a layer that is already active does not change its place. Changing the action set removes every layer. A layer held by two buttons stays active as long as one of them is held.
- **Radial menus:** a direction must be held for about 40 ms. A quick sweep does not fire the entries it crosses.

The key names of a profile mean the **letter**, not the position on the keyboard: `W` stays W on an AZERTY layout.

## 5. Virtual or hidden pad

When loaded, keyB-mapping redirects in memory the XInput functions that the game uses to read the pad (`src/xinput_hook.hpp`). No file is changed and the code of the game is not rewritten: only the tables of function addresses change, in this process. The game then gets the answer of keyB-mapping:

| The profile… | The game sees… | Journal |
|---|---|---|
| uses pad controls | the remapped pad | `game_pad=virtual` |
| only uses keyboard and mouse | no pad | `game_pad=hidden` |
| same, with `HidePad=0` | the real pad | `game_pad=real` |
| is missing or unusable | the real pad | `mapper idle` |

Rumble is passed to the real pad. Only the first pad found is translated; the others are passed through unchanged.

**Limits.** The redirection only covers XInput: a game reading the pad through DirectInput, SDL, HID or GameInput still sees the real one. So does a game that prepares XInput **before** loading `version.dll`, or that brings its own XInput DLL. Keyboard and mouse work in all these cases, but a control may act twice.

## 6. Menus on screen

The menus are drawn in separate windows placed above the game (`src/overlay.hpp`). They are created the first time a menu opens, never take the keyboard nor the mouse, and let clicks through. The outside of the disc is cut out, without gradual transparency: no compositor is needed.

The wheel itself is computed in `src/wheel.hpp`, which contains no Windows call and is tested separately. The names are drawn once per menu, then reused. An image is computed only while something moves: a menu at rest costs nothing. If three images in a row take more than 25 ms, the motion is skipped.

The display functions of the game (Direct3D, Vulkan, OpenGL) are not touched. In return, a game in **exclusive** full screen may cover the menus: use the borderless window mode then.

## 7. Safety

- Input is sent only while the game is **in front**.
- Everything is released when the game leaves the front, when the pad disconnects and when the action set changes.
- The DLL does not use the network and writes only in its own folder: the journal and the two templates to complete, never overwritten when they exist.
- The journal holds states, counters, line numbers, the name of the executable and those of the profiles. It holds no key and no label.
- In a crash handler (`…CrashHandler…`), the DLL only relays.
- There is no anti-cheat or protection bypass. Do not use keyB-mapping with a protected online game.

## What is tested

- **Engine:** portable tests with AddressSanitizer and UndefinedBehaviorSanitizer, including damaged files and hundreds of thousands of random pad states.
- **DLL:** 38 scenarios under Wine, 32 and 64-bit, with a test program and a scripted pad: `xinput1_3`, `xinput1_4` and `xinput9_1_0`, linked to the game or loaded later, pad remapped, hidden or left visible, `version.dll` loaded late, menu opened by a layer, no profile, no Wine setting. `xinput1_1` and `xinput1_2` are not covered.
- **Not tested automatically:** real pads, real games, Proton, Windows.
