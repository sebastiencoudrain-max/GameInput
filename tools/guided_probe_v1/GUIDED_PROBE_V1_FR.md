# Sonde GameInput v1 (`gameinput_guided_probe_v1.exe`)

Sonde **indépendante** de la sonde guidée v0 (`../guided_probe/`). Elle charge une DLL par
chemin explicite et exerce l'ABI **GameInput v1 archivée** (en-têtes SDK officiels épinglés,
utilisés à la compilation par la CI, jamais versionnés). Chaque étape consigne son HRESULT.

> Statut : spécification de `reviews/claude-response.md` section W, mise en œuvre. La
> compilation est contrôlée par la CI ; **le comportement sur manette réelle et sous
> Wine/Proton n'est pas vérifié**. Elle ne modifie aucune DLL, aucun snapshot, aucune release,
> et ne se connecte à aucun réseau. Réussir cette sonde **ne prouve pas** qu'un jeu fonctionne.

## Utilisation

```text
gameinput_guided_probe_v1.exe C:\chemin\gameinput.dll [--out journal.jsonl] [--rumble]
gameinput_guided_probe_v1.exe --selftest | --help
```

- `--rumble` ajoute une vibration brève (basse fréquence 30 %, 0,5 s), jamais par défaut, et
  seulement après une lecture valide. L'arrêt est envoyé même sur Ctrl+C.
- Sans manette, les étapes qui en dépendent sont `skip` (raison `no_device`), **jamais en échec**.
  Un échec de chargement, de factory ou de `QueryInterface` reste un échec.
- Codes de retour : 0 aucun échec · 1 DLL non chargée · 2 arguments · 3 au moins un échec.
- Architecture : l'exe x64 ne charge qu'une DLL x64, l'exe x86 qu'une DLL x86.

## Étapes

| Id | Contrôle |
|---|---|
| `v1/load` | `LoadLibraryExW` du chemin explicite |
| `v1/factory_name` | export `GameInputCreate` par nom |
| `v1/factory_ordinal` | export par **ordinal 1** ; doit être **la même adresse** que par nom |
| `v1/create` | appel de la factory ; HRESULT, pointeur non nul |
| `v1/qi_v1` | `QueryInterface(IGameInput` v1`)` |
| `v1/qi_iunknown_identity` | `IUnknown` du pointeur de base et de l'interface v1 : même pointeur |
| `v1/timestamp` | `GetCurrentTimestamp` non nul, non décroissant |
| `v1/device_callback` | `RegisterDeviceCallback` (énumération bloquante) : HRESULT, nombre d'arrivées, statuts, thread |
| `v1/device_info` | `GetDeviceInfo` : VID/PID, entrées et moteurs annoncés |
| `v1/first_reading` | `GetCurrentReading` : HRESULT |
| `v1/gamepad_state` | `GetGamepadState` : boutons, gâchettes, sticks |
| `v1/rumble_bounded` | vibration brève (opt-in) + question à l'opérateur |
| `v1/callback_teardown` | `StopCallback` puis `UnregisterCallback(token)` hors de tout callback ; durée |

Non mesuré : `QueryInterface` v0 (nécessiterait l'en-tête v0 ; voir la sonde v0), historique des
lectures, callbacks de lecture, hotplug, multi-manette, latence, et toute méthode que le jeu appelle
réellement (aucune sonde ne peut le deviner : seul un compteur d'appels côté DLL le dirait).

## Journal

JSONL au même schéma que la sonde v0 (`session`, `result`, `summary`), scénario `v1`. Même règle de
confidentialité : ni nom d'utilisateur, ni nom de machine, ni chemin complet, ni identifiant d'appareil.
Le paquet SDK de compilation figure (`sdk_package`). Les journaux réels restent hors du dépôt public.
Relisez-les avant tout partage.

Comparaison de deux journaux (même DLL, Windows et Proton) :
`python tools\guided_probe\compare_guided_logs.py windows.jsonl proton.jsonl`
(le script compare `verdict` ; les champs `v1_*` détaillés seront ajoutés si besoin).

## Tests de l'outil

`tests/tools/guided_probe_v1/probe_v1_logic_tests.cpp` : règles de verdict (absence de manette ≠ échec,
factory nom/ordinal, code de retour) sous g++ avec ASan/UBSan. CI : compilation MSVC x86/x64 contre le
header v1 épinglé, `--help`, `--selftest`.
