# Settings (`gameinput.ini`)

🇫🇷 [Version française](../REGLAGES.md)

**For most players, there is nothing to set.** The provided `gameinput.ini` file is already configured with the recommended settings. Only change it if a guide or the [Troubleshooting](TROUBLESHOOTING.md) page tells you to.

## How to edit the file

1. **Close the game.** Settings are only read at launch.
2. Open `gameinput.ini` (in the game folder) with a **plain text editor**: Kate, Gedit, Notepad, Notepad++…
3. Change **one value at a time**, save, relaunch the game.
4. If in doubt, copy the original `gameinput.ini` from the downloaded archive again.

A line starting with `;` is a comment: it is ignored.

> ⚠️ Never add an explanation **on the same line** as a setting (for example `Mode=XInput ; test`): the value would be misread, and our file would refuse to start. The only exception: `[SDL3Devices]` lines (1.7 candidate), written automatically with the controller name after `;`.

## Settings players may need

### 1. How the controller is read — `[Backend]` `Mode=`

| Value | In plain words | When to use it |
|---|---|---|
| `Hybrid` | **Provided setting.** The controller is provided to the game by **XInput**. SDL3 starts alongside it, but **only to observe** and enrich the log (from the 1.5 candidates on, SDL3 also presents wheels and other controllers, see section 5). A controller XInput doesn't see (Proton's raw HID mode) is not presented to the game: use `Mode=SDL3` then, or keep `Mode=Hybrid` with `Priority=SDL3,XInput` (SDL3 then presents the controllers, XInput observes). Requires `SDL3.dll`. | Default. |
| `XInput` | XInput only, the most proven method under Proton/Wine. The game sees the same controllers as in Hybrid, but **without needing `SDL3.dll`**. | If the game already ships its own `SDL3.dll`, or if the log reports a problem with SDL3. |
| `SDL3` | SDL3 only: **SDL3 provides the controller** to the game. It recognizes many models. Requires `SDL3.dll`. | If your controller **isn't detected** with the provided setting (see [Troubleshooting](TROUBLESHOOTING.md#loaded-no-controller)). |
| `Auto` | Tries the first method on the `Priority=` line, then the second one if the first **fails to start** (not if it starts but finds no controller). | Rarely useful for a player. |

Example, to switch to SDL3 only:

```ini
[Backend]
Mode=SDL3
```

> **Steam tip, without touching the file:** to try a method for one session, add `GAMEINPUT_BACKEND=SDL3` (or `XInput`, `Hybrid`, `Auto`) at the start of the launch options:
> `GAMEINPUT_BACKEND=SDL3 WINEDLLOVERRIDES="gameinput=n,b" %command%`
> As long as it's there, this value overrides the one in the file. A misspelled value is **silently ignored**: the file's setting then stays in effect.

<a id="vibration"></a>
### 2. Vibration length — `[Rumble]` `PulseMs=`

By default, each vibration request from the game lasts **250 milliseconds** (a quarter of a second). If vibrations seem cut off too early, increase the value:

```ini
[Rumble]
PulseMs=500
```

Accepted values: `1` to `1000`. Try `500`, then `1000`. An invalid value is replaced with 250.

### 3. The log — `[Logging]`

```ini
[Logging]
Enabled=true
MaxFileMiB=64
HeartbeatMs=5000
```

- `Enabled=true` (**provided**, and the default value): a log can be created when the DLL is called, if the folder is writable. It's what lets you check that our file is loaded, and it helps troubleshooting. `false`: no log.
- `MaxFileMiB`: maximum size **of each log**, in mebibytes (MiB) (`16` to `1024`, **64** by default).
- `HeartbeatMs`: how often summaries are written to the log, in milliseconds (`1000` to `60000`, **5000** by default). Only change it if the team asks you to.

