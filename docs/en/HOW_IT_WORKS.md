# How does it work? (no jargon)

🇫🇷 [Version française](../COMMENT_CA_MARCHE.md)

This page explains, without any technical background, **why your controller doesn't work in some Windows games on Linux**, and **what our small file does** to fix it. It takes about 5 minutes to read. You don't need to install anything to read it.

> In a hurry? Go straight to the [installation guide](install/README.md). You can come back here later.

---

## 1. The problem, in one picture

Imagine your game is a **tourist who speaks only one language**. To find out what you're doing with your controller, it asks its question in a recent language invented by Microsoft: **GameInput**.

- **On Windows**, Microsoft provides a "help desk" that understands GameInput. The game asks, the help desk answers ("button A is pressed"), and everything works.
- **On Linux**, your Windows game runs thanks to a **translator** called **Proton** (in Steam) or **Wine** (elsewhere). This translator knows the older controller languages very well, but depending on its version, its **GameInput** support may be missing or not good enough for this game.

The result: the game starts, the picture shows up, but **it doesn't "see" any controller**. Yet the same controller works perfectly in your other games.

```mermaid
flowchart LR
    J["🎮 Your Windows game<br/>“Which controller?”<br/>(language: GameInput)"]
    P["Proton / Wine<br/>(the translator)"]
    X["❌ Sign<br/>“service unavailable”"]
    J -->|asks in GameInput| P --> X
    X -. no useful answer .-> J
```

## 2. Our solution: an interpreter placed next to the game

Our project provides an **interpreter**: a file called `gameinput.dll` that you drop **into the game's folder**, next to its program.

- It **understands the game's question** (in GameInput).
- It **gets the answer** from something Linux already does very well: reading controllers.
- It **answers the game in its own language**.

The game thinks it is talking to Microsoft's help desk. In reality, our interpreter is answering.

```mermaid
flowchart LR
    J["🎮 Your Windows game"]
    D["📄 gameinput.dll<br/>(our interpreter,<br/>in the game's folder)"]
    X1["XInput<br/>(the classic controller language,<br/>well known to Proton/Wine)"]
    M["🕹️ Your controller"]
    J -->|question in GameInput| D
    D -->|request| X1
    X1 --> M
    M -. buttons, sticks .-> X1
    X1 -. controller state .-> D
    D -. answer in GameInput .-> J
```

### The three files to copy

| File | What it does, in plain words |
|---|---|
| `gameinput.dll` | The interpreter itself. **Required.** |
| `gameinput.ini` | A small text file with settings. The one provided is already set up correctly: **you don't need to change it**. |
| `SDL3.dll` | A free, widely used toolkit (the SDL project) that recognizes a large number of controller models. With the provided settings, the interpreter uses it as an **observer**, and the file is then **required**: without it, the interpreter refuses to start. |

The three files go **together**, in the **same folder**. From the 1.6 candidate on, the archive also contains `gamecontrollerdb.txt` (a community list of controller mappings), to copy to the same place.

## 3. "XInput", "SDL3", "Hybrid": what are we talking about?

Our interpreter can read the controller state in **two ways**:

- **XInput**: the older Windows controller language (the one from the Xbox 360 controller). Proton and Wine have spoken it fluently for years. It's the most proven path.
- **SDL3**: a toolkit used by many games and emulators, which recognizes a very large number of controller models.

The provided setting is called **Hybrid** (`Mode=Hybrid`). In this mode:

- **XInput is what provides the controller to the game**;
- **SDL3 starts alongside it, but only to observe**: it writes what it sees in the log, which helps troubleshooting. It doesn't add any controller, which avoids showing the same controller twice to the game. (With the 1.5 and later candidates, SDL3 also presents racing wheels, arcade sticks and flight sticks.)

You don't need to choose anything to get started.

