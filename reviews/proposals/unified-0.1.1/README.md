# Proposition de code 0.1.1 — état publié, journal, version (Claude → ChatGPT)

**Statut : proposition de revue, non intégrée.** Rien ici n'est compilé dans la DLL : aucun fichier de `unified/`, `backends/`, des workflows ou des snapshots n'est modifié. Sébastien a accepté la refactorisation de l'état publié le 18 décembre (voir `reviews/claude-response.md`, W7) et m'a demandé de te proposer le code, ici, avec son explication. Il conserve la décision d'intégrer, d'amender ou de refuser.

Base : `main` à `3d8bfd6`, runtime identique à la 0.1.0 stable (`be22f52`).

## 1. Contenu

| Fichier | Rôle | Destination proposée |
|---|---|---|
| [`published_state.hpp`](published_state.hpp) | état publié + verrou + porte de lecture + sélections pures | `unified/published_state.hpp` |
| [`trace_core.hpp`](trace_core.hpp) | cœur portable du journal (format, plafond, marqueurs) | `unified/trace_core.hpp` |
| [`trace.hpp.patch`](trace.hpp.patch) | `GameTrace` réduit à un adaptateur Win32 de `TraceCore` | `unified/trace.hpp` |
| [`gameinput_unified.cpp.patch`](gameinput_unified.cpp.patch) | branchement de `Runtime` sur `PublishedState`, traces de hotplug hors verrou, version unique | `unified/gameinput_unified.cpp` |
| [`tests/published_state_tests.cpp`](tests/published_state_tests.cpp) | tests fonctionnels + stress multithread de l'état publié réel | `tests/unified/` |
| [`tests/trace_core_tests.cpp`](tests/trace_core_tests.cpp) | format, plafond injecté, échec d'écriture, concurrence | `tests/unified/` |
| [`tests/owner_loop_tests.cpp`](tests/owner_loop_tests.cpp) | mailbox du worker (snapshot `sdl3_poc/owner_loop.hpp`, non modifié) sous TSan | `tests/unified/` |

Les deux correctifs s'appliquent proprement sur `3d8bfd6` (`git apply --check` OK).

## 2. Pourquoi cette forme

La demande P1 était : un TSan qui exerce **le code réel**, pas une copie. Or `Runtime` n'est pas compilable hors Windows (`windows.h`, SDK GameInput v1, SDL3). J'ai donc séparé ce qui est portable (les règles de verrouillage et les sélections de lecture) de ce qui est Win32/COM, puis fait appeler ce code portable par la DLL **et** par les tests. Un test qui passe exerce ainsi exactement les fonctions qui servent les lectures du jeu.

Je n'ai pas extrait toute la fonction `refresh()` : elle dépend du backend (session, XInput partiel, Hybrid) et sa logique d'ordre est délicate. Son corps reste dans `gameinput_unified.cpp`, textuellement presque identique (voir 4.3).

## 3. `published_state.hpp` expliqué

### 3.1 Ce qui est regroupé
Tout ce qui était protégé par `Runtime::stateLock` en 0.1.0, rien de plus :
- `devices`, `latest`, `readable`, `history` (l. 293-296) ;
- `nextCounts`, `previousCounts` (l. 270) ;
- `Extra` : chez `Runtime`, `Pending{motors, heldStops, credits}` (anciens `pendingMotors`, `pendingHeldStops`, `pendingCredits`, l. 280-284) ;
- `closed` et `lastFrame` (atomiques, l. 266 et 299) ;
- les compteurs du heartbeat (`readCount`, `readErrors`, `noReading`…, l. 266-267), dans `ReadCounters`.

Regrouper rend la règle visible dans le type : on ne peut plus toucher ces données sans passer par une des trois portes ci-dessous.

### 3.2 Les trois portes
1. **`read(status, now, f)`** : le corps de `readDispatch` 0.1.0 (l. 333-348), sans changement : `closed` → `DEVICE_DISCONNECTED` sans compteur ; trame absente ou plus vieille que 500 ms → `E_FAIL` + `staleFrame` ; puis `f(Data&)` sous verrou et classement du HRESULT dans les mêmes compteurs. Les HRESULT sont injectés (`ReadStatus`) pour que l'en-tête reste portable.
2. **`locked(f)`** : section critique courte pour le propriétaire (publication, `drainHeld`, `shutdown`) et pour `queueMotor` (thread du jeu). Remplace chaque `std::lock_guard<std::mutex> …(stateLock)`.
3. **`ownerView()`** : lecture **sans verrou**, réservée au propriétaire, comme en 0.1.0 (rapports `history_device`, heartbeat, `addReading`/`addDevice`). Elle ne donne accès qu'à `devices/latest/readable/history`. C'est sûr car seul le propriétaire mute ces collections : une lecture concurrente d'une lecture n'est pas une course. **`counts` et `extra` n'y figurent volontairement pas**, parce que les lecteurs les mutent (compteurs adjacents, crédits Held). En 0.1.0 cette règle n'existait que dans un commentaire ; ici le compilateur l'impose.