Old logs are **never deleted automatically**. You can delete them yourself. See [Troubleshooting → disk space](TROUBLESHOOTING.md#disk-space).

Steam tip: `GAMEINPUT_LOGGING=0` (or `1`) in the launch options overrides `Enabled`.

<a id="background"></a>
### 4. The game in the background — `[Input]` `FocusPolicy=` (1.3.0-rc.1 candidate and later)

This setting only exists from the **1.3.0-rc.1** candidate on; 1.0.0 ignores it. Some games ask to stop receiving the controller when their window is no longer in front (as on Windows). Since **1.4.0-rc.1**, our file **ignores** that request by default: the controller is always delivered to the game.

```ini
[Input]
FocusPolicy=Ignore
```

- `Ignore` (**provided**, and the default since 1.4.0-rc.1): always deliver the controller, even when the game is in the background.
- `Honor` (optional): follow the game's request. If you switch to **another** window (Alt+Tab, desktop, another program), the game sees the controller at rest and vibrations stop; everything comes back as soon as you return to the game. When in doubt, the game is treated as being in front. Nothing changes for a game that asks for nothing.

With `Honor`, if the controller stops responding while the game is clearly visible, set `FocusPolicy=Ignore` back and [report it](SHARE_YOUR_RESULT.md). See [Troubleshooting → background](TROUBLESHOOTING.md#background).

<a id="wheel"></a>
### 5. Wheels and other controllers — `[Input]` `Joysticks=` and `[Wheel]` `InvertPedals=` (1.5.0-rc.1 candidate and later)

From the **1.5.0-rc.1** candidate on, our file also presents racing wheels, arcade sticks, flight sticks and other controllers that SDL3 does not recognize as gamepads, with their force feedback when available. This only works with `Mode=Hybrid` (provided) or `Mode=SDL3`, not with `Mode=XInput`.

```ini
[Input]
Joysticks=true

[Wheel]
InvertPedals=false
```

- `Joysticks=true` (**provided**, and the default): wheels and other controllers are presented to the game. `false`: gamepads only (1.4 behavior). A game that only asks for gamepads never sees the wheel.
- `InvertPedals=false` (**provided**): set `true` if, in the game, the throttle or brake look pressed while you are not touching the pedals.

See [Troubleshooting → wheel](TROUBLESHOOTING.md#wheel).

<a id="mappings"></a>
### 6. Badly recognized controller (mixed-up buttons) — `[SDL3]` `MappingsFile=` (1.6.0-rc.1 candidate and later)

From the **1.6.0-rc.1** candidate on, our file uses a list of controller mappings in the [SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB) format. This helps when a controller is seen but its buttons are mixed up, or when it is not seen as a controller at all, especially with Proton's raw HID mode (wired controller). It only works with `Mode=SDL3` or `Mode=Hybrid`. For a controller XInput doesn't see (Proton's raw HID mode), use `Mode=SDL3`, or Hybrid with `Priority=SDL3,XInput`: with the provided setting (`Priority=XInput,SDL3`), only controllers seen by XInput are presented to the game, even if the file fixes their mapping.

1. Copy `gamecontrollerdb.txt` (provided in the archive) **next to `gameinput.dll`**, like the other files.
2. The provided `gameinput.ini` already contains:

```ini
[SDL3]
MappingsFile=gamecontrollerdb.txt
```

3. Restart the game. The log contains `sdl mappings file="gamecontrollerdb.txt" status=ok`, and the `sdl device` line of your controller says `mapping=file` if the file knows it.

- `gamecontrollerdb.txt` (**provided**, with the file itself in the archive): the community [SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB) of 17 December 2026, copied as is (874 Windows lines, including the HORI Horipad Mini 4). To update it, replace the file with a newer version from the same project.
- Empty: only the mappings built into SDL are used.
- Only lines marked `platform:Windows` count, even on Linux: our file uses the Windows build of SDL inside Wine.
- File somewhere other than next to the DLL: give a Windows path with a drive letter, for example `Z:\userdata\gamecontrollerdb.txt` for a Linux folder. Save the file as UTF-8 (not "Unicode").
- Your controller is not in the file? The log gives its identifier (`guid=…` on the `sdl device` line), which lets you write a line for it. See [Troubleshooting → mixed-up buttons](TROUBLESHOOTING.md#mappings).

<a id="hid-driver"></a>
### 7. Controllers received as HID: HIDAPI or DirectInput — `[SDL3Devices]` (1.7.0-rc.1 candidate)

From the **1.7.0-rc.1** candidate on, when a controller arrives as raw data (Proton's raw HID mode, wired), our file writes it by itself at the end of `gameinput.ini`, with the driver SDL used:

```ini
[SDL3Devices]
0f0d:00ee=hidapi ; HORIPAD mini4
```

- For the game to receive that controller, use `Mode=SDL3`, or Hybrid with `Priority=SDL3,XInput` (see section 1): with the provided setting (`Priority=XInput,SDL3`), it is written but not presented to the game. The log says so with a `hybrid hint` line (1.7.1 candidate).

- Buttons in the wrong places with `hidapi`? Replace `hidapi` with `directinput`, save, restart the game. SDL then reads that controller through DirectInput and can use its DirectInput line of `gamecontrollerdb.txt`, if there is one. Put `hidapi` back to undo.
- Not for Xbox controllers: SDL's DirectInput driver refuses them, and the controller would disappear.
- A `directinput` line keeps the controller on DirectInput, even if HIDAPI could read it later (for example after changing a Proton setting): put `hidapi` back or delete the line in that case.
- With `directinput`, a PlayStation controller loses its rumble, gyroscope, battery and touchpad: only change the controller that has a problem.
- A line already there is **never** rewritten: your changes are kept. Delete a line to have the controller detected again.
- Controllers presented as an Xbox 360 controller (usual Proton setting, `driver=xinput`) are not written.
- `RegisterDevices=false` in `[SDL3]` stops the registration; existing lines still apply.
- The game folder must be writable; otherwise the log says `register failed` and nothing else changes.

<a id="keyboard-mouse"></a>
### 8. Keyboard and mouse — `[Input]` `Keyboard=` and `Mouse=` (1.8.0-rc.1 candidate)

Some games read the keyboard or mouse through GameInput. For them, the **1.8.0-rc.1** candidate can present a keyboard and a mouse. It is **off by default**: most games read the keyboard and mouse another way and do not need it.

```ini
[Input]
Keyboard=false
Mouse=false
```

- Set `Keyboard=true` and/or `Mouse=true` only if the keyboard or mouse do not respond in a game while the controller works with our file. Restart the game.
- Works with every mode (`XInput`, `SDL3`, `Hybrid`).
- Nothing is taken while the game is in the background; everything is released when you switch windows.
- If the log says `status=registered_by_game` or `replaced_by_game`, the game already reads the keyboard or mouse itself: set `false` again.
- The log never contains typed keys or mouse positions, only counts.

## The other settings: leave them alone

The `[Hybrid]` and `[SDL3]` sections (except `MappingsFile` and `RegisterDevices`), `[SDL3Devices]` (except each controller's driver) and the other `[Rumble]` keys (`Mode=Held`, `HoldLivenessMs`, `HoldCapMs`) are for **developer experiments**. `ShareSDL=false` forbids deliberately sharing an already-loaded SDL module; `true` attempts experimental sharing of that same already-loaded SDL module, under strict conditions, and is not a universal fix. Some options enable **experimental** features that can cut vibrations or change how controllers are presented to the game.

Don't change them unless the team explicitly asks you to. They are documented in the [technical reference](../../unified/README.md). `Adaptive` can change routing and is not enabled by default; `Held` is experimental and only applies to exclusive XInput. No standalone HID or Steam Input backend is included in the unified engine.

## The provided file, explained

Here is the content of the provided file (version 1.0.0). The comments starting with `;` are added here to explain it. The real file contains a few English comments of its own instead.

```ini
[Backend]
; How the controller is read (see above)
Mode=Hybrid
; Order of preference between the two methods
Priority=XInput,SDL3
; In Auto mode: try the second method if the first one fails to start
Fallback=true

; Advanced settings: don't change
[Hybrid]
ManualOwnership=false
Correlation=Observe
PairedOwner=Primary
PrimaryExclude=none
SecondaryInclude=none

; Experimental: don't change
[SDL3]
ShareSDL=false

[Logging]
; Log (see above)
Enabled=true
MaxFileMiB=64
HeartbeatMs=5000

[Rumble]
; Leave Pulse
Mode=Pulse
; Length of each vibration, in milliseconds (1 to 1000)
PulseMs=250
; The next two lines only apply to the experimental Held mode
HoldLivenessMs=300
HoldCapMs=30000
```

The candidates add `MappingsFile=gamecontrollerdb.txt` and `RegisterDevices=true` in `[SDL3]`, `FocusPolicy=Ignore`, `Joysticks=true`, and since 1.8 `Keyboard=false` and `Mouse=false` in `[Input]`, `[Wheel] InvertPedals=false`, and an `[SDL3Devices]` section at the end of the file (see sections 4 to 8).

Without a `gameinput.ini` file, our file uses `Mode=XInput` with logging enabled by default.

<a id="advanced-diagnostics"></a>
## Long sessions and advanced diagnostics (1.0.0)

For a targeted test, keep your controller settings and change only:

```ini
[Logging]
Enabled=true
MaxFileMiB=256
HeartbeatMs=1000
```

Check free disk space before launching the game: no old log is purged automatically. The final summary may be missing if the process is killed abruptly. Among other things, the log contains `runtime_info` (architecture, Wine flag, commit), `session_poll`, `session_topology`, `session_output`, `api_gap`, `correlation rejections` and `trace_health`. These counters measure neither controller-to-screen latency nor the vibration strength actually felt. A call to a partially supported API is not necessarily a failure of the game. The Wine flag doesn't identify the distribution or Proton.

Keep the raw log private and, if you like, use the [offline filtered report](SHARE_YOUR_RESULT.md). To return to the normal level, restore 64 and 5000. See the [technical details](../../unified/README.md#advanced-10-diagnostics-backward-compatible-extension-of-rc5).
