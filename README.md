# GameInput2XInput 1.1.0 — stable release / version stable

Version 1.1.0 was accepted for stable release by the maintainer on 14 December 2026. Its runtime code passed x86/x64 CI. Controlled physical game/controller testing continues after release; compatibility entries are confirmed individually, not assumed. See [VALIDATION.md](VALIDATION.md), [CHANGELOG.md](CHANGELOG.md), [ROADMAP.md](ROADMAP.md), [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

[English user guide](docs/USER_GUIDE.md) · [Guide utilisateur français](docs/GUIDE_UTILISATEUR.md) · [Compatibility and reporting / Compatibilité et rapports](docs/COMPATIBILITY.md)

GameInput2XInput is a partial Windows GameInput compatibility library backed by XInput. It is not the official Microsoft runtime or a complete GameInput implementation. The DLL is loaded by a Windows game, including games running under Wine/Proton.

## Downloads / Téléchargements

- [Stable 1.1.0](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.1.0) — recommended stable DLL.
- [1.2.0-RC1](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.2.0-rc1) — validated CI, physical acceptance pending.
- [Development and experimental pre-releases](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases) — look for tags starting with `v1.3.0-dev-` (DLL and standalone diagnostic/latency tools), `steaminput-exp-` (experimental DLL) and `hid-research-` (standalone read-only HID probe).
- Each pre-release is generated from its exact tested commit after successful x86 and x64 jobs. Pre-releases do not replace the stable Latest release. Verify the SHA-256 checksums and read the matching documentation.

Les binaires de développement et les outils sont publiés dans Releases en tant que préversions, indépendamment de la version stable. Les tests physiques restent à valider. Aucun binaire SDL3 n'est disponible à ce stade.

## Choose a branch / Choisir une branche

| Branch | Status and purpose / Statut et objectif | Artifact / Archive |
|---|---|---|
| [master](https://github.com/sebastiencoudrain-max/gameinput2xinput/tree/master) | Stable 1.1.0, classic XInput / Version stable 1.1.0 | [Releases](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases) · [Verified 1.1.0 build](https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49282925923) |
| [original](https://github.com/sebastiencoudrain-max/gameinput2xinput/tree/original) | Archived previous master (upstream 1.0.4 code) / Référence historique | [Upstream 1.0.4](https://github.com/andrew-ld/gameinput2xinput/releases/tag/1.0.4) |
| [release/1.2.0](https://github.com/sebastiencoudrain-max/gameinput2xinput/tree/release/1.2.0) | 1.2.0-RC1 maintenance / Stabilisation | [RC1](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.2.0-rc1) |
| [dev](https://github.com/sebastiencoudrain-max/gameinput2xinput/tree/dev) | 1.3.0-dev / Connexion à chaud | [Pre-releases](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases) |
| [gameinput2steaminput](https://github.com/sebastiencoudrain-max/gameinput2xinput/tree/gameinput2steaminput) | Opt-in four-channel rumble via an initialized Steam Input interface; experimental / Vibrations avancées facultatives | [Experimental x86 and x64](https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49281629388) |
| [gameinput2hid](https://github.com/sebastiencoudrain-max/gameinput2xinput/tree/gameinput2hid) | Metadata-only standalone HID probe, not a vibration driver / Diagnostic HID sans écriture | [HID probe x86 and x64](https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49281564151) |
| [gameinput2sdl3](https://github.com/sebastiencoudrain-max/gameinput2xinput/tree/gameinput2sdl3) | Reserved research branch; SDL3 backend not implemented / Backend SDL3 non implémenté | None / Aucun binaire SDL3 |

The links above identify verified historical CI runs, not necessarily the newest builds. Artifacts may expire and require GitHub sign-in. Check the branch and commit before downloading. Automated tests are not physical game tests.

Les liens pointent vers des compilations vérifiées, pas nécessairement les dernières. Les archives peuvent expirer et nécessiter une connexion GitHub. Vérifier la branche et le commit avant téléchargement. Aucun résultat CI ne garantit à lui seul la compatibilité avec un jeu ou une manette.

## Quick installation / Installation rapide

Select the architecture of the **game executable**, not the host OS. Back up the existing DLL. Extract the matching package, verify its checksum when provided, and place only `gameinput.dll` next to the executable that loads GameInput. For upstream archives, rename `gameinput2xinput.dll` to `gameinput.dll`. Preserve the existing Wine DLL overrides; add `gameinput=n,b` without removing DXVK/VKD3D overrides. Follow the detailed guide for Batocera and rollback.

Choisir l'architecture de l'exécutable du jeu, sauvegarder la DLL existante, extraire l'archive et vérifier son empreinte si disponible. Copier uniquement `gameinput.dll` auprès de l'exécutable concerné. Ne jamais écraser les autres overrides Wine.

## License / Licence

[GPL-3.0](LICENSE). Upstream: [andrew-ld/gameinput2xinput](https://github.com/andrew-ld/gameinput2xinput). Branch-specific third-party notices and source references are included where available.

[Branch and release policy / Organisation des branches](docs/BRANCHING.md)

**Release retention / Conservation des versions :** toutes les versions stables, la dernière RC de chaque version, la dernière préversion de développement et la dernière de chaque branche expérimentale. Les anciennes archives sont retirées après publication complète de leur remplaçante ; les tags et l'historique Git sont conservés. Voir [la politique](docs/BRANCHING.md#release-retention-14-december-2026).
