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
gameinput_guided_probe_v1.exe C:\chemin\gameinput.dll [options]
  --out journal.jsonl        créé en exclusivité : un fichier existant (ou la DLL) n'est jamais écrasé
  --expect-device            manette branchée et allumée (confirmé par vous) : son absence est un ÉCHEC
  --expect-no-device         aucune manette branchée : sa présence est un ÉCHEC
  --wait-ms N                fenêtre d'observation des arrivées (défaut 1500 ms, 0 à 60000)
  --rumble                   ajoute une vibration brève (basse fréquence 30 %, 0,5 s), jamais par défaut
  --teardown-timeout S       garde-fou si UnregisterCallback ne rend pas la main (défaut 30 s)
  --selftest | --help
```

- **Sans `--expect-*`, l'absence de manette est `skip` (`no_device_unconfirmed`) : ce n'est pas un
  succès matériel.** Avec `--expect-device`, l'absence est un échec ; avec `--expect-no-device`,
  la présence en est un. Les deux options sont exclusives.
- Si **aucune arrivée** n'est annoncée alors qu'une lecture utilisable existe, c'est un **échec**
  (`reading_without_arrival`) : la façade est incohérente, pas absente de matériel.
- Un token nul après un enregistrement réussi est un échec. Un `UnregisterCallback` qui renvoie
  faux est un **échec** (le contexte et la DLL sont conservés, volontairement).
- Si `StopCallback` + `UnregisterCallback` ne rendent pas la main au bout du garde-fou, la sonde écrit
  puis vide le journal, et **force la terminaison** du processus (`TerminateProcess`, code 4) : pas de
  `DLL_PROCESS_DETACH`, aucun nettoyage normal, **aucune affirmation de propreté**. `ExitProcess` aurait
  appelé les `DllMain` et pu se bloquer sur un verrou détenu par le thread coincé. **Limites :** ce
  garde-fou ne couvre pas les autres appels GameInput synchrones (création, lecture…), pour lesquels
  une borne externe sur tout le processus reste nécessaire (harnais de test). Le mécanisme est vérifié
  en CI par `--selftest-watchdog <s>` (blocage volontaire sans DLL) ; un callback réellement bloqué
  dans une DLL n'est pas testé ici.
- Codes de retour : 0 aucun échec · 1 DLL non chargée · 2 arguments / fichier refusé ·
  3 au moins un échec · 4 désinscription bloquée · 5 journal incomplet (inutilisable comme preuve).
- Le chemin de la DLL est rendu absolu **avant** le hachage et le chargement ; l'étape
  `loaded_module_identity` vérifie que le fichier réellement chargé a le même SHA-256 (sans
  publier de chemin).
- Les vibrations : l'arrêt est envoyé **avant** les questions. La sonde ne peut pas observer la
  vibration physique ; elle consigne vos réponses « senti ? » puis « arrêtée ? ». Si le moteur
  n'est pas annoncé par `GetDeviceInfo`, l'étape est `skip` (`motor_not_advertised`), à ne pas
  confondre avec « non senti ». Ctrl+C n'interrompt pas une question en attente de réponse.
- Architecture : l'exe x64 ne charge qu'une DLL x64, l'exe x86 qu'une DLL x86.

## Étapes

| Id | Contrôle |
|---|---|
| `v1/load` | `LoadLibraryExW` du chemin explicite |
| `v1/loaded_module_identity` | le fichier réellement chargé a le SHA-256 calculé avant chargement |
| `v1/factory_name` | export `GameInputCreate` par nom |
| `v1/factory_ordinal` | export par **ordinal 1** ; même adresse que par nom. L'ordinal 1 est une exigence du cas Proton #10366 et des paquets RC4 ; **ne pas le généraliser** à tous les runtimes Microsoft |
| `v1/create` | appel de l'export dynamique (jamais de l'inline `GameInputCreate` du SDK) ; HRESULT, pointeur non nul |
| `v1/qi_v1` | `QueryInterface(IGameInput` v1`)` |
| `v1/qi_iunknown_identity` | `IUnknown` du pointeur de base et de l'interface v1 : même pointeur |
| `v1/timestamp` | `GetCurrentTimestamp` non nul, non décroissant |
| `v1/device_callback` | `RegisterDeviceCallback` (énumération bloquante) : HRESULT, nombre d'arrivées, statuts, thread |
| `v1/device_info` | `GetDeviceInfo` : VID/PID, entrées et moteurs annoncés |
| `v1/first_reading` | `GetCurrentReading` : HRESULT |
| `v1/gamepad_state` | `GetGamepadState` : boutons, gâchettes, sticks |
| `v1/rumble_bounded`, `v1/rumble_stopped` | vibration brève (opt-in), réponses de l'opérateur |
| `v1/callback_teardown` | `StopCallback` puis `UnregisterCallback(token)` hors de tout callback ; durée |

Les méthodes qui renvoient `void` ou `bool` (`GetGamepadState`, `SetRumbleState`) ne produisent pas de
HRESULT : le journal enregistre le booléen retourné, pas un code inventé. Non mesuré (reporté) : `infoSize`
et famille d'appareil, durées par étape, `QueryInterface` v0 informatif.

Non mesuré : `QueryInterface` v0 (nécessiterait l'en-tête v0 ; voir la sonde v0), historique des
lectures, callbacks de lecture, hotplug, multi-manette, latence, et toute méthode que le jeu appelle
réellement (aucune sonde ne peut le deviner : seul un compteur d'appels côté DLL le dirait).

## Journal

JSONL au même schéma que la sonde v0 (`session`, `result`, `summary`), scénario `v1`. Même règle de
confidentialité : ni nom d'utilisateur, ni nom de machine, ni chemin complet, ni identifiant d'appareil.
Le paquet SDK de compilation figure (`sdk_package`). Les journaux réels restent hors du dépôt public.
Relisez-les avant tout partage.

Comparaison de deux journaux :
`python tools\guided_probe\compare_guided_logs.py windows.jsonl proton.jsonl --mode same-dll --strict`

- `--mode same-dll` : exige la **même DLL** (SHA-256), même architecture, même version de sonde, même
  paquet SDK et mêmes attentes ; sinon le résultat est une erreur d'entrée (code 2). Le mode par défaut,
  `reference`, accepte un SHA différent (runtime de référence contre DLL du projet) mais jamais deux
  architectures ni deux sondes différentes.
- `--strict` rejette un journal tronqué (sans enregistrement `summary`). Les identifiants dupliqués sont
  toujours une erreur.
- Sont comparés : verdicts, HRESULT, présence des exports, identité des pointeurs (booléens), nombre
  d'arrivées, statuts, teardown. Ne sont **pas** comparés : adresses, horodatages, valeurs analogiques
  exactes.
- **Une différence et une validité sont deux notions.** Le code 0 exige : journaux complets et valides,
  aucun échec enregistré (deux échecs identiques ne sont pas un succès), preuve de même nature dans
  les deux (lecture réellement positive, ou preuve d'absence attendue) et aucune différence.
  Codes : 0 ok · 1 différences sur des journaux complets, valides, sans échec et concluants ·
  2 entrée invalide, incompatible, ou violation de `--strict`, ou `--md` dangereux ·
  3 tout le reste (journal incomplet/interrompu/bloqué en mode non strict, échec enregistré,
  non concluant) ; les différences sont tout de même affichées.
- Validité d'un journal : un seul `session` et un seul `summary`, `summary` en dernier, compteurs
  cohérents, aucun drapeau `interrupted`/`incomplete`/`teardown_blocked`/`teardown_incomplete`, étapes v1
  obligatoires présentes ; pour v1, métadonnées non vides et typées (SHA-256 valide, 32/64 bits, SDK,
  version de sonde, attente, `wait_ms`, `rumble_requested`). Les journaux v0 historiques restent lisibles ;
  ils doivent seulement avoir un `summary` cohérent.
- `--md` crée un **nouveau** fichier ; il refuse d'écraser un fichier existant ou un journal d'entrée.

## Tests de l'outil

- `tests/tools/guided_probe_v1/probe_v1_logic_tests.cpp` : règles de verdict, classification des arrivées
  (absence inconnue / attendue / inattendue, lecture sans arrivée), codes de retour, et `ArrivalBook`
  (comptage de références, arrivée tardive, concurrence) sous ASan/UBSan et ThreadSanitizer.
- `tests/tools/guided_probe_v1/test_compare_v1.py` : comparateur (colonnes v1, métadonnées, journal tronqué,
  doublons, résultat non concluant).
- CI : compilation MSVC x86/x64 contre le header v1 épinglé, `--help`, `--selftest`, et **tests de chemins
  négatifs** sur trois DLL volontairement cassées (factory en échec, `QueryInterface` refusé, export
  absent), fichier non-DLL, entrée illisible, journal existant non écrasé, DLL d'entrée jamais écrasée.
- **Chemin positif :** `unified-beta-runtime.yml` exécute désormais cette sonde sur la DLL fixture du
  runtime unifié (appareils synthétiques connectés, puis vide), sous x86 et x64. Ce sont des appareils
  **synthétiques** : la CI fixture ne remplace pas un essai de la DLL livrée avec une vraie manette.
- Arguments numériques validés strictement (`--wait-ms abc` est refusé, jamais lu comme 0).
- La fenêtre d'observation attend une arrivée **connectée** (pas n'importe quel callback). Si une lecture
  globale utilisable apparaît sans arrivée, la sonde ré-observe 500 ms avant de conclure à une façade
  incohérente ; une arrivée tardive est consignée (`arrival_after_reading`), pas jugée incohérente.
