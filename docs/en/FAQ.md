# Frequently asked questions

🇫🇷 [Version française](../FAQ.md)

**Contents:** [General](#general) · [Safety](#safety) · [Compatibility](#compatibility) · [Using it](#using-it) · [The project](#project)

---

<a id="general"></a>
## General

### What is it, in one sentence?
A small file you drop into a Windows game's folder so that, on Linux, the game **recognizes your controller** when it used to ignore it. Full explanation: [How does it work?](HOW_IT_WORKS.md)

### Is it a driver? Do I need an administrator password?
No and no. Nothing is installed into the system. The files stay in the game's folder and only affect that game.

### Is this made by Microsoft or Valve?
No. It's an **independent community project**, volunteer-run and free (GPL-3.0 license). It builds on the original work of [andrew-ld/gameinput2xinput](https://github.com/andrew-ld/gameinput2xinput) and on the free [SDL](https://www.libsdl.org/) library.

### Why doesn't Proton fix this problem by itself?
GameInput support depends on the Wine/Proton version and on the features the game asks for. If your game and controller already work without this DLL, don't install it.

<a id="safety"></a>
## Safety

<a id="anti-cheat"></a>
### Can I get banned from an online game?
**We can't guarantee there will be no penalty.** Our file doesn't cheat: it gives no advantage and doesn't modify the game. But some anti-cheat systems monitor the files in the game's folder and may consider any unknown file suspicious. For **online, competitive** games protected by anti-cheat, if in doubt, don't use it. Never use it to bypass a protection.

### Is the file safe?
- The **source code** is public and readable in this repository; that is not a security audit or a guarantee.
- `gameinput.dll` is **built automatically** on GitHub's servers (GitHub Actions) from this source code. `SDL3.dll` is the official release published by the SDL project, whose integrity is checked at build time.
- Each release publishes the **fingerprints** of its archives (`SHA256SUMS.txt`) so you can check they haven't been altered.
- Our logging is local; the offline summary tool uploads nothing.
- It is **not digitally signed**: a Windows antivirus may be suspicious of it. Check the fingerprint rather than disabling your antivirus.

### What's in the log? Can I share it?
The log contains technical information: version, settings, detected controllers (manufacturer and model), counters and errors. It **does not contain** the buttons you press, nor your files. It may still contain details about your setup: **don't post it publicly in full** without reviewing it. See [Share your result](SHARE_YOUR_RESULT.md).

<a id="compatibility"></a>
## Compatibility

### Is my game compatible?
We don't know yet for most games. Controller reading was validated by the maintainer on **RENNSPORT** (Batocera 44, Proton) with RC5 (0.1.0 logic). On 18 December 2026 the maintainer also confirmed overall physical acceptance of 1.0.0 in the same scope. DreamWorks Shrek 2 Remastered was also confirmed on 1.0.0 / Batocera 44 / Proton, including vibration and reconnect. Kingdom Come: Deliverance II was played for several hours without any problem with the 1.7.1-rc.1 candidate, including vibration and reconnection (Batocera / Proton, reported by the maintainer on 1 January 2027). See the [game compatibility register](../compatibility/GAMES.md). Everything else is still to be tested, and every test counts. See the [results table](SHARE_YOUR_RESULT.md#results).

### Steam Deck?
The installation method is the same as for any Linux system with Steam: [Steam guide](install/STEAM_LINUX.md#steam-deck-and-steamos). It hasn't been tested on Steam Deck by the team yet.

### Which controllers?
With the provided settings, any controller that Proton/Wine presents as **XInput**: that's the case for Xbox controllers, and often for others (PlayStation, Switch Pro, 8BitDo…), depending on your system and the Steam Input setting. A controller that XInput doesn't see may be recognized with the `Mode=SDL3` setting (see [Settings](SETTINGS.md)). Actual compatibility depends on your system and the game. With 1.0.0, **racing wheels, pedals, flight sticks, keyboards and mice** are not supported. The 1.5 to 1.7 candidates add wheels and joysticks (with force feedback), still to be tested; keyboards and mice remain unsupported.

### Several controllers / local multiplayer?
Several controllers can be detected (the maintainer tested with two). Playing with several people **at the same time** hasn't been checked yet.

### What about Windows?
Usually unnecessary: Microsoft already provides GameInput. See [Windows](install/WINDOWS.md).

### Mac?
Not tested. Our file is designed for Windows games under Wine/Proton (Linux) or on Windows. It has never been tried with CrossOver or other macOS solutions.

<a id="using-it"></a>
## Using it

### Do I need to reinstall after a game update?
Sometimes. A game update can reorganize its folder or replace files. If the controller stops working after an update, check that our files are still next to the game's program, and that the launch line is still there.

### Do I need to install anything else (Visual C++, .NET…)?
The runtime needs no extra system installation on the intended path. The game and its runner still have their own requirements.

### Why are there about thirty files in the archive when only 3 are needed?
The others are licenses, release notes, the `INSTALL.md` guide, a report tool (`unified-log-report.exe`) and automated test results, published for transparency. Only `gameinput.dll`, `SDL3.dll` and `gameinput.ini` go into the game's folder. From the 1.6 candidate on, `gamecontrollerdb.txt` goes there too.

### Can I use the same installation for several games?
You need to copy the 3 files **into each game's folder**, and add the launch line **for each game**. That's on purpose: each game stays independent.

### I don't want this file any more.
[Uninstall](install/UNINSTALL.md) explains how to restore the backed-up files and settings.

<a id="project"></a>
## The project

### Why are there several versions (unified, XInput 1.5.0, SDL3…)?
The project started with a version that only spoke XInput (GameInput2XInput). The **unified version** now brings XInput and SDL3 together in a single file: it's the one to use. The others are kept for history and testing.

### How can I help?
By **testing and sharing your result**, even a negative one: it's the most useful contribution. See [Share your result](SHARE_YOUR_RESULT.md). Developers will find a starting point in [the technical documentation](README.md#technical).
