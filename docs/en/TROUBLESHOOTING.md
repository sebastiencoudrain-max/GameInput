# Troubleshooting

🇫🇷 [Version française](../DEPANNAGE.md)

Problems are sorted **by what you observe**. Always start with section 1: it tells you whether the game is actually using our file.

**Contents:**
1. [Is our file actually being used?](#dll-loaded)
2. [No log file appears](#no-log)
3. [The log exists, but the controller doesn't respond](#loaded-no-controller)
   - *Candidates:* [background / Alt+Tab](#background) · [wheel](#wheel) · [mixed-up buttons](#mappings)
4. [The game no longer starts](#no-longer-starts)
5. [Duplicate controller, or the wrong controller](#duplicates)
6. [Vibration missing, too short, or not stopping](#vibration)
7. [The controller doesn't come back after unplugging](#reconnect)
8. [The logs take up space](#disk-space)
9. [Still stuck?](#stuck)

---

<a id="dll-loaded"></a>
## 1. Is our file actually being used?

Our file writes a **log** when its factory (the GameInput entry point) is called, provided logging is enabled and the folder is writable. Check the file's date: an old log proves nothing. After launching and quitting the game, look in the folder where you copied `gameinput.dll`:

- **A `gameinput-unified-<numbers>.log` file has appeared** → the game loaded our file and asked it for the controller. That doesn't prove everything works yet: if the controller doesn't work, go to section 3.
- **No recent file of that kind** → there's no confirmation that the DLL was loaded or called. See section 2.

The log is a plain text file: you can open it with any editor. The lines that matter to you are explained below. Among the first lines you'll find:

- `GameInput unified 1.0.0 requested=…`: the version of our file;
- `runtime_info … arch=x64 wine=1 …`: `arch` shows whether the 64-bit or 32-bit version is in use, and `wine=1` means the game is running under Wine/Proton (`wine=0` on Windows).

> The log is created unless you've disabled it (`Enabled=false` in `gameinput.ini`, or `GAMEINPUT_LOGGING=0` in the launch options). The folder must also be writable.

<a id="no-log"></a>
## 2. No log file appears

Check, in this order:

1. **Are the files in the right folder?** They must be next to the game's **actual** program, not the launcher. For Unreal Engine games, it's often `Binaries/Win64/`. See [Prepare → find the right subfolder](install/PREPARE.md#folder).
2. **Is the launch line in place?** (Linux only.) In Steam: `WINEDLLOVERRIDES="gameinput=n,b" %command%`, with straight quotes `"` (not `« »` or `“ ”`), and `%command%` at the end. On Batocera: the `ENV=` line in `autorun.cmd`. In Heroic/Lutris: the **game's** variable (not the global settings).
3. **Right version, 64-bit or 32-bit?** <a id="wrong-architecture"></a>Check the executable's real architecture before switching archives. A wrong architecture can cause a loading failure, a fallback to builtin, or prevent the game from starting. See [Prepare → 64-bit or 32-bit](install/PREPARE.md#architecture).
4. **Were the files renamed?** They must be named exactly `gameinput.dll`, `SDL3.dll`, `gameinput.ini`. Watch out for Windows hiding extensions: a file shown as `gameinput.dll` may actually be named `gameinput.dll.dll`.
5. **Is the folder writable?** With some formats (a read-only compressed game on Batocera, a protected folder), the log can't be created. Our file may then work without a log: test the controller.
6. **Does the game really use GameInput?** If the controller wasn't working for another reason, our file can't help. On Windows, a game may load GameInput from the system and ignore a file placed in its folder (see [Windows](install/WINDOWS.md#check)).

<a id="loaded-no-controller"></a>
## 3. The log exists, but the controller doesn't respond

Open the `gameinput-unified-….log` file and search for the following words (Ctrl+F):

| You find… | What it means | What to do |
|---|---|---|
| `backend selected=` | Our file started correctly. | Check whether there are also `connect id=` lines (below). |
| `connect id=` | A controller was published by the runtime. Device identifiers, if shown, don't prove which physical controller it is, nor that the game actually uses its input. | Our file is providing the controller. If the game still doesn't react, try `Mode=SDL3` (see [Settings](SETTINGS.md)) and change the game's **Steam Input** setting, one change at a time. |
| `backend selected=` but **no** `connect id=` | Our file works, but presents **no** controller to the game. | Plug in the controller **before** launching the game. Check that it works in another game under the same Proton. Change the **Steam Input** setting. Look at the next row of the table. |
| `hybrid candidate provider=sdl3` (Hybrid mode), **without** a `connect id=` line | SDL3 sees your controller, but XInput doesn't. In Hybrid mode, only XInput provides the controller to the game. | Switch to **`Mode=SDL3`** (that's exactly what this setting is for), or keep Hybrid with `Priority=SDL3,XInput`. |
| `SDL local load failed hr=8007007e` | `SDL3.dll` can't be found: it isn't in the same folder as `gameinput.dll`. | Copy `SDL3.dll` from **the same archive**, or switch to `Mode=XInput`, which doesn't need it. |
| `SDL local load failed hr=800700c1` | `SDL3.dll` is the wrong version (32/64-bit). | Copy `SDL3.dll` again from **the same archive** as `gameinput.dll`. |
| `SDL local load failed hr=800700aa` | The game **already uses its own SDL3**, loaded from somewhere else. | Switch to **`Mode=XInput`**. |
| `backend failed=… hr=8007051a` | An `SDL3.dll` of **another version** than the one provided was found (often the game's own). | If you had replaced the game's `SDL3.dll`, put the original back and switch to `Mode=XInput`. Otherwise, copy the one from the archive again. |
| `backend selection failed` | No method could start. | Look at the lines just above (often one of the SDL cases above). As a last resort, try `Mode=XInput`, then [share your result](SHARE_YOUR_RESULT.md). |
| `invalid Backend/Hybrid configuration` | The `gameinput.ini` file contains an invalid value. | Put the archive's original `gameinput.ini` back, then make one change at a time. |

> HRESULT codes are hints, not exclusive diagnoses (for example, a missing SDL3 dependency can also prevent it from loading). The other lines in the log (`heartbeat`, `history_device`, `adjacent`, `correlation`…) are meant for developers. You don't need to understand them.

<a id="background"></a>
### The controller stops responding after Alt+Tab, or while the game is visible (1.3.0-rc.1 candidate and later)

With **1.3.0-rc.1**, or with `FocusPolicy=Honor` from 1.4.0-rc.1 on, the controller is put at rest, if the game asks for it, when **another** window comes to the front: this is intended, and it comes back when you return to the game (click its window if needed). The log then contains `focus background` followed by `focus foreground`. If the controller stays silent while the game is in front, or `focus background` appears without you switching windows, set `FocusPolicy=Ignore` in the `[Input]` section of `gameinput.ini` (the default since 1.4.0-rc.1, see [Settings](SETTINGS.md#background)) and [report it](SHARE_YOUR_RESULT.md).

<a id="wheel"></a>
### The wheel is not recognized, or the pedals are inverted (1.5.0-rc.1 candidate)

1. Check `Mode=Hybrid` or `Mode=SDL3` in `gameinput.ini` (not `XInput`) and `Joysticks=true` in the `[Input]` section.
2. Look for `joystick connect` in the log. Missing: Wine/Proton does not show the wheel to SDL3; check that it works in another game under the same Proton. Present with `family=generic`: the wheel is seen as a generic controller; its axes and buttons remain available to games with their own controls setup.
3. Throttle or brake "pressed" at rest: set `InvertPedals=true` in the `[Wheel]` section.
4. No force feedback: the `joystick connect` line ends with `ffb=0x0` when Wine does not expose the wheel's force feedback. [Report it](SHARE_YOUR_RESULT.md) with the wheel model.

<a id="mappings"></a>
### Mixed-up buttons, or controller seen as a "joystick" (1.6.0-rc.1 candidate)

1. With `Mode=SDL3` or `Mode=Hybrid`, look for `sdl device` in the log: one line per device SDL sees. `driver=xinput` and `PID=028e`: Wine presents the controller as an Xbox 360 controller (usual Proton setting). `driver=hidapi` or `directinput` with the real `VID`/`PID`: the controller arrives as raw data (Proton's raw HID mode).
2. `role=joystick` and `mapping=none`: SDL does not know it is a gamepad. `role=gamepad` but mixed-up buttons: the mapping in use is wrong.
3. In both cases, check that `gamecontrollerdb.txt` (provided) is next to `gameinput.dll` and that `gameinput.ini` contains `MappingsFile=gamecontrollerdb.txt` (see [Settings → badly recognized controller](SETTINGS.md#mappings)), restart and check for `mapping=file`. Controller on `driver=hidapi` or `directinput` (raw HID mode): switch to `Mode=SDL3`, or set `Priority=SDL3,XInput` in Hybrid. With the provided setting (`Priority=XInput,SDL3`), a controller XInput doesn't see is never presented to the game, even with `mapping=file`; from the 1.7.1 candidate on, the log says so with a `hybrid hint` line.
4. Still nothing: copy the `guid=` value of the `sdl device` line and add a line `guid,Controller name,a:b0,b:b1,…,platform:Windows,` at the end of the file (SDL2 Gamepad Tool helps find the button numbers). A line from the community file only applies when its GUID matches exactly, driver included: a line written for `directinput` does not help if the controller arrives through `hidapi`. Or [report it](SHARE_YOUR_RESULT.md) with that log line.
5. `sdl mappings … status=missing`: the file is not next to `gameinput.dll`, or its name does not match `MappingsFile`.
6. 1.7.0-rc.1 candidate: controller on `driver=hidapi` with buttons in the wrong places → in `gameinput.ini`, section `[SDL3Devices]`, replace `hidapi` with `directinput` on that controller's line and restart (see [Settings → HIDAPI or DirectInput](SETTINGS.md#hid-driver)).

Bluetooth controllers do not get through Proton's raw HID mode: keep the usual Proton setting (SDL enabled) for them.

<a id="no-longer-starts"></a>
## 4. The game no longer starts

1. **Remove our file** ([Uninstall](install/UNINSTALL.md)) and check that the game starts as before. If it doesn't, the problem lies elsewhere (a game or Proton update…).
2. If it starts without our file, try again, checking the **64/32-bit version** and the **folder**.
3. Check that you **didn't replace an `SDL3.dll` that belonged to the game**. If you did, put the original back (or use **Verify integrity of game files** in Steam) and follow the `Mode=XInput` instructions in [Prepare](install/PREPARE.md#folder).
4. Still failing? That's valuable information: [share your result](SHARE_YOUR_RESULT.md), giving the game, the system and the Proton version.

<a id="duplicates"></a>
## 5. Duplicate controller, or the wrong controller

- The provided setting only presents controllers seen by XInput to the game: SDL3 only observes, it doesn't add duplicates. (From the 1.5 candidates on, SDL3 also presents wheels and other non-gamepad controllers; a game that only asks for gamepads doesn't see them.)
- A duplicate may come from **Steam Input**, which can present a virtual controller in addition to the real one. Change the game's **Steam Input** setting (Properties → Controller), one change at a time.
- Several controllers plugged in: for a first try, plug in **only one**.
- If you had switched to `Mode=SDL3`, go back to the provided setting (`Mode=Hybrid`) to compare.

<a id="vibration"></a>
## 6. Vibration missing, too short, or not stopping

- **Too short:** by default, each vibration request from the game lasts **250 milliseconds**. Some games request a long vibration only once: it then seems cut off too early. Try `PulseMs=500`, then `PulseMs=1000` in `gameinput.ini` (see [Settings](SETTINGS.md#vibration)).
- **Missing:** check that your controller vibrates in another game on Linux. Some controllers (or some Bluetooth modes) don't pass rumble through.
- **Not stopping:** that's not the expected behavior. Quit the game, switch off the controller, and [report it](SHARE_YOUR_RESULT.md), describing what you were doing.
- **Trigger** rumble (Xbox One/Series controllers) is not guaranteed.

<a id="reconnect"></a>
## 7. The controller doesn't come back after unplugging

After replugging, the controller may take **a moment** to reappear. Some games show a "controller disconnected" message and ask you to press a button: do so. If it never comes back, note whether it's **USB or Bluetooth** and [report it](SHARE_YOUR_RESULT.md).

<a id="disk-space"></a>
## 8. The logs take up space

Each process that calls our DLL with logging enabled may create **a new** `gameinput-unified-….log` file, of at most **64 MiB** by default (adjustable with `MaxFileMiB`, see [Settings](SETTINGS.md)). Reaching the cap or a write error can interrupt diagnostics; the limit is per file, not for all logs combined. Old files are **never deleted automatically** (so that information useful for troubleshooting is never lost).

- You can **safely delete** old logs you no longer need.
- To stop creating them altogether: in `gameinput.ini`, set `Enabled=false` under `[Logging]`. You'll then have no way to check that everything works.

<a id="stuck"></a>
## 9. Still stuck?

[Share your result](SHARE_YOUR_RESULT.md), even if incomplete. Include at least: the game, your system, the Proton version, the controller model (USB or Bluetooth), what you tried, and the relevant technical information, after reviewing it. Don't publish any raw log. For long sessions, see [advanced diagnostics](SETTINGS.md#advanced-diagnostics).
