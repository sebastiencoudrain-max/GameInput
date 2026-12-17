# GameInput2XInput 1.6.0 RC1 — candidate

This branch is a release candidate derived from accepted 1.5.0; production Latest remains 1.5.0. See [candidate notes](RELEASE_NOTES.md). No physical acceptance for 1.6 is implied.

Version 1.5.0 is promoted from the RC1 accepted by the maintainer on 16 December 2026 for RENNSPORT under Batocera 44 / Proton. The tested game-local profile is `MultiPad=1`, `Hotplug.Enabled=0`: three USB/Bluetooth controllers responded individually, reconnections, vibrations and repeated start/exit passed. The default single-controller mode remains unchanged. This is a partial XInput-backed GameInput compatibility library; other games, true multiplayer, autonomous mode and full v1 conformance are not established by that physical test. See [release notes](RELEASE_NOTES.md) and [compatibility register](docs/COMPATIBILITY.md).

Version 1.3.0 accepted by the maintainer on 14 December 2026 after RENNSPORT physical tests: Xbox One controllers, two arcade controllers and Oniverse Walli XHD-9017 detected and usable; reconnection and controller replacement worked. One active controller in-game; simultaneous multiplayer remains untested. The stable 1.3.0 runtime was unchanged from its tested RC1; the 1.5 development engine differs. Legacy mode remains default; opt-in multi mode exposes up to four XInput slots, and optional autonomous hotplug pins the module until exit. Local INI, rotating logs and graphical diagnostics are included. See [compatibility register](docs/COMPATIBILITY.md), [validation](VALIDATION.md) and [release notes](RELEASE_NOTES.md).

[English user guide](docs/USER_GUIDE.md) · [Guide utilisateur français](docs/GUIDE_UTILISATEUR.md) · [Compatibility and reporting / Compatibilité et rapports](docs/COMPATIBILITY.md)

GameInput2XInput is a partial Windows GameInput compatibility library backed by XInput. It is not the official Microsoft runtime or a complete GameInput implementation. The DLL is loaded by a Windows game, including games running under Wine/Proton.

## Build prerequisites (1.5)

Visual Studio 2022 C++ desktop workload, Windows SDK and NuGet CLI. Run in Developer PowerShell:

```powershell
$env:GAMEINPUT_SDK_INCLUDE = & ./scripts/prepare-gameinput-sdk.ps1 -Destination "$env:TEMP/gameinput-sdk-4.1.324"
msbuild gameinput2xinput.vcxproj /m /p:Configuration=Release /p:Platform=x64
msbuild gameinput2xinput.vcxproj /m /p:Configuration=Release /p:Platform=Win32
```

The pinned Microsoft.GameInput 4.1.324 package supplies the archived v0/v1 headers at build time; its runtime, libraries and redistributable are not linked or packaged. See [v0/v1 support and limitations](docs/GAMEINPUT_V1.md).

## Controller diagnostic / Diagnostic des manettes

See [GAMEINPUT_TEST.md](docs/GAMEINPUT_TEST.md) for the standalone x86/x64 utility: list XInput and GameInput devices, watch inputs, traverse the unfiltered reading stream, export CSV and request bounded individual rumble pulses. It also supports testing the stable 1.1.0 project DLL. For the multidevice prototype, set `GAMEINPUT2XINPUT_MULTIPAD=1` before launch. See [MULTIDEVICE_ARCHITECTURE.md](docs/MULTIDEVICE_ARCHITECTURE.md) for limitations and testing.

## Binary downloads / Téléchargements des binaires

[Latest stable](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/latest) · [Previous stable 1.3.0](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.3.0) · [All releases and development pre-releases](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases)

[RC1](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.2.0-rc1) is published from the exact tested commit b29b6db; its maintenance branch is `release/1.2.0`. Previous stable 1.3.0 is retained for rollback; master is now the stable 1.5.0 line. Dedicated development continues on `dev-1.5.0`, `gameinput2sdl3`, and integration branch `Gameinput`; 1.4.0 is not a stable release. Previous development and experimental builds remain available as commit-specific pre-releases. See [development notes](RELEASE_NOTES.md). They do not replace the stable Latest release. Look for `v1.3.0-rc1` (when published), `v1.2.0-rc1` or tags beginning with `v1.5.0-dev-`, `v1.3.0-dev-`, `v1.2.0-dev-`, `steaminput-exp-` or `hid-research-`. Every release targets its exact source commit and includes source, SHA-256 checksums and documentation. No executable is committed to source history. Development packages contain the DLL and tools; separate tools-only archives are provided for testing the stable DLL too. Steam Input packages contain the experimental DLL; HID packages contain the standalone metadata and correlation testers. SDL3 POC 0.7.0 is a separate experimental [prerelease](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/sdl3-poc-0.7.0). It is not part of this stable XInput DLL.

Les préversions sont téléchargeables depuis Releases sans passer par les artefacts temporaires d'Actions. Choisir x86 ou x64 selon l'exécutable testé. Les préversions restent expérimentales : succès CI ne signifie pas validation physique. Les anciens artefacts Actions restent des références historiques. Une préversion est publiée après la réussite des deux architectures ; un échec ne remplace pas une version précédente.

## Choose a branch / Choisir une branche