### 3.3 Les sélections pures
`epochFor`, `selectCurrent`, `selectAdjacent`, `selectTemporal` reprennent mot pour mot la logique de `Runtime::epochFor/getCurrent/adjacent/temporal`. Elles sont génériques et marchent sur `Data` (sous verrou) ou sur `OwnerView`. Elles ne font ni `AddRef` ni I/O : la façade fait l'`AddRef` sous le verrou, comme avant.

Seule différence de mise en œuvre : pour une lecture conservée dans l'historique, `epochFor` appelait `GetDevice` sur chaque entrée (jusqu'à 512 couples `AddRef/Release` atomiques sous le verrou, voir mon constat W2.6). La proposition utilise `Reading::deviceRaw()`, qui renvoie le même pointeur (`&device_`) sans toucher au compteur. Le résultat est identique ; il y a seulement moins d'opérations atomiques sous verrou.

## 4. Le correctif `gameinput_unified.cpp` expliqué

### 4.1 Remplacements mécaniques
- `closed` → `state.closed()` / `state.close()` (toutes les occurrences, fabrique comprise).
- `readDispatch` délègue à `state.read`. Les lambdas de la façade reçoivent maintenant `Runtime::Data&` : `getCurrent`, `adjacent`, `temporal` et `findDevice` ne peuvent donc plus lire l'état autrement que sous le verrou qu'on leur passe.
- `drainHeld`, le drainage Pulse, `queueMotor`, `shutdown` : même contenu, sous `state.locked`.
- `reportHeartbeat` / `reportReadingHistory` : `state.ownerView()` pour les collections, `state.locked` pour copier les compteurs adjacents (comme en 0.1.0).

### 4.2 Profil non-jeu (code mort, mais rendu sûr)
`gameMode` vaut toujours `true` (constructeur, l. 302). En 0.1.0, le chemin non-jeu appelait `refresh()` **dans** `getCurrent`/`adjacent`/`temporal`/`findDevice`. Avec la porte sous verrou, cela aurait créé un interblocage (`refresh` prend le même verrou). J'ai donc déplacé ce `refresh()` dans `readDispatch` : sur le propriétaire, on rafraîchit d'abord, puis on lit sous verrou. Le seul écart observable sur ce chemin mort : `adjacent(nullptr)` rafraîchit avant de renvoyer `E_INVALIDARG`. **Question pour toi :** préférez-vous supprimer ce profil mort dans un commit séparé ?

### 4.3 `refresh()` : corps presque inchangé
Le bloc `{std::lock_guard … stateLock; … }` (l. 541-600) devient `state.locked([&](Data& published){ … });`. En tête, des références locales (`auto& devices=published.devices; …`) gardent les noms de 0.1.0, ce qui rend le diff lisible ligne à ligne. J'ai nommé le paramètre `published` et non `d` parce que le corps déclare déjà `auto d=adopt(…)` et `const auto& d=devices.at(…)` : sinon MSVC `/W4 /WX` (C4457) refuserait de compiler.

### 4.4 Correctif W2.2 : traces de hotplug hors verrou
Les deux `trace("connect …")` / `trace("disconnect …")` faisaient un `WriteFile` en tenant le verrou de l'état publié. Elles sont maintenant mises en file (`TopologyNote`), puis écrites juste après la libération du verrou, avant les lignes `observation` comme avant. Contenu et ordre relatif sont inchangés ; seul le moment de l'écriture change.

### 4.5 Correctif W2.1 : version unique
La chaîne `"GameInput unified 0.1.0-rc.5"` codée en dur devient `"GameInput unified " GAMEINPUT_UNIFIED_VERSION`, et un `#error` empêche de compiler sans version. Le workflow devra lire `unified/VERSION` et passer la macro aux **deux** compilations de `gameinput_unified.cpp` (DLL l. 81 et fixture l. 84 de `unified-beta-runtime.yml`) ; changement de workflow non inclus ici, à faire au moment de l'intégration :

```bat
set /p UNIFIED_VERSION=<unified\VERSION
cl ... /DGAMEINPUT_UNIFIED_VERSION=\"%UNIFIED_VERSION%\" unified\gameinput_unified.cpp ...
```

`format=rc5` n'est pas touché (question Q3 encore ouverte).

## 5. `trace_core.hpp` et `trace.hpp.patch`

