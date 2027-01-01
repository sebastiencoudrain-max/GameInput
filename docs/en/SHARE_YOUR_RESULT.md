# Share your result

🇫🇷 [Version française](../SIGNALER_UN_RESULTAT.md)

**Whether it works or not, we want to hear how it went.** The team doesn't own every system, game or controller. Every report widens the list of known setups, and a **well-described failure is as useful as a success**.

No need to be a developer: you just answer a few questions.

## How to do it

1. You need a **GitHub account** (free): [create an account](https://github.com/signup).
2. Open the form: **[✉️ Send my result](https://github.com/sebastiencoudrain-max/GameInput/issues/new?template=compatibility-report.yml)**, answer the questions, then click **Create** (*Submit new issue*). You can write in **English** or French.
3. Just need help, or have a question? Use the project's [Discussions](https://github.com/sebastiencoudrain-max/GameInput/discussions).

Alternative for contributors used to GitHub: copy the [Markdown report template](../compatibility/COMMUNITY_REPORT_TEMPLATE.md) into `docs/compatibility/reports/<short-name>.md` in a fork, fill it in, and open a pull request. Don't edit the reviewed register directly.

## Useful information

Gather this information if you can ("I don't know" is an acceptable answer):

| Question | Where to find it |
|---|---|
| **Game** and its version | The game's title screen or menu, the Steam page |
| **Version of our file** | Name of the downloaded archive (e.g. `gameinput-unified-1.0.0-x64.zip`), or the `GameInput unified … requested=` line of the log. Note: the 0.1.0 log wrongly shows "0.1.0-rc.5"; in that case, give the archive name. |
| **x64 or x86** | The one you downloaded |
| **System** and its version | E.g. "SteamOS 3.7 (Steam Deck OLED)", "Bazzite 43", "Linux Mint 22.1", "Batocera 44" |
| **Proton / Wine** and its version | Steam: game Properties → Compatibility |
| **Controller(s)** | Model, **USB or Bluetooth**, how many |
| **Steam Input** | Enabled, disabled, or default (game Properties → Controller) |
| **Changed settings** | Did you change `gameinput.ini` or add anything else to the launch options? |
| **Without our file** | Did the controller work without it? (Normally not, otherwise the file wasn't needed.) |
| **Did the log file appear?** | Yes / no (see [Troubleshooting](TROUBLESHOOTING.md#dll-loaded)) |

Then, for each item, mark **✅ works**, **🟡 partly**, **❌ doesn't work**, **— not tested** or **N/A** (for example a controller without rumble motors):

- the game starts;
- the controller is detected;
- buttons, sticks and triggers **during actual gameplay** (not just in menus);
- vibration, and stopping it (N/A for a controller without rumble motors);
- unplugging and replugging the controller;
- several controllers (if you tried);
- quitting and relaunching the game.

"Not tested" isn't a failure: only test what you want to.

## What NOT to publish

Reports are **public**. Don't include:

- **raw** logs, even as attachments; prefer a filtered, reviewed and anonymized summary;
- your username, personal folder paths (`/home/your-name/…`), serial numbers, account names or other identifiers;
- game files.

If a full trace is needed, agree on an authorized private channel with the maintainer before sending it.

<details>
<summary>For confident testers: the automatic summary (optional, Windows or Wine)</summary>

The archive contains `unified-log-report.exe`, an **offline** tool that builds, from a log, a summary limited to approved technical fields. It can be attached to your report **after you've reviewed it**. Example, from the tool's folder:

```powershell
.\unified-log-report.exe "gameinput-unified-1234-56789.log" testimony batocera > compatibility-report.txt
```

Choose the appropriate evidence level (`testimony`, `fixture`, `reproduction`) and the exact distribution if known. This summary doesn't infer whether the game worked. [Detailed instructions](../../unified/INSTALL.md#collect-diagnostics--collecter-les-journaux).

</details>

Think you've found a **security problem**? Don't publish it: see the [security and reporting guidelines](https://github.com/sebastiencoudrain-max/GameInput/blob/main/SECURITY.md).

<a id="results"></a>
## Results so far

| Game | System / runner | Controllers | Input | Vibration | Reconnect | Version | Source |
|---|---|---|---|---|---|---|---|
| RENNSPORT | Batocera 44 / Proton | Not supplied | Overall success | Not detailed | Not detailed | 1.0.0 | Maintainer (18/12/2026) |
| DreamWorks Shrek 2 Remastered | Batocera 44 / Proton | Not supplied | ✅ | ✅ | ✅ | 1.0.0 | Maintainer (18/12/2026) |
| DreamWorks Shrek 2 Remastered | Batocera 44 / Proton | Xbox 360 (045e:028e) | ✅ | ✅ | Not detailed | 1.4.0-rc.1 | Maintainer (18/12/2026) |
| Kingdom Come: Deliverance II | Batocera / Proton | Not supplied | ✅ Several hours of play | Not detailed | Not detailed | 1.7.1-rc.1 | Maintainer (01/01/2027) |
| RENNSPORT | Batocera 44 / Proton | 1 then 2 controllers (incl. a GP2040-CE without rumble motors) | ✅ | ✅ on the controller with a motor | ✅ | 0.1.0-rc.5 (same logic as 0.1.0) | Maintainer |

RENNSPORT is a single-player game: detecting several controllers doesn't validate simultaneous multiplayer. The maintainer's 1.0.0 hardware acceptance was successful in this scope, with individual test details not supplied. [Tested games and candidates](../compatibility/GAMES.md). See the [register of platforms to test and reviewed results](../compatibility/COMMUNITY_COMPATIBILITY.md).

No community report has been reviewed yet: **yours could be the first.**

Community results are added to the register after review, with a link to the original report. A result only applies to the setup described: it guarantees nothing for other games or systems.

Thank you for your help! 🙏
