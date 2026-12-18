# GameInput — unified compatibility project

**Community compatibility project, not the Microsoft GameInput runtime.** / Projet communautaire de compatibilité, non affilié à Microsoft.

**GameInput unified 0.1.1-rc.1 — maintenance candidate; stable 0.1.0 remains Latest.** The stable acceptance is scoped to RENNSPORT on Batocera 44 / Proton. The candidate must pass its own CI and physical regression checks. / La stable reste la version recommandée.

The unified game-local DLL implements a partial GameInput v0/v1 compatibility layer for Windows games, including selected Wine/Proton runners. It supports XInput, SDL3, automatic startup selection and conservative Hybrid; adaptive handoff is opt-in research. It is not Microsoft's runtime and does not claim full API conformance.

## Which build should I use? / Quelle version choisir ?

| Build | Status | Where to get it |
|---|---|---|
| GameInput2XInput stable (1.5.0 on 2026-12-17) | Stable, dedicated XInput branch; scoped RENNSPORT acceptance | [Standalone stable](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/v1.5.0) |
| GameInput2XInput 1.6.0 RC1 | Independent XInput candidate | [Pre-release](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/v1.6.0-rc1) |
| GameInput2SDL3 POC 0.7.0 | Independent SDL3 experiment | [Pre-release](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/sdl3-poc-0.7.0) |
| GameInput unified 0.1.0 | First stable unified release, scoped RC5 acceptance | [Unified stable](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/gameinput-unified-0.1.0) — choose actual EXE architecture |
| GameInput unified 0.1.1-rc.1 | Maintenance candidate, not physically accepted | CI artifacts for the exact revision after successful gates |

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
