# Gameinput — integration branch / branche d'intégration

**GameInput unified 0.1.0-rc.3 — release candidate, physical acceptance pending.** This is the multi-backend laboratory, not the stable XInput distribution. / Candidate de recette, pas une version stable.

The unified game-local DLL implements a partial GameInput v0/v1 compatibility layer for Windows games, including selected Wine/Proton runners. It supports XInput, SDL3, automatic startup selection and conservative Hybrid; adaptive handoff is opt-in research. It is not Microsoft's runtime and does not claim full API conformance.

## Which build should I use? / Quelle version choisir ?

| Build | Status | Where to get it |
|---|---|---|
| GameInput2XInput stable (1.5.0 on 2026-12-17) | Stable, dedicated XInput branch; scoped RENNSPORT acceptance | [Latest stable](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/latest) |
| GameInput2XInput 1.6.0 RC1 | Independent XInput candidate | [Pre-release](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.6.0-rc1) |
| GameInput2SDL3 POC 0.7.0 | Independent SDL3 experiment | [Pre-release](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/sdl3-poc-0.7.0) |
| GameInput unified | Integration candidate, not a published stable release | [Gameinput Actions](https://github.com/sebastiencoudrain-max/gameinput2xinput/actions?query=branch%3AGameinput) — choose a successful unified runtime run and actual EXE architecture |

Do not mix DLLs and INIs from different engines or install in a system directory. For stable XInput installation, use the [stable branch README](https://github.com/sebastiencoudrain-max/gameinput2xinput/tree/master). For this unified candidate, follow the instructions below.

## Documentation / Quel document lire ?

| Goal / Objectif | Document |
|---|---|
| Install and configure the unified candidate | [Unified runtime guide](unified/README.md) |
| Test on Batocera/Wine/Proton and report results | [Recette physique FR (document courant)](unified/TEST_FR.md) |
| Check compatibility and diagnostic tools | [Documentation index](docs/README.md) |
| Understand architecture, integration and source pins | [Integration plan](INTEGRATION.md) · [Branch policy](docs/BRANCHING.md) · [Source manifest](UPSTREAM_SOURCES.json) |
| Read changes and reviews | [Changelog](CHANGELOG.md) · [Technical review](claude-response.md) · [Documentation review](claude-revu.md) |

The root XInput development baseline and exact imported [SDL3 subtree](backends/sdl3/README.md) remain independently built. CI and virtual gamepad tests do not establish physical acceptance, simultaneous multiplayer, or compatibility with every game. No changes to stable or specialized releases are implied.

[GPL-3.0](LICENSE) · Upstream: [andrew-ld/gameinput2xinput](https://github.com/andrew-ld/gameinput2xinput) · [Third-party notices](THIRD_PARTY_NOTICES.md)
