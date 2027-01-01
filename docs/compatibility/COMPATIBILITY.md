# Compatibility / Compatibilité

> **Unified runtime / Runtime unifié :** for the current community testing matrix and report form, see [Community compatibility / Compatibilité communautaire](COMMUNITY_COMPATIBILITY.md). This historical register covers the standalone XInput line and research branches.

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
| 1.5.0-RC1 (6d94bf9) | [Exact candidate CI x86/x64 and publication](https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49789024298): independent SDK v0/v1, COM, observed journal/callbacks, non-regression and checksum gates | Physical acceptance, all game/runner/controller compatibility, simultaneous multiplayer, complete v1 conformance |
| SDL3 | Reserved XInput-based research branch | SDL3 backend, multigamepad, all physical behavior |

CI evidence belongs to the exact listed commits; documentation commits do not change runtime code. No guarantee for newer GameInput ABI versions, every game, anti-cheat or every Wine runner. Test offline or in permitted environments; do not use DLL replacement to bypass integrity/anti-cheat controls.

## 1.5.0-RC1 — physical acceptance pending / Recette physique à effectuer

[RC1](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.5.0-rc1) is a prerelease, not a stable recommendation. Automated tests passed on x86/x64; no physical results for RC1 are recorded yet. Use [the frozen checklist](https://github.com/sebastiencoudrain-max/gameinput2xinput/blob/v1.5.0-rc1/docs/RC1_TEST_CHECKLIST_FR.md) and the report template below. Do not extrapolate 1.3.0's acceptance to 1.5.0. Standalone 1.5.0 was later promoted stable from `master` (see [BRANCHING](../BRANCHING.md)).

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

## Linux environments / Environnements Linux

Installation guides: [English](../installation/LINUX_INSTALLATION.md) · [Français](../installation/INSTALLATION_LINUX_FR.md). These are targets for community testing, not certification of every game or runner.

| System | Runner | Status |
|---|---|---|
| Batocera 44 | Wine/Proton | RENNSPORT 1.3.0 maintainer acceptance, scope above |
| SteamOS / Steam Deck | Steam Proton | Not tested / À tester |
| Bazzite | Steam Proton | Not tested / À tester |
| Nobara | Steam Proton / GE-Proton | Not tested / À tester |
| Linux Mint / Ubuntu | Steam Proton / Wine | Not tested on either / À tester chacun |
| CachyOS | Steam Proton / Proton-CachyOS | Not tested / À tester |
| ChimeraOS | Steam Proton | Not tested / À tester |

## Community testing candidates / Jeux à tester par la communauté

**Help us validate GameInput2XInput! / Aidez-nous à valider GameInput2XInput !**

The following titles are prospective test targets, not a list of supported games. External reports concern particular Proton versions and configurations; they may already have workarounds or fixes in other runners. No successful test of this fork on these titles is recorded here yet. RENNSPORT remains the verified reference documented above. A GameInput DLL cannot repair an unrelated DirectInput, SDL, Steam Input, driver or HID enumeration problem by itself.

| Game / Jeu | Reported issue or reason to test | Reference / Source | Status in this fork / Statut |
|---|---|---|---|
| DreamWorks Shrek 2 Remastered | GameInput v1 initialization/interface compatibility; an independent v1 shim is reported. Check required ABI before trying our DLL; 1.5 has partial v1 support; actual compatibility with this game is not established. | [Proton #10366](https://github.com/ValveSoftware/Proton/issues/10366), [independent shim](https://gist.github.com/Spalaxer/34ad80f535fceb99e963311b646b9242) | Standalone not tested; confirmed with unified 1.0.0 (see [GAMES.md](GAMES.md)) |
| Kingdom Come: Deliverance II | Xbox/gamepad detection and GameInput compatibility. Upstream adapter support is reported, not validation of this fork. | [Proton #8727](https://github.com/ValveSoftware/Proton/issues/8727), [upstream](https://github.com/andrew-ld/gameinput2xinput) | Standalone not tested; played for several hours with unified 1.7.1-rc.1 (see [GAMES.md](GAMES.md)) |
| Gears of War: E-Day | GameInput/GDK controller support; GE-Proton release notes describe relevant Wine fixes. Reproduce against the exact runner before assessing our adapter. | [GE-Proton releases](https://github.com/GloriousEggroll/proton-ge-custom/releases) | Not tested / À tester — ABI/runner comparison |
| Baldur's Gate 3 | Exploratory candidate from the community-testing shortlist; a GameInput dependency or relevant unresolved issue has not been independently confirmed. Verify the input API first. | No verified GameInput-specific report / Source à confirmer | Not tested / À investiguer |
| Arzette: The Jewel of Faramore | Wireless controller input lost after reconnection; report describes Proton 9.0-4 as a workaround. GameInput use not established. | [Proton #10003](https://github.com/ValveSoftware/Proton/issues/10003) | Not tested / À tester — hotplug research |
| TUNIC | Same reconnection report; compare native behavior first. GameInput use not established. | [Proton #10003](https://github.com/ValveSoftware/Proton/issues/10003) | Not tested / À tester — hotplug research |
| Beacon Pines | Same reconnection report; compare native behavior first. GameInput use not established. | [Proton #10003](https://github.com/ValveSoftware/Proton/issues/10003) | Not tested / À tester — hotplug research |
| Honkai: Star Rail | Proton 11 Sony controller rejection related to DirectInput/XInput deduplication through WMI. Relevant to HID identity research, not an established GameInput DLL fix. | [Proton #9900](https://github.com/ValveSoftware/Proton/issues/9900) | Not tested / Diagnostic only — respect game integrity controls |

Cross-game research: [Proton #9654](https://github.com/ValveSoftware/Proton/issues/9654) documents controller reconnect/mapping problems with similar VID/PID and differing descriptors. It is relevant to the standalone `gameinput2hid` research branch, but does not establish a common root cause or a fix.

### How to contribute / Comment participer

1. Reproduce the issue without the adapter, using a recorded game build, Proton version, controller and transport. Check whether a supported runner or official fix already resolves it.
2. Confirm that the game actually uses GameInput and that the required interface/ABI is supported before testing the adapter. Start with one controller and the stable [1.3.0 release](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.3.0) where appropriate. For non-GameInput cases use standalone diagnostics and baseline comparisons instead.
3. Only test where DLL replacement is permitted; do not bypass anti-cheat or integrity controls. Back up the original DLL and restore it if the test fails. For protected online titles, limit testing to permitted diagnostics.
4. Report positive, negative and partial results using the template below in [GitHub Issues](https://github.com/sebastiencoudrain-max/gameinput2xinput/issues/new). Include exact versions, connection/reconnection behavior and a description of the observed result; do not post raw gameplay logs. Note whether a controller-reassignment service is running. Use the [community report page](COMMUNITY_COMPATIBILITY.md) if Issues are unavailable.

**FR :** ces jeux sont proposés aux volontaires pour enrichir la matrice de compatibilité, et non déclarés compatibles. Les signalements externes ne prouvent ni un défaut encore présent dans tous les Proton récents, ni son origine GameInput. Les jeux sans dépendance GameInput confirmée relèvent d'abord du diagnostic. Tous les résultats sont utiles, y compris les échecs. Aucun changement de statut ne sera effectué sans résultat documenté.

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
GAMEINPUT2XINPUT_MULTIPAD / HOTPLUG and adjacent INI settings:
DLL SHA256 and SOURCE.txt (candidate commit):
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
Relevant observations (no raw logs; arrange private submission if needed):
Rollback result:
```

Test one controller initially. Record both option-off and option-on results for Steam experiments; a failed advanced effect is not proof that the adapter was selected. HID reports should state USB/Bluetooth separately and whether the same controller works via XInput. Do not publish device serials. Keep the working DLL for rollback.
