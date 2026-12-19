# Glossary

🇫🇷 [Version française](../GLOSSAIRE.md)

The technical words you'll come across in this documentation, explained simply.

| Word | Explanation |
|---|---|
| **DLL** | A Windows program file (`.dll`) that a game loads to use a specific feature. Our `gameinput.dll` is a DLL. |
| **GameInput** | Microsoft's recent technology that games use to read controllers, keyboards, etc. It's the "language" your game speaks. |
| **XInput** | Microsoft's older controller technology (Xbox 360 era). Proton and Wine handle it very well. |
| **SDL / SDL3** | A free library, widely used by games and emulators, that can read a large number of controllers. `SDL3.dll` is version 3. |
| **Wine** | Free software that runs Windows programs on Linux by "translating" their requests. |
| **Proton** | The version of Wine built into Steam, tuned for games. GE-Proton and Proton-CachyOS are variants of it. |
| **Runner** | In Lutris, Heroic or Batocera: the Wine or Proton version used to run a game. |
| **Launcher** | The software that starts your games: Steam, Heroic, Lutris, Bottles, or the Batocera interface. |
| **Prefix**, **bottle** | The "fake Windows drive" in which Wine/Proton installs and runs a game. |
| **Launch options** | A field in a game's Steam properties where you can add settings at startup. |
| **`%command%`** | A special word in Steam launch options, replaced by "the command that launches the game". |
| **Environment variable** | A named setting passed to the game at startup (for example `WINEDLLOVERRIDES`). |
| **`WINEDLLOVERRIDES`** | The variable that tells Wine/Proton which version of a DLL to use. |
| **`n,b`** (native, builtin) | "Prefer a Windows DLL (*native*) over Wine's built-in version (*builtin*)." The loader still has to find a compatible local DLL. |
| **x64 / x86** | The 64-bit / 32-bit versions of a program. Our file must match **the game's**. |
| **`.exe`** | A Windows program. A game's "real" `.exe` is the one that runs the game, not its launcher. |
| **INI** | A text settings file, organized in `[Section]` headers and `Key=Value` lines. |
| **Log** | A text file where our DLL notes what it does. It's used to check and troubleshoot. |
| **Mode / backend** | The method our file uses to read the controller: XInput, SDL3, or Hybrid (XInput provides the gamepads, SDL3 observes; from the 1.5 candidates on, SDL3 also provides wheels and joysticks). |
| **Steam Input** | A Steam feature that can convert and remap your controller before it reaches the game. |
| **Fingerprint (SHA-256)** | A kind of checksum computed from a file: if it matches the published one, the file is intact. (Not to be confused with a digital signature.) |
| **Stable / candidate (RC) version** | Stable: a release recommended by the maintainer, within a documented scope; this status doesn't guarantee universal hardware validation. Candidate: under test, for volunteers. |
| **HID / raw HID mode** | A USB device's raw data; in Proton (hidraw option), the controller arrives as is instead of being presented as an Xbox 360 controller. |
| **HIDAPI / DirectInput** | Two SDL drivers for reading a controller received as HID (1.6 and 1.7 candidates). |
| **Mapping** | A line saying which physical button is A, B, etc. (`gamecontrollerdb.txt` file). |
| **Anti-cheat** | Software in some online games that monitors the game to detect cheaters. |
| **ProtonDB** | A community site where players report how each game runs under Proton: [protondb.com](https://www.protondb.com/). |
