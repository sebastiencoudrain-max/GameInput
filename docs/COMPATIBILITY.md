# Compatibility / Compatibilité

## Evidence / Éléments vérifiés

| Variant | Verified evidence | Not verified |
|---|---|---|
| Upstream 1.0.3 | Maintainer report: RENNSPORT controller works on Batocera 44 | Other hardware, trigger vibration |
| Upstream 1.0.4 | Upstream README lists Stalker 2 and Kingdom Come: Deliverance II; [KCD2 rumble fix](https://github.com/andrew-ld/gameinput2xinput/releases/tag/1.0.4) | This fork's candidate on these games |
| 1.1.0 stable (runtime baseline 378a347) | [CI x86/x64 success](https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49281197029): build, input tests, ABI smoke tests, import audit | Physical inputs, rumble, game launch, Bluetooth reconnect |
| Steam Input 53ab093 | [CI x86/x64 success](https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49281629388): mocked four-channel routing and missing-module fallback, build, smoke tests and audit | Actual Steam Input, physical trigger effects, backend changes |
| HID 36aede7 | [CI x86/x64 success](https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49281564151): standalone probe builds and runs | Physical HID accessibility, report writes and trigger rumble |
| SDL3 | Reserved XInput-based research branch | SDL3 backend, multigamepad, all physical behavior |

CI evidence belongs to the exact listed commits; documentation commits do not change runtime code. No guarantee for newer GameInput ABI versions, every game, anti-cheat or every Wine runner. Test offline or in permitted environments; do not use DLL replacement to bypass integrity/anti-cheat controls.

## Controlled compatibility register / Registre des essais contrôlés

Release status: 1.1.0 accepted by the maintainer on 14 December 2026. This status is distinct from individual hardware/game validation. No physical 1.1.0 test result has yet been reported for this register. Add rows only after a controlled result is supplied, and retain failed/partial results as well as successful ones.

| Date | DLL version / commit | Game and version | Controller model | USB/Bluetooth | OS and runner | Input | Rumble | Reconnect | Result |
|---|---|---|---|---|---|---|---|---|---|
| — | 1.1.0 | — | — | — | — | — | — | — | Awaiting controlled results / En attente |

## Community testing candidates / Jeux à tester par la communauté

**Help us validate GameInput2XInput! / Aidez-nous à valider GameInput2XInput !**

The following titles are prospective test targets, not a list of supported games. External reports concern particular Proton versions and configurations; they may already have workarounds or fixes in other runners. No successful test of this fork on these titles is recorded here yet. See the [stable compatibility report](https://github.com/sebastiencoudrain-max/gameinput2xinput/blob/master/docs/COMPATIBILITY.md) for the verified RENNSPORT reference. A GameInput DLL cannot repair an unrelated DirectInput, SDL, Steam Input, driver or HID enumeration problem by itself.

| Game / Jeu | Reported issue or reason to test | Reference / Source | Status in this fork / Statut |
|---|---|---|---|
| DreamWorks Shrek 2 Remastered | GameInput v1 initialization/interface compatibility; an independent v1 shim is reported. Check required ABI before trying our DLL; v1 support is not established. | [Proton #10366](https://github.com/ValveSoftware/Proton/issues/10366), [independent shim](https://gist.github.com/Spalaxer/34ad80f535fceb99e963311b646b9242) | Not tested / À tester — ABI research |
| Kingdom Come: Deliverance II | Xbox/gamepad detection and GameInput compatibility. Upstream adapter support is reported, not validation of this fork. | [Proton #8727](https://github.com/ValveSoftware/Proton/issues/8727), [upstream](https://github.com/andrew-ld/gameinput2xinput) | Not tested / À tester — high priority |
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
4. Report positive, negative and partial results using the template below in [GitHub Issues](https://github.com/sebastiencoudrain-max/gameinput2xinput/issues/new). Include exact versions, connection/reconnection behavior, and sanitized logs; note whether a controller-reassignment service is running.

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
