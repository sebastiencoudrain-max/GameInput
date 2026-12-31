# How it works

[Français](../fr/FONCTIONNEMENT.md) · [Home](../../README.md)

## Overview

```
pad ──► Wine's XInput ──► keyB-mapping ──► keyboard and mouse (SendInput) ──► game
                               ▲      └──► remapped pad (xinput name) ──────► game
                         .vdf profile
```

Everything happens inside the game process. Nothing runs outside it, and everything stops with it.

## 1. Being loaded by the game

A Windows game asks for some DLLs by name, for example `version.dll`. Windows and Wine look in the game folder first. By carrying that name, keyB-mapping is loaded without changing the game.

Wine however prefers its own DLLs for system names. `WINEDLLOVERRIDES="version=n,b"` reverses that preference for this one name.

## 2. Relaying the real DLL

The game still needs the original functions. When loaded, keyB-mapping:

1. checks the name it was loaded under;
2. loads the DLL of the same name from Wine's system folder;
3. passes every call to the original function, without touching its parameters.

One file holds the 333 functions of the nine possible DLLs, so renaming it is enough. A function missing from the system answers with a clean error instead of crashing the game.

The list is in `src/exports.txt`; `tools/generate_exports.py` turns it into the relay table.

## 3. Reading the profile

The `.vdf` file uses Valve's KeyValues text format. It is read in three steps:

1. **Parsing** (`src/vdf.hpp`): the text becomes a tree. Size, depth and number of elements are limited. `#include` directives are never followed.
2. **Compiling** (`src/profile.hpp`): a Steam file keeps old, disabled groups. Only active groups are kept, with their references and mode shifts. What cannot be resolved is reported.
3. **Running** (`src/mapper.hpp`): the engine applies the profile to the state of the pad.

## 4. Translating the pad

A worker thread reads the pad about every 8 ms, through the system XInput DLL.

- **Keys and mouse** are sent with `SendInput`. Every key is counted: if two buttons hold the same key, the game gets one press and one release.
- **Keyboard:** the virtual key and the hardware code are sent together. With the hardware code alone, Wine 9.0 delivered an unknown key in our tests.
- **Mouse:** movements are cut into small steps, to stay under the pointer acceleration threshold.
- **Radial menus:** a direction must be held for about 40 ms. A quick sweep does not fire the entries it crosses.

The key names of a profile mean the **letter**, not the position on the keyboard: `W` stays W on an AZERTY layout.

## 5. Virtual or hidden pad

Under an `xinput` name, keyB-mapping answers by itself when the game asks for the state of the pad:

| The profile… | The game sees… | Journal |
|---|---|---|
| uses pad controls | the remapped pad | `game_pad=virtual` |
| only uses keyboard and mouse | no pad | `game_pad=hidden` |
| same, with `HidePad=0` | the real pad | `game_pad=real` |
| is missing or unusable | the real pad | `mapper idle` |

Rumble is passed to the real pad. Only the first pad found is translated; the others are passed through unchanged.

Under another name (`version`, `winmm`…), the game always sees the real pad. If it handles the pad by itself, a control may act twice.

**Several copies.** A game may load the DLL under several names. The first copy does the mapping; the others relay and read the same state.

## 6. Safety

- Input is sent only while the game is **in front**.
- Everything is released when the game leaves the front, when the pad disconnects and when the action set changes.
- The DLL does not use the network and writes only in its own folder: the journal and the action template.
- The journal holds states, counters, line numbers, the name of the executable and those of the profiles. It holds no key and no label.
- In a crash handler (`…CrashHandler…`), the DLL only relays.
- There is no anti-cheat or protection bypass. Do not use keyB-mapping with a protected online game.

## What is tested

- **Engine:** portable tests with AddressSanitizer and UndefinedBehaviorSanitizer, including damaged files and hundreds of thousands of random pad states.
- **DLL:** 22 scenarios under Wine, 32 and 64-bit, under seven names (`version`, `winmm`, `winhttp`, `dinput8`, `xinput1_3`, `xinput1_4`, `xinput9_1_0`), with a test program and a scripted pad. `xinput1_1` and `xinput1_2` are not covered.
- **Not tested automatically:** real pads, real games, Proton, Windows.