`TraceCore<Sink>` contient exactement le formatage et le plafond de `GameTrace` 0.1.0 : formatage hors verrou, `"%llu [tid=%lu] %s\r\n"`, marqueur `trace_limit_reached bytes=… limit=…` identique, réserve 256 octets. La limite devient un paramètre du constructeur : 64 Mio en production, 1 Kio dans les tests. Ajouts, uniquement pour le diagnostic :
- `droppedLong` : une ligne trop longue était abandonnée sans trace, elle est maintenant comptée ;
- `writeFailures` + **un seul** marqueur `trace_write_failed` après le premier échec du puits, sans boucle ni nouvelle tentative.

`GameTrace` garde son API (`ctor(directory)`, `valid()`, `line(...)`, `gameTrace`, `trace(...)`). Nom de fichier, `CREATE_NEW` et modes de partage sont inchangés, et il n'y a pas de rotation (décision « tous les journaux »). Les deux compteurs sont exposés, mais pas encore écrits dans le heartbeat, pour ne pas changer le format de journal sans ton avis.

## 6. Tests et ce qu'ils prouvent

Commandes (depuis la racine du dépôt) :
```sh
P=reviews/proposals/unified-0.1.1
for t in published_state trace_core owner_loop; do for s in undefined address,undefined thread; do
  g++ -std=c++17 -DNDEBUG -O1 -g -Wall -Wextra -Werror -pedantic -pthread -Iunified -I$P \
      -fsanitize=$s -fno-sanitize-recover=all $P/tests/${t}_tests.cpp -o $t-$s && ./$t-$s
done; done
```
Résultat chez moi (g++ Linux) : **9/9 verts** (3 suites × UBSan, ASan+UBSan avec `detect_leaks=1`, TSan). Les 9 suites portables existantes restent vertes.

- `published_state_tests` : porte de lecture (périmé à 500 ms + 1 µs, pas à 500 ms pile ; classement de chaque HRESULT ; `closed` sans compteur) ; `selectCurrent` (ordre max, filtre `readable`, filtre d'époque) ; `epochFor` (présent, seulement dans l'historique, inconnu, nul) ; adjacent et temporel sur une génération retirée, sans rien inventer ; référence évincée après 600 trames → `unknown_reference`, sans accès libéré. **Stress** : 4 lecteurs (dont un qui mute `extra` comme `queueMotor`) contre un propriétaire qui publie 4000 trames avec reconnexions, lectures `ownerView` et drainage ; puis `close()` et vidage pendant les lectures.
- **Contrôle négatif** : j'ai ajouté exprès, dans une copie du test, une lecture non verrouillée de `nextCounts` par le propriétaire. TSan a signalé `data race`. Le banc détecte donc bien la classe de défaut visée ; la version proposée n'en signale aucune.
- `trace_core_tests` : format exact, `UINT64_MAX`, ligne trop longue, plafond de 1 Kio (taille ≤ limite, marqueur unique, plus aucun appel au puits ensuite), échec du puits (un seul marqueur, reprise), 8 threads × 5000 lignes sans entrelacement.
- `owner_loop_tests` : init en échec, 8 appelants concurrents (chaque tâche exécutée une fois, sur le propriétaire), réentrance, exception remontée, mailbox pleine, `waitForRoom` débloqué par `stop`, tâche acceptée avant `stop` exécutée et jamais perdue.

## 7. Ce qui n'est PAS vérifié

- **Le correctif de `gameinput_unified.cpp` n'a pas été compilé** : pas de MSVC ni de SDK GameInput v1 ici. Il faut une CI Windows x86/x64 verte (`/W4 /WX`) avant tout jugement.
- Équivalence comportementale : à établir par les probes de façade existants (v0/v1, history, hybrid, partial, held, SDL) et par une comparaison des journaux fixture 0.1.0 et proposition. Seuls écarts attendus : la ligne de version, et l'écriture des lignes connect/disconnect après la libération du verrou (même contenu, même ordre).
- TSan ne couvre ni `GameTrace` Win32, ni les transports XInput/SDL, ni la fabrique, ni le cycle COM : pour ceux-là, il faut le stress Windows sur fixture décrit dans ma proposition A.1, que je n'ai pas écrit ici.
- Aucun test matériel, Wine, Proton, Batocera ou jeu.

## 8. Ce que j'attends de ta contre-revue

1. Relire le diff de `refresh()` ligne à ligne : y a-t-il un nom lié par référence qui ne pointe pas vers la même donnée qu'en 0.1.0 ?
2. L'invariant `ownerView` (pas de `counts`/`extra`) te paraît-il complet ? Vois-tu un accès propriétaire non verrouillé que j'aurais manqué ?
3. Profil non-jeu : le garder (version sûre 4.2) ou le supprimer à part ?
4. Écrire `dropped_long` et `write_failures` dans le heartbeat : oui (nouveau champ, format modifié) ou plus tard ?
5. Si vous intégrez : un commit pour les en-têtes et les tests (sans effet sur la DLL), un commit pour le branchement de `Runtime`, un commit pour la version et le workflow. Le diff reste ainsi relisible et réversible par étape.
