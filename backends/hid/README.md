# HID — research only / recherche uniquement

Research only. Version 1.4.0 development is paused while we investigate HID/XInput identity. The standalone metadata probe is joined by the graphical XInput-HID Correlation Tester 0.1. Both are read-only and do not provide vibration. The correlation tester inventories connected slots and HID identities, and offers a guided press/release capture with provisional matches and ambiguity rejection. See [HID_RESEARCH.md](HID_RESEARCH.md).

[English user guide](docs/USER_GUIDE.md) · [Guide utilisateur français](docs/GUIDE_UTILISATEUR.md) · [Compatibility and reporting / Compatibilité et rapports](docs/COMPATIBILITY.md)

GameInput2XInput is a partial Windows GameInput compatibility library backed by XInput. It is not the official Microsoft runtime or a complete GameInput implementation. The DLL is loaded by a Windows game, including games running under Wine/Proton.

## Binary downloads / Téléchargements des binaires

[Stable 1.1.0](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.1.0) · [All releases and development pre-releases](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases)

Successful x86/x64 builds on dev, gameinput2steaminput and gameinput2hid are published as commit-specific GitHub **pre-releases**, after their respective tests succeed. They do not replace the stable Latest release. Look for tags beginning with `v1.2.0-dev-`, `steaminput-exp-` or `hid-research-`. Every release targets its exact source commit and includes source, SHA-256 checksums and documentation. No executable is committed to source history. Development packages contain the DLL and tools; separate tools-only archives are provided for testing the stable DLL too. Steam Input packages contain the experimental DLL; HID research packages contain the metadata probe and graphical correlation tester. SDL3 is not yet implemented and has no binary release.

Les préversions sont téléchargeables depuis Releases sans passer par les artefacts temporaires d'Actions. Choisir x86 ou x64 selon l'exécutable testé. Les préversions restent expérimentales : succès CI ne signifie pas validation physique. Les anciens artefacts Actions restent des références historiques. Une préversion est publiée après la réussite des deux architectures ; un échec ne remplace pas une version précédente.

## Choose a branch / Choisir une branche

| Branch | Status and purpose / Statut et objectif | Artifact / Archive |
|---|---|---|
| [master](https://github.com/sebastiencoudrain-max/gameinput2xinput/tree/master) | Upstream 1.0.4 reference; no 1.1.0 merge / Référence amont | [Upstream 1.0.4](https://github.com/andrew-ld/gameinput2xinput/releases/tag/1.0.4) |
| [dev](https://github.com/sebastiencoudrain-max/gameinput2xinput/tree/dev) | 1.1.0 candidate, classic two-motor XInput; CI green, physical validation pending / Vibrations classiques, recette physique restante | [x86 and x64](https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49281197029) |
| [gameinput2steaminput](https://github.com/sebastiencoudrain-max/gameinput2xinput/tree/gameinput2steaminput) | Opt-in four-channel rumble via an initialized Steam Input interface; experimental / Vibrations avancées facultatives | [Experimental x86 and x64](https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49281629388) |
| [gameinput2hid](https://github.com/sebastiencoudrain-max/gameinput2xinput/tree/gameinput2hid) | Standalone HID metadata and guided XInput correlation tools / Diagnostic HID et rapprochement XInput sans écriture | [HID probe x86 and x64](https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49281564151) |
| [gameinput2sdl3](https://github.com/sebastiencoudrain-max/gameinput2xinput/tree/gameinput2sdl3) | Reserved research branch; SDL3 backend not implemented / Backend SDL3 non implémenté | None / Aucun binaire SDL3 |

The links above identify verified historical CI runs, not necessarily the newest builds. Artifacts may expire and require GitHub sign-in. Check the branch and commit before downloading. Automated tests are not physical game tests.

Les liens pointent vers des compilations vérifiées, pas nécessairement les dernières. Les archives peuvent expirer et nécessiter une connexion GitHub. Vérifier la branche et le commit avant téléchargement. Aucun résultat CI ne garantit à lui seul la compatibilité avec un jeu ou une manette.

## Quick installation / Installation rapide

Select the architecture of the **game executable**, not the host OS. Back up the existing DLL. Extract the matching package, verify its checksum when provided, and place only `gameinput.dll` next to the executable that loads GameInput. For upstream archives, rename `gameinput2xinput.dll` to `gameinput.dll`. Preserve the existing Wine DLL overrides; add `gameinput=n,b` without removing DXVK/VKD3D overrides. Follow the detailed guide for Batocera and rollback.

Choisir l'architecture de l'exécutable du jeu, sauvegarder la DLL existante, extraire l'archive et vérifier son empreinte si disponible. Copier uniquement `gameinput.dll` auprès de l'exécutable concerné. Ne jamais écraser les autres overrides Wine.

## License / Licence

[GPL-3.0](LICENSE). Upstream: [andrew-ld/gameinput2xinput](https://github.com/andrew-ld/gameinput2xinput). Branch-specific third-party notices and source references are included where available.