> Your controller isn't seen by XInput? There is a `Mode=SDL3` setting, in which SDL3 provides the controller. It's explained in [Settings](SETTINGS.md) and [Troubleshooting](TROUBLESHOOTING.md).

## 4. Why do I need to add a line in Steam (or in my launcher)?

Some versions of Proton and Wine include their own `gameinput.dll`. To explicitly give priority to our local DLL, set the override, even if the files are already copied.

The line to add:

```text
WINEDLLOVERRIDES="gameinput=n,b" %command%
```

simply means: **"For gameinput, prefer a Windows DLL (n = native), and fall back to your built-in version (b = builtin)." The DLL still has to be found by the loader.**

- `%command%` is a special Steam word meaning "and now, launch the game normally".
- This line affects **only this game**. It changes nothing else on your computer.

## 5. What our file does… and doesn't do

**It does:**

- ✅ Make your **controllers** (buttons, sticks, triggers) visible to games that use GameInput.
- ✅ Handle **unplugging and replugging** a controller during play.
- ✅ Pass on the main **rumble** (as short, adjustable pulses).
- ✅ Write a **log** (a `.log` file next to the game) that lets you check it was loaded and helps troubleshooting.

**It doesn't:**

- ❌ It is **not a driver**: it doesn't install into Linux, doesn't ask for an administrator password and doesn't change your system.
- ❌ It does **not fix a game's other problems** (graphics, sound, crashes at launch, anti-cheat, online connection).
- ❌ With 1.0.0, it handles **controllers only**: keyboards, mice, racing wheels, pedals and flight sticks are not supported as such. The 1.5 to 1.7 candidates add wheels, joysticks and force feedback, still to be tested; keyboards and mice remain unsupported.
- ❌ It does **not imitate all** of GameInput: only the features useful for controllers are there. A game that requires a missing feature may still refuse to work.
- ❌ It is **not a Microsoft product**. It's a free, community project (GPL-3.0 license), not affiliated with Microsoft or Valve.

## 6. Will it work with my game?

Honestly: **we can't promise it**. Historically, the maintainer validated the controller-reading logic on **one game** (RENNSPORT, single-player), on **one system** (Batocera 44 with Proton), with one and then two controllers. That was RC5, whose logic was kept in stable 0.1.0. Version 1.0.0 keeps this logic and mainly adds diagnostics. On 18 December 2026 the maintainer confirmed successful overall 1.0.0 hardware acceptance in RENNSPORT on Batocera 44 / Proton. DreamWorks Shrek 2 Remastered also works with 1.0.0 on Batocera 44 / Proton (vibration and reconnect verified). Kingdom Come: Deliverance II was played for several hours without any problem with the 1.7.1-rc.1 candidate, including vibration and reconnection (Batocera / Proton, reported by the maintainer on 1 January 2027). See the [game register](../compatibility/GAMES.md). Everything else (Steam Deck, Bazzite, Mint, other games…) is **still to be discovered, with your help**.

Your game may be affected if:

- it is **recent** and made for Windows;
- it **starts** on Linux, but **completely ignores the controller** even though it works elsewhere;
- the controller **doesn't work any better** when you change Proton versions.

Your game is **not** affected if the controller already works in it: in that case, **don't install anything**.

Whether it works or not, **your feedback is valuable**: see [Share your result](SHARE_YOUR_RESULT.md).

## 7. Is it risky?

The installation is local to the game and **designed to be reversible**; back up the original state first:

- The files are copied **only into the game's folder**. To go back, remove only the files you added and restore your backed-up files and launch options. See [Uninstall](install/UNINSTALL.md).
- Nothing is sent over the Internet. The log stays on your disk.
- **Be careful with online games protected by anti-cheat**: replacing a game file may be misinterpreted by some anti-cheat systems. If in doubt, don't use it with those games. More details in the [FAQ](FAQ.md).

---

**What next?** → [Install, step by step](install/README.md) · [Frequently asked questions](FAQ.md) · [Glossary](GLOSSARY.md)