| Branch | Status and purpose / Statut et objectif | Artifact / Archive |
|---|---|---|
| [master](https://github.com/sebastiencoudrain-max/gameinput2xinput/tree/master) | Stable 1.5.0 / Version stable 1.5.0 | [Releases](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases) · [Verified 1.1.0 build](https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49282925923) |
| [original](https://github.com/sebastiencoudrain-max/gameinput2xinput/tree/original) | Archived previous master (upstream 1.0.4 code) / Référence historique | [Upstream 1.0.4](https://github.com/andrew-ld/gameinput2xinput/releases/tag/1.0.4) |
| [release/1.2.0](https://github.com/sebastiencoudrain-max/gameinput2xinput/tree/release/1.2.0) | 1.2.0-RC1 maintenance / Stabilisation | [RC1](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.2.0-rc1) |
| [release/1.3.0](https://github.com/sebastiencoudrain-max/gameinput2xinput/tree/release/1.3.0) | 1.3.0 maintenance / Stabilisation | [Releases](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases) |
| [dev](https://github.com/sebastiencoudrain-max/gameinput2xinput/tree/dev) | Development paused before 1.4.0 | [Pre-releases](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases) |
| [gameinput2steaminput](https://github.com/sebastiencoudrain-max/gameinput2xinput/tree/gameinput2steaminput) | Opt-in four-channel rumble via an initialized Steam Input interface; experimental / Vibrations avancées facultatives | [Experimental x86 and x64](https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49281629388) |
| [gameinput2hid](https://github.com/sebastiencoudrain-max/gameinput2xinput/tree/gameinput2hid) | Metadata-only standalone HID probe, not a vibration driver / Diagnostic HID sans écriture | [HID probe x86 and x64](https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49281564151) |
| [gameinput2sdl3](https://github.com/sebastiencoudrain-max/gameinput2xinput/tree/gameinput2sdl3) | Experimental SDL3 backend, separate from stable | [POC 0.7.0](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/sdl3-poc-0.7.0) |

The links above identify verified historical CI runs, not necessarily the newest builds. Artifacts may expire and require GitHub sign-in. Check the branch and commit before downloading. Automated tests are not physical game tests.

Les liens pointent vers des compilations vérifiées, pas nécessairement les dernières. Les archives peuvent expirer et nécessiter une connexion GitHub. Vérifier la branche et le commit avant téléchargement. Aucun résultat CI ne garantit à lui seul la compatibilité avec un jeu ou une manette.

## Linux installation / Installation Linux

[English — seven Linux targets](docs/LINUX_INSTALLATION.md) · [Français — sept environnements Linux](docs/INSTALLATION_LINUX_FR.md). Batocera 44 has documented RENNSPORT acceptance; SteamOS, Bazzite, Nobara, Mint/Ubuntu, CachyOS and ChimeraOS are proposed test targets. Follow the local DLL procedure; no system-wide installation.

## Quick installation / Installation rapide

Select the architecture of the **game executable**, not the host OS. Back up the existing DLL. Extract the matching package, verify its checksum when provided, and place only `gameinput.dll` next to the executable that loads GameInput. The official release already contains `gameinput.dll`; no renaming is needed. The intermediate developer build is named differently (see build documentation). Preserve the existing Wine DLL overrides; add `gameinput=n,b` without removing DXVK/VKD3D overrides. Follow the [beginner Linux installation guide](docs/LINUX_INSTALLATION.md) for copy-and-paste commands, backup and rollback.

Choisir l'architecture de l'exécutable du jeu, sauvegarder la DLL existante, extraire l'archive et vérifier son empreinte si disponible. Copier uniquement `gameinput.dll` auprès de l'exécutable concerné, sans la renommer. Voir le [tutoriel débutant](docs/INSTALLATION_LINUX_FR.md). Ne jamais écraser les autres overrides Wine.

## License / Licence

[GPL-3.0](LICENSE). Upstream: [andrew-ld/gameinput2xinput](https://github.com/andrew-ld/gameinput2xinput). Branch-specific third-party notices and source references are included where available.

### Stabilization and input latency

See [AUDIT_1.2.0.md](docs/AUDIT_1.2.0.md) for static review findings and [INPUT_LATENCY.md](docs/INPUT_LATENCY.md) for synthetic CI timing and real API measurements. Physical input-to-display lag requires controlled hardware testing.

### Graphical test center / Centre de test graphique

Double-click `gameinput_test_center.exe` in the development tools archives. See [GAMEINPUT_TEST_CENTER.md](docs/GAMEINPUT_TEST_CENTER.md) for native live controller visualization, selection, vibration and latency. CLI remains available for automated tests and CSV.

### Pre-RC review

See [PRE_RC_REVIEW.md](docs/PRE_RC_REVIEW.md). The Test Center now uses an Xbox Series-inspired original vector panel; `docs/controller-preview.png` is included in compiled archives. The stable DLL remains independent of GDI+.

[Branch and release policy / Organisation des branches](docs/BRANCHING.md)

The graphical Test Center includes automatic XInput status cards, GameInput live subscription and reconnect counts, a bounded connection journal and optional autonomous mode. See [GAMEINPUT_TEST_CENTER.md](docs/GAMEINPUT_TEST_CENTER.md).

Performance: [HOTPLUG_PERFORMANCE.md](docs/HOTPLUG_PERFORMANCE.md) compares previous CI timing reports. The new hotplug_benchmark.exe measures all three modes in one process, including idle CPU and foreground/worker polling counts. No physical latency claims.

### Per-game configuration / Configuration par jeu

Copy only the DLL and optionally its INI/checksum beside the game EXE. The Test Center Configuration page edits the adjacent INI without loading the game. Environment overrides win. Autonomous hotplug pins the DLL until game exit. See [configuration details](docs/CONFIGURATION_ROADMAP.md) and [candidate audit](docs/AUDIT_1.3.0.md).
