# Compatibility / Compatibilité

## Evidence / Éléments vérifiés

| Variant | Verified evidence | Not verified |
|---|---|---|
| Upstream 1.0.3 | Maintainer report: RENNSPORT controller works on Batocera 44 | Other hardware, trigger vibration |
| Upstream 1.0.4 | Upstream README lists Stalker 2 and Kingdom Come: Deliverance II; [KCD2 rumble fix](https://github.com/andrew-ld/gameinput2xinput/releases/tag/1.0.4) | This fork's candidate on these games |
| 1.1.0 stable (runtime baseline 378a347) | [CI x86/x64 success](https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49281197029): build, input tests, ABI smoke tests, import audit | RENNSPORT compatibility designated by maintainer (see below); separate physical retest, rumble and reconnect not documented |
| 1.2.0-RC1 (b29b6db) | [CI x86/x64 and publication](https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49303988963); basic RENNSPORT compatibility designated by maintainer | Separate physical retest, simultaneous multiplayer, rumble and reconnect not documented |
| Steam Input 53ab093 | [CI x86/x64 success](https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49281629388): mocked four-channel routing and missing-module fallback, build, smoke tests and audit | Actual Steam Input, physical trigger effects, backend changes |
| HID 36aede7 | [CI x86/x64 success](https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49281564151): standalone probe builds and runs | Physical HID accessibility, report writes and trigger rumble |
| 1.3.0 (RC1 runtime baseline) | [CI x86/x64 and publication](https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49333019646); maintainer RENNSPORT test below: detection, reconnect and controller replacement | Simultaneous multiplayer, physical rumble/latency, other games; exact hardware-test build and runner not recorded |
| SDL3 | Reserved XInput-based research branch | SDL3 backend, multigamepad, all physical behavior |

CI evidence belongs to the exact listed commits; documentation commits do not change runtime code. No guarantee for newer GameInput ABI versions, every game, anti-cheat or every Wine runner. Test offline or in permitted environments; do not use DLL replacement to bypass integrity/anti-cheat controls.

## Controlled compatibility register / Registre des essais contrôlés

Historical release status: 1.1.0 accepted by the maintainer on 14 December 2026. Version 1.3.0 is accepted for stable promotion within the RENNSPORT scope documented below. This status is distinct from individual hardware/game validation. Earlier releases 1.1.0 and 1.2.0-RC1 are also designated compatible by the maintainer within the scope below; no separate physical retest is documented. Retain the distinction between declared compatibility and direct test evidence.

| Date | DLL version / commit | Game and version | Controller model | USB/Bluetooth | OS and runner | Input | Rumble | Reconnect | Result |
|---|---|---|---|---|---|---|---|---|---|
| 2026-12-14 | 1.1.0 | RENNSPORT | Controllers in 1.3 report below | Not separately recorded | Batocera / Proton context | Compatible by designation | Not documented | Not documented | Maintainer designation |
| 2026-12-14 | 1.2.0-RC1 | RENNSPORT | Controllers in 1.3 report below | Not separately recorded | Batocera / Proton context | Compatible by designation | Not documented | Not documented | Maintainer designation |

## 1.3.0 — RENNSPORT hardware acceptance (14 December 2026)

Maintainer-reported physical test of the 1.3 series; accepted for stable promotion within the tested scope. Context: Batocera 44 / Proton arcade setup discussed with the maintainer; exact runner build, game version, DLL SHA-256, architecture and configuration flags were not recorded in this report. One controller in use in-game at a time: RENNSPORT does not support local multiplayer in the tested setup.

| Controller / périphérique | Detection and in-game use |
|---|---|
| Xbox One controllers (exact submodels and count not specified) | PASS — detected and usable |
| Two GP2040-CE arcade controllers on RP2040; latest firmware available at the time of testing (14 December 2026), as reported by the maintainer; exact firmware version and input mode not recorded | PASS — both detected and usable individually |
| Oniverse Walli, model XHD-9017 Wireless Controller | PASS — detected and usable |

Disconnecting and reconnecting a controller restored its assignment and operation. Disconnecting one controller and connecting a different one was also handled correctly: the replacement controller was recognized and usable. The maintainer reports that 1.3 works perfectly in the defined test scope. Connection transport per device, rumble, trigger effects, precise latency, long-duration testing and simultaneous multiplayer input/routing were not separately reported or verified. The observation does not establish a persistent physical identity or the correctness of every logical-slot configuration.

### Rapport français

Essais réels sur RENNSPORT le 14/12/2026 : version 1.3 jugée parfaitement fonctionnelle dans le périmètre défini. Manettes Xbox One, les deux contrôleurs GP2040-CE de la borne sur RP2040 (firmware à la dernière version disponible au 14/12/2026, selon le mainteneur ; numéro de version exact et mode d’entrée non précisés) et une manette Oniverse Walli XHD-9017 Wireless Controller correctement détectés et utilisables individuellement. Une manette déconnectée puis reconnectée est correctement réattribuée. Le remplacement à chaud par une autre manette est également pris en compte. Une seule manette utilisée en jeu à la fois, le jeu ne permettant pas de valider le multijoueur local. Les vibrations, la latence et les autres jeux n'ont pas fait l'objet de résultats distincts dans ce rapport. Le mainteneur autorise explicitement la promotion de la 1.3.0 en stable Latest.

## Compatibility of earlier versions / Compatibilité des versions antérieures

Maintainer decision, 14 December 2026: versions 1.1.0 and 1.2.0 (including the published 1.2.0-RC1) are also considered compatible with RENNSPORT and the controllers listed in the 1.3.0 report, for basic detection and single-controller gameplay. This is a retrospective compatibility designation, not a separate physical test of each earlier binary. The directly reported physical test concerns 1.3.0. Do not extrapolate 1.3-specific hotplug, reconnect/reassignment, simultaneous multiplayer or other functionality to earlier releases.

| Version | RENNSPORT / listed controllers | Evidence |
|---|---|---|
| 1.1.0 | Compatible — basic single-controller use | Maintainer designation; independent physical retest not documented |
| 1.2.0-RC1 | Compatible — basic single-controller use | Maintainer designation; independent physical retest not documented |
| 1.3.0 | Compatible — single-controller use, reconnect and replacement | Direct maintainer-reported physical test |

Décision du mainteneur du 14/12/2026 : les versions 1.1 et 1.2 sont également considérées compatibles avec RENNSPORT et les périphériques du rapport 1.3 (Xbox One, deux GP2040-CE sur RP2040 et Oniverse Walli XHD-9017), pour la détection et l'utilisation individuelle en jeu. Cette compatibilité est déclarée rétrospectivement ; les essais physiques détaillés portent sur la 1.3. Les fonctionnalités de connexion à chaud et de réattribution propres à la 1.3 ne sont pas déclarées validées sur les versions antérieures. Le statut des releases ne change pas : 1.3.0 reste stable Latest, 1.2.0-RC1 reste une préversion.

## Report template / Modèle de rapport

Copy into a GitHub issue; omit private paths, identifiers, credentials and unrelated logs.

```text
Branch / branche:
Commit SHA:
Artifact name and SHA256:
Game / jeu, game version:
Executable architecture (x86/x64):
OS / Batocera version:
Wine/Proton/UMU runner and version:
Controller model, USB/Bluetooth, number connected:
Steam Input enabled in client/game:
GAMEINPUT2XINPUT_STEAM_RUMBLE (if applicable):
GAMEINPUT2XINPUT_LOG:
Existing DLL overrides (sanitize paths):
Baseline DLL version and result:
Expected / attendu:
Actual / observé:
Reproduction steps / étapes:
Native GameInput load confirmed:
Buttons / sticks / triggers:
Classic low/high rumble and stop:
Independent trigger rumble:
Disconnect/reconnect:
Game exit and repeated launch:
Relevant sanitized logs:
Rollback result:
```

Test one controller initially. Record both option-off and option-on results for Steam experiments; a failed advanced effect is not proof that the adapter was selected. HID reports should state USB/Bluetooth separately and whether the same controller works via XInput. Do not publish device serials. Keep the working DLL for rollback.
