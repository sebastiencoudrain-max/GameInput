# GameInput — unified compatibility project

**Community compatibility project, not the Microsoft GameInput runtime.** / Projet communautaire de compatibilité, non affilié à Microsoft.

**GameInput unified 1.0.0 — evidence-driven unified runtime.** The 1.0 branch incorporates the maintenance hardening and planned 0.2 diagnostics, with advanced session logs and an explicit Wine/Proton installation guide. Prior physical acceptance applies to 0.1.0 on RENNSPORT/Batocera 44 only; 1.0.0 requires its own CI and community hardware reports.

The unified game-local DLL implements a partial GameInput v0/v1 compatibility layer for Windows games, including selected Wine/Proton runners. It supports XInput, SDL3, automatic startup selection and conservative Hybrid; adaptive handoff is opt-in research. It is not Microsoft's runtime and does not claim full API conformance.

## Installation with Wine / Proton — important

Copy the unified archive's `gameinput.dll`, matching `SDL3.dll`, and `gameinput.ini` beside the **actual game executable**, not necessarily its launcher. In Steam, open the game's Properties → General → Launch Options and specify:

```sh
WINEDLLOVERRIDES="gameinput=n,b" %command%
```

For Wine without Steam, use `WINEDLLOVERRIDES="gameinput=n,b" wine ./Game.exe` in the existing prefix. For Batocera/UMU, set the same environment variable in the per-game runner. The unified DLL already has the correct name; rename `gameinput2xinput.dll` only if using that independent legacy distribution. Merge existing overrides rather than removing them. **[Complete installation and troubleshooting guide](unified/INSTALL.md)** (Windows, Proton, Batocera, diagnostics and rollback).

## Which build should I use? / Quelle version choisir ?

| Build | Status | Where to get it |
|---|---|---|
| GameInput2XInput stable (1.5.0 on 2026-12-17) | Stable, dedicated XInput branch; scoped RENNSPORT acceptance | [Standalone stable](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/v1.5.0) |
| GameInput2XInput 1.6.0 RC1 | Independent XInput candidate | [Pre-release](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/v1.6.0-rc1) |
| GameInput2SDL3 POC 0.7.0 | Independent SDL3 experiment | [Pre-release](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/sdl3-poc-0.7.0) |
| GameInput unified 0.1.0 | First stable unified release, scoped RC5 acceptance | [Unified stable](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/gameinput-unified-0.1.0) — choose actual EXE architecture |
| GameInput unified 1.0.0 | Current major release source; scoped compatibility, independent acceptance | [Releases and verified archives](https://github.com/sebastiencoudrain-max/GameInput/releases) |

Do not mix DLLs and INIs from different engines or install in a system directory. For stable XInput installation, use the [stable branch README](https://github.com/sebastiencoudrain-max/GameInput/tree/master). For this unified release, follow the instructions below.

## Documentation / Quel document lire ?

| Goal / Objectif | Document |
|---|---|
| Install and configure the unified runtime | [Unified runtime guide](unified/README.md) |
| Test on Batocera/Wine/Proton and report results | [Recette physique FR (document courant)](unified/TEST_FR.md) |
| Submit a community compatibility report / Déposer un retour | [Community compatibility](docs/compatibility/COMMUNITY_COMPATIBILITY.md) |
| Check compatibility and diagnostic tools | [Documentation index](docs/README.md) |
| Understand architecture, integration and source pins | [Integration plan](INTEGRATION.md) · [Branch policy](docs/BRANCHING.md) · [Source manifest](UPSTREAM_SOURCES.json) |
| Read changes and reviews | [Changelog](CHANGELOG.md) · [Technical review](reviews/claude-response.md) · [Documentation review](reviews/claude-revu.md) |

The relocated [XInput integration baseline](backends/xinput/integration/README.md) and exact imported [SDL3 subtree](backends/sdl3/README.md) remain independently built. CI and virtual gamepad tests do not establish physical acceptance, simultaneous multiplayer, or compatibility with every game. The standalone stable and specialized releases remain independently available.

[GPL-3.0](LICENSE) · Upstream: [andrew-ld/gameinput2xinput](https://github.com/andrew-ld/gameinput2xinput) · [Third-party notices](THIRD_PARTY_NOTICES.md)

## Repository layout

- [unified/](unified/README.md) — principal runtime.
- [backends/](backends/README.md) — standalone snapshots and integration baseline.
- [tools/](tools/README.md) — diagnostics.
- [docs/](docs/README.md) — installation, compatibility and development.
- [reviews/](reviews/README.md) — public technical discussions.
- [tests/](tests/README.md) — active automated tests.

`main` is the active source of truth; `Gameinput` and `migration/monorepo` are preserved checkpoints. The historical branches and releases remain unchanged; the migration itself is not a new binary release. To build a previously released tag, use its own repository tree and instructions. This is a community compatibility project, not the Microsoft GameInput runtime.
