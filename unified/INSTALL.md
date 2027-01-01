# GameInput unified — installation / guide d'installation

**Guide joueur détaillé en français : [installation par système](../docs/installer/README.md) (dans le dépôt), [dépannage](../docs/DEPANNAGE.md), [retours](../docs/SIGNALER_UN_RESULTAT.md).** The links are repository-relative; when reading the release ZIP, see the [online guides](https://github.com/sebastiencoudrain-max/GameInput/tree/main/docs/installer).

## Choose the correct archive / Choisir l'archive

- `gameinput-unified-<version>-x64.zip` for a 64-bit **game executable**, `gameinput-unified-<version>-x86.zip` for a 32-bit executable (stable 1.7.1 recommended; candidate 1.8.0-rc.1). The OS or launcher architecture does not determine the correct DLL.
- Back up any existing game-local `gameinput.dll`, `gameinput.ini` and launch settings before replacing them. Do not overwrite or remove a game's own `SDL3.dll`; leave it in place and use `Mode=XInput` instead. Do not install to Windows System32/SysWOW64 or modify Wine's system DLLs. Close the game before changing files.
- Extract `gameinput.dll`, `SDL3.dll` (pinned matching architecture, needed for SDL3/Hybrid), `gameinput.ini` and, from 1.6, `gamecontrollerdb.txt` next to the executable that actually loads GameInput. For an Unreal Engine game this may be the shipping executable under `Binaries/Win64`, not the root launcher. Keep the filenames. The unified archive already contains **`gameinput.dll`**; no renaming is needed. If using the separate legacy GameInput2XInput package containing `gameinput2xinput.dll`, rename that legacy DLL to `gameinput.dll` instead. Do not combine the two replacement DLLs.

Example:

```text
Game/Binaries/Win64/
  Game-Win64-Shipping.exe
  gameinput.dll
  SDL3.dll
  gameinput.ini
  gamecontrollerdb.txt   (1.6 and later)
```

## Installation with Wine / Proton (essential)

**Copy `gameinput.dll` beside the actual game EXE, then explicitly tell Wine/Proton to prefer the native (game-local Windows) DLL over its builtin GameInput.** Copying alone does not ensure the replacement is loaded.

### Steam (Proton)

Open the game's **Properties → General → Launch Options** and enter:

```sh
WINEDLLOVERRIDES="gameinput=n,b" %command%
```

`n,b` means native first, builtin fallback. Keep `%command%` in Steam's launch options. When other DLL overrides are required, merge them into the same environment variable rather than replacing them unintentionally; for example `WINEDLLOVERRIDES="dinput8=n,b;gameinput=n,b" %command%` if the game genuinely needs both.

### Wine without Steam

Run in the existing game prefix and runner, for example from the game EXE directory:

```sh
WINEDLLOVERRIDES="gameinput=n,b" wine ./Game.exe
```

Do **not** use `%command%` in an ordinary shell. If using a launcher (Lutris, Heroic, UMU, etc.), set environment variable `WINEDLLOVERRIDES` to `gameinput=n,b` in that game's existing configuration (merge any existing overrides).

### Batocera / Proton / UMU

Use the existing Windows-game runner/prefix. Configure the per-game environment so `WINEDLLOVERRIDES=gameinput=n,b` is passed to Wine/Proton. If the game's existing launch script is a shell script, place the following line before the existing runner invocation:

```sh
export WINEDLLOVERRIDES="gameinput=n,b"
```

Merge any required existing overrides; do not replace the runner or prefix and do not install the shim system-wide. Launcher integration varies by Batocera/runner version. Preserve the normal Bluetooth Priority configuration when comparing tests.

### Windows native

Copy the appropriate files beside the correct EXE (see the SDL3 exception above). The Wine environment variable is not used on native Windows. Whether a game loads a game-local DLL depends on its loader policy. Do not change global DLL search/security settings or bypass a game's anti-cheat. If the file is not selected by the normal loader, use a supported loading mechanism or report the incompatibility. Physical native Windows acceptance remains separate from the automated Windows fixtures.

## Configuration and verification

Use the supplied `gameinput.ini`: Hybrid, XInput first, correlation observation only, Pulse rumble, the community `gamecontrollerdb.txt` (1.6+) and, from 1.7, `RegisterDevices=true`: in SDL3/Hybrid the DLL appends controllers SDL receives as HID to `[SDL3Devices]` of this INI (the game folder must be writable; existing lines are never rewritten). A controller only SDL3 sees (Proton raw HID mode) reaches the game with `Mode=SDL3` or with Hybrid and `Priority=SDL3,XInput`, not with the shipped `Priority=XInput,SDL3` (1.7.1 logs a `hybrid hint` line in that case; 1.7.2 can also log a mixed-inventory hint with uncertain identity, not proof of duplicate or missing pads). To compare a particular provider, set `Mode=XInput`, `Mode=SDL3`, `Mode=Auto` or `Mode=Hybrid` and restart the game. Follow [README.md](README.md) for all settings; avoid enabling adaptive ownership or Held by default.

Launch and close the game. With `[Logging] Enabled=true` (default), a new file `gameinput-unified-<PID>-<start tick>.log` appears in the DLL directory **if the DLL's factory ran and the directory is writable**. Check `GameInput unified <version> requested=...` (for example `1.8.0-rc.1`), `runtime_info` (architecture, Wine indication and exact build), and `backend selected=...`. Missing or old logs do not prove a specific cause: verify the actual executable directory and x86/x64, that the game uses GameInput, the override and write access. `n,b` can fall back to builtin if the local DLL cannot load. If needed, use the existing runner's DLL-load diagnostics (`WINEDEBUG=+loaddll` temporarily, locally) and stop verbose tracing afterwards. Never copy a log from an earlier session as proof of the new one.

## Collect diagnostics / Collecter les journaux

For a long test, edit **only the logging options** in the game's local INI:

```ini
[Logging]
Enabled=true
MaxFileMiB=256
HeartbeatMs=1000
```

Defaults remain 64 MiB per process and a 5000 ms reporting interval. All journals are retained without automatic rotation or deletion; check available disk space. `MaxFileMiB` accepts 16–1024, `HeartbeatMs` 1000–60000; malformed values fall back to defaults. A cap or I/O error can limit later diagnostics. The final report is only guaranteed on explicit shutdown — abrupt game/process exit may leave an incomplete journal. Timing metrics measure backend polling, not end-to-end controller latency or felt vibration.

Keep the original journal privately, together with the game, exact runtime/runner versions, controller models, actual EXE architecture, INI, observed issue and whether it is reproducible. Do not publish raw logs. Optional offline report utility (no network):

```powershell
.\unified-log-report.exe "gameinput-unified-1234-56789.log" testimony batocera > compatibility-report.txt
```

For Wine, use the existing runner to execute the utility or run its portable source build on Linux. `testimony` is a user observation; `fixture` is a synthetic test; `reproduction` is an independently reproduced result. The tool will only include named, bounded fields; it will not infer that a game worked, that rumble felt correct, or that Wine is specifically Proton. Review the report before sharing. Explicit test outcomes and environment context should accompany it separately. The Test Center log viewer lists up to 64 newest unified sessions plus legacy logs; older files remain on disk.

## Rollback

Close the game, remove only the files you installed and restore every saved game-local file (never remove a game's own SDL3.dll), remove only our `gameinput=n,b` override if no longer needed, and keep the logs. The recommended stable 1.7.1 and the earlier stables 1.0.0 and 0.1.0 remain available as rollbacks from the [release history](https://github.com/sebastiencoudrain-max/GameInput/releases). See the [French physical acceptance checklist](TEST_FR.md).
