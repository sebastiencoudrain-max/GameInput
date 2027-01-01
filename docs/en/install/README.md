# Installing GameInput unified — where to start?

🇫🇷 [Version française](../../installer/README.md)

Installation means **copying 3 files into the game's folder** and then, on Linux, **adding one line** to the game's settings. No password and no terminal are needed on the main path. Allow 10 to 15 minutes the first time.

> Not sure what a DLL or Proton is? Read [How does it work?](../HOW_IT_WORKS.md) first (5 minutes).

## Choose your system

Each guide starts with the **common preparation** ([Prepare the installation](PREPARE.md): check that your game is affected, download the right file, find the right folder, make a backup), then gives the last step specific to your system.

> **On a Steam Deck?** Start by [switching to Desktop Mode](STEAM_LINUX.md#steam-deck-and-steamos): everything is done from the desktop.

| You play… | Guide to follow |
|---|---|
| With **Steam** on **Steam Deck / SteamOS** | [Steam on Linux](STEAM_LINUX.md#steam-deck-and-steamos) |
| With **Steam** on **Bazzite**, **CachyOS**, **Nobara**, **ChimeraOS** | [Steam on Linux](STEAM_LINUX.md) (see the notes for your system) |
| With **Steam** on **Linux Mint**, **Ubuntu**, **Pop!_OS**, **Fedora**, **Arch**… | [Steam on Linux](STEAM_LINUX.md) |
| On **Batocera** (`roms/windows` folder) | [Batocera](BATOCERA.md) |
| With **Lutris**, **Heroic**, **Bottles** or **Wine** directly | [Other launchers](OTHER_LAUNCHERS.md) |
| On **Windows** | [Windows](WINDOWS.md) — read carefully, it's usually **not needed** |

Your system isn't listed? If you launch the game with **Steam + Proton**, follow [Steam on Linux](STEAM_LINUX.md): the method is the same everywhere.

## Check that it works

Every guide ends with the same simple check: **a new `gameinput-unified-….log` file may appear in the DLL's folder** after launching. It confirms our DLL was called, provided logging is enabled and the folder is writable; its absence does not prove the DLL wasn't loaded. You still need to test the controller afterwards. Details in [Troubleshooting](../TROUBLESHOOTING.md#dll-loaded).

## If something goes wrong

- [Troubleshooting](../TROUBLESHOOTING.md): common problems and their solutions, sorted by symptom.
- [Uninstall](UNINSTALL.md): restore the original files and settings.
- [Share your result](../SHARE_YOUR_RESULT.md): even a failure helps us.

## Which version should I download?

| Version | For whom? |
|---|---|
| **GameInput unified 1.7.1** (recommended stable) | Recommended published version, the one these guides describe. **Its code was played for several hours in Kingdom Come: Deliverance II on Batocera / Proton**, including vibration and reconnection; other configurations remain to be tested. Wheels and force feedback are experimental. |
| GameInput unified 1.0.0 (previous stable) | Fallback if 1.7.1 causes problems: confirmed in RENNSPORT and DreamWorks Shrek 2 Remastered / Batocera 44 / Proton. Same installation, without `gamecontrollerdb.txt`. [Release page](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/gameinput-unified-1.0.0). |
| GameInput unified 0.1.0 (first stable) | Older: it keeps the RC5 logic tested on RENNSPORT / Batocera 44 / Proton. Same installation. [Release page](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/gameinput-unified-0.1.0). |
| GameInput2XInput 1.5.0 (older generation, a single file) | Plan B if the unified version doesn't work with your game. [Its guide is separate](https://github.com/sebastiencoudrain-max/GameInput/tree/master). Never mix the two. |

The other downloads on the releases page (SDL3 POC, HID, Steam Input, guided probe…) are **experiments for developers**: ignore them. The "GameInput unified 1.x.0-rc.N" pre-releases (currently 1.8.0-rc.1) are candidates under test for volunteers, with no hardware acceptance of their new features yet.

The archive also contains a short technical guide in English: [INSTALL.md](../../../unified/INSTALL.md).
