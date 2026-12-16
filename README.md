# Gameinput — integration branch

**GameInput unified 0.1.0-beta.4:** experimental common DLL with simultaneous hybrid inventory, conservative ownership, automatic startup selection or explicit XInput/SDL3 in [unified/](unified/README.md). Independent XInput dev and SDL3 POC 0.7 builds remain unchanged. Both engines have independent RENNSPORT acceptance in scoped profiles. No production release is published here. See [integration plan and source pins](INTEGRATION.md) and [SDL3 POC source](backends/sdl3/README.md).

Below is the original XInput development documentation. Its release links refer to the dedicated upstream branches, not to this integration build.

---

# GameInput2XInput

A partial Windows GameInput compatibility library backed by XInput, for games that use GameInput. It can be used under compatible Wine/Proton runners, including Batocera. It is not Microsoft's GameInput runtime.

Bibliothèque de compatibilité GameInput vers XInput pour les jeux Windows, notamment sous Wine/Proton et Batocera. Elle ne remplace pas l'intégralité de GameInput.

## Downloads / Téléchargements

| Version | Status / Statut | Download |
|---|---|---|
| **1.5.0** | Promoted from tested RC1; stable CI publication gated / issue de RC1 testée | [Latest stable](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/latest) |
| **1.5.0-RC1** | Historical accepted candidate / candidate historique testée | [RC1](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.5.0-rc1) · [Checklist FR](https://github.com/sebastiencoudrain-max/gameinput2xinput/blob/v1.5.0-rc1/docs/RC1_TEST_CHECKLIST_FR.md) |
| 1.5.0-dev | Development builds / développement | [All releases](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases) |

Choose **x64 or x86 according to the actual game's EXE**, not the host OS. Use the full runtime ZIP for installation or the tools-only ZIP for diagnostics. Development or experimental builds do not replace [Latest stable](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/latest).

Choisir l'architecture du jeu, et non celle de Windows/Linux. L'archive runtime contient `gameinput.dll` ; l'archive tools contient les diagnostics séparés.

## Quick install / Installation rapide

1. Close the game and confirm it actually uses GameInput.
2. Download the matching release and verify the archive and extracted SHA-256 checksums.
3. Back up the existing DLL/configuration. Copy only `gameinput.dll` next to the executable that loads it.
4. Under Wine/Proton, preserve existing options and merge the `gameinput=n,b` override where needed. Keep the same runner and prefix.
5. Test one controller first; restore the original DLL and options if unsuccessful.

En français : fermer le jeu, vérifier les empreintes, sauvegarder la DLL/INI, copier `gameinput.dll` à côté du véritable EXE, conserver les autres overrides et tester une seule manette d'abord. Ne rien installer dans les dossiers système ; respecter les protections et l'intégrité du jeu.

**Detailed guides / Guides détaillés:** [Installation Linux FR](docs/INSTALLATION_LINUX_FR.md) · [Linux EN](docs/LINUX_INSTALLATION.md) · [Guide utilisateur FR](docs/GUIDE_UTILISATEUR.md) · [User guide EN](docs/USER_GUIDE.md)

## Compatibility and tools / Compatibilité et outils

The 1.3.0 stable baseline was accepted for RENNSPORT under Batocera 44 with one controller active at a time (Xbox One, GP2040-CE and Oniverse Walli); reconnect and replacement were reported working. Simultaneous multiplayer, physical rumble/latency and other games/runners remain unverified. Default behavior is one virtual controller; multi-device and autonomous monitoring are opt-in. The 1.5 cycle adds partial v0/v1 COM/API support; RC1 passed automated x86/x64 CI, not physical acceptance.

- [Compatibility register and report template](docs/COMPATIBILITY.md) — actual results and community test targets.
- [Graphical Test Center](docs/GAMEINPUT_TEST_CENTER.md) and [console diagnostic](docs/GAMEINPUT_TEST.md).
- [GameInput 1.5 coverage and limitations](docs/GAMEINPUT_V1.md).
- [Development, build and technical documentation](docs/DEVELOPMENT.md) · [Release history](CHANGELOG.md) · [Branch policy](docs/BRANCHING.md).

[GPL-3.0](LICENSE) · Upstream: [andrew-ld/gameinput2xinput](https://github.com/andrew-ld/gameinput2xinput) · [Third-party notices](THIRD_PARTY_NOTICES.md)
