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
