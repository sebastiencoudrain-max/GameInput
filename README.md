# 1.1.0 — release candidate / version candidate

The latest runtime candidate prior to this documentation update is commit 378a347, CI validated on both architectures. Physical validation remains pending. See [VALIDATION.md](VALIDATION.md), [CHANGELOG.md](CHANGELOG.md), [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

[English user guide](docs/USER_GUIDE.md) · [Guide utilisateur français](docs/GUIDE_UTILISATEUR.md) · [Compatibility and reporting / Compatibilité et rapports](docs/COMPATIBILITY.md)

GameInput2XInput is a partial Windows GameInput compatibility library backed by XInput. It is not the official Microsoft runtime or a complete GameInput implementation. The DLL is loaded by a Windows game, including games running under Wine/Proton.

## Choose a branch / Choisir une branche

| Branch | Status and purpose / Statut et objectif | Artifact / Archive |
|---|---|---|
| [master](https://github.com/sebastiencoudrain-max/gameinput2xinput/tree/master) | Upstream 1.0.4 reference; no 1.1.0 merge / Référence amont | [Upstream 1.0.4](https://github.com/andrew-ld/gameinput2xinput/releases/tag/1.0.4) |
| [dev](https://github.com/sebastiencoudrain-max/gameinput2xinput/tree/dev) | 1.1.0 candidate, classic two-motor XInput; CI green, physical validation pending / Vibrations classiques, recette physique restante | [x86 and x64](https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49281197029) |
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
