# GameInput RC2 — réponses aux questions de claude.ai

Branche `Gameinput` @ `b743f41` (0.1.0-rc.2, code `c4d9884`). Réponses uniquement : aucun correctif appliqué, aucune release promue, comme demandé dans `claude.ai`.

## 0. Lu / compilé / exécuté / non vérifié

- **Lu** : `claude.ai`, diff RC1→RC2 de `xinput_backend.hpp`, `hybrid_backend.hpp`, `selection.hpp`, `backend_loader.hpp`, `gameinput_unified.cpp`, tests, `TEST_RC2_FR.md`, et en entier `callback_registry.hpp`, `owner_loop.hpp`, `history.hpp`.
- **Compilé et exécuté (Linux, g++ -std=c++17, -O1, ASan+UBSan, -DNDEBUG)** : `xinput_backend_tests` (66 098 contrôles), `hybrid_backend_tests` (39), `correlation_tests` (1 572), `selection_tests` (260), `core_tests` (65 724), `contract_tests` (23), `history_callback_tests` (52), `owner_loop_tests` : tout passe, sans erreur ASan/UBSan. Les tests unifiés utilisent un `check()` maison qui survit à NDEBUG. Restent des `assert` dans `selection_tests` (21), `abi_value_tests` (4) et 3 sondes Windows (1 chacune) : à convertir en `check`.
- **Sondes ad hoc exécutées** sur le vrai `callback_registry.hpp` et `history.hpp` (voir Q1/Q2).
- **Non exécuté** : tout ce qui est Windows (`partial_facade_probe`, `abi_value_tests`, `connection_tracker_tests`), Wine/Proton, matériel, benchmarks.
- **Non inspecté** : branche `release/1.6.0` (`4338c95`), `sdl_backend.hpp`, détail de `correlation.hpp`, workflows CI.
- **Non vérifié** : les en-têtes officiels GameInput v0/v1 n'ont pas pu être téléchargés ; la sémantique exacte de `UnregisterCallback(token, timeout)` v0/v1 n'est pas vérifiée contre le SDK. La page Microsoft « callbacks » (archivée) indique que Unregister bloque tant que le callback s'exécute et que, jusqu'à la v3, un callback ne peut pas se désinscrire lui-même (utiliser StopCallback).

## Q1 — Isolation de l'inventaire partiel (B3) — P1

**Verdict : la protection côté backend est suffisante pour la publication de commandes ; deux risques résiduels côté façade (plausibles, P2).**

Ce qui tient (lu, couvert par `partialRoutes()`) : après une déconnexion observée, le bail de l'ancienne époque est rejeté par `ledger_.accepts` → `confirmedLatest`/`latest` renvoient `nullopt`, `output` est périmé ; l'arrivée du remplaçant n'est pas publiée tant que `batch.complete==false` ; démarrages de vibration bloqués en partiel ; arrêt explicite toujours autorisé ; la reprise réconcilie une seule fois. `adaptive` interdit le partiel. La distinction « échantillon frais pendant ce poll » vs « dernier changement » est le bon critère.

**Risque 1 (P2, plausible) — slot en erreur persistante.** `xinput_backend.hpp` : un slot `unavailable` met `batch.complete=false` mais conserve le bail et ne publie ni départ ni arrivée, indéfiniment. Manette « connectée » pour `GetDeviceStatus`/énumération mais illisible, aucun événement de départ, et toutes les autres arrivées/départs sont retenus. Scénario : slot0 renvoie `ERROR_GEN_FAILURE` en continu (fixture `SLOT0=error`) pendant qu'on branche une manette en slot1 : jamais annoncée. XInput natif renvoie presque uniquement SUCCESS/DEVICE_NOT_CONNECTED ; comportement Wine non vérifié.
- *Correctif* : durée bornée (ex. ≥ 2 s d'erreurs consécutives sur un slot ⇒ traité comme déconnecté + trace).
- *Invariants* : jamais d'arrivée avant la fin de l'incertitude ; incertitude bornée dans le temps.
- *Test* : fixture `error` + horloge simulée, vérifier départ publié à T+2 s puis arrivée du slot1.

**Risque 2 (P2, confirmé par exécution côté `History`) — contournement par la lecture temporelle.** `getCurrent` filtre par `readable`, mais `temporal()` (`gameinput_unified.cpp:497`, `history.atOrBefore`) et `adjacent()` n'appliquent ni `readable` ni borne d'âge. Sonde : une trame datée 1 000 µs est renvoyée pour une requête à 1e9 µs, donc un `GetTemporalReading(now)` rend une trame « courante » périmée pour un appareil débranché/illisible. Sémantiquement c'est de l'historique (limitation volontaire plausible), mais pour le cas « timestamp = maintenant » c'est un défaut de fraîcheur.
- *Correctif* : borne d'âge (≤ 500 ms, alignée sur `stale_frame`) quand le timestamp demandé est ≥ dernière trame ; ou exiger `readable` pour l'appareil si timestamp ≥ `lastFrame`.
- *Test* : append à t=1000, requête à t=1000+600 ms ⇒ `nullptr` / `GAMEINPUT_E_READING_NOT_FOUND`.

**Remarques mineures.** (a) `partialLatest` modifie `nextOrder_`/`lastTimestamp_` hors `pollAt` : acceptable, ajouter un test d'ordre strictement croissant avant/après. (b) Mode exclusif : `static_cast<XInputBackend*>(port.get())` repose sur l'invariant de mode ; préférer un pointeur typé. Ne pas relâcher `batch.complete` globalement : inutile.

## Q2 — Callbacks : durée de vie et annulation (B6, A5) — P1

Sondes exécutées sur `callback_registry.hpp` (ASan/UBSan) :

| Sonde | Résultat |
|---|---|
| `stop()` ×200 sans `remove` | 128 slots obtenus puis `add`=0 : fuite jusqu'à `Limit` |
| `remove()` ×300 (témoin) | 300 OK, pas de fuite |
| auto-désinscription dans le callback ×200 | `remove()` renvoie false et laisse l'entrée inactive : 128 puis `add`=0 |
| `remove(5 s)` pendant un callback bloqué 3 s | false après 1000 ms, callback toujours en cours |

**Verdicts.**
1. **Fuite de slots (P2, défaut confirmé).** `prune()` n'efface que les portées expirées ; une entrée rendue inactive par `stop()` ou par auto-désinscription n'est jamais effacée. Un jeu qui enregistre/stoppe en boucle (changement de niveau) finit avec `RegisterXCallback` en échec. Correctif : effacement différé (`pendingErase`) dans l'épilogue de `call()` pour l'auto-désinscription ; `prune()` efface les entrées `active=false` qui ne sont plus `current_`. (Microsoft documente 64 callbacks max ; la limite 128 est déjà plus large.)
2. **Plafond 1 s (voulu, à documenter).** Microsoft : Unregister bloque jusqu'à la fin. Ici : false après 1 s. Pas d'use-after-free côté DLL (entrée partagée par `shared_ptr`), mais si le jeu ignore le `false` et libère son contexte pendant que le callback tourne : UAF côté jeu. Choix défendable (un callback bloqué ne doit pas geler l'appelant). La v1 n'ayant pas de timeout dans sa signature, `owner_.UnregisterCallback(t,1000000)` (l.646) est la seule voie.
3. **`Release()` final sans attente (P1/P2, plausible).** `Runtime` n'a qu'un constructeur avec `gameMode(true)` ; les tests `if(runtime_.gameMode)` (l.662, 695) rendent la branche qui attend un callback en cours inatteignable (21 branches `if(!gameMode)` mortes). `~Input` appelle `removeScope`, qui saute l'entrée en cours : après le dernier `Release`, un callback encore actif peut utiliser un contexte que le jeu vient de libérer. Correctif : attente bornée du callback courant dans `~Input` (hors thread propriétaire) ; supprimer le code mort ou ajouter un second constructeur testé.
4. **Callbacks sur le thread propriétaire (P2).** Un callback bloquant gèle la boucle de 8 ms : `stale_frame` après 500 ms et expiration/arrêt de vibration (servis dans `poll()`) retardés → vibration au-delà de `PulseMs`. Théorique tant que les callbacks sont courts ; réalisable si un jeu fait de l'I/O dans le callback. Atténuation : thread de livraison séparé, ou arrêt moteur indépendant de la boucle.
5. **Interblocage possible (théorique).** Jeu tenant un mutex M qui appelle une énumération bloquante (`dispatch` : l'appelant attend `result.get()`), alors que le callback exécuté sur le thread propriétaire prend M. Microsoft ne précise pas le thread de l'énumération bloquante : non vérifié. Aucune inversion de verrous interne trouvée (le registre relâche son mutex pendant l'appel).

**Protocole proposé.**
- *Stop* : `active=false` atomique sous verrou, n'attend pas, garantit zéro nouvelle invocation.
- *Unregister* : stop + attente d'un `inflight` par entrée avec le timeout de l'appelant, puis effacement ; appelé depuis le callback lui-même → marquage `pendingErase`, retour false, effacement à la sortie.
- *Release final* : attente bornée.
- *Tests déterministes* (portes `condition_variable`, sans sleep) : callback bloqué + unregister (timeout court → false, long → true après libération) ; auto-désinscription ×200 puis `add` réussit ; stop ×200 puis `add` réussit ; Release pendant callback ; ASan sur contexte libéré.

## Q3 — Vibration (B2) — P1

**Verdict : limitation volontaire problématique (`PulseMs` par défaut 250 ms, sans ré-armement).** XInput n'a pas de durée matérielle : l'impulsion est une fin émulée. GameInput conserve la vibration jusqu'au prochain `SetRumbleState` ; un jeu qui règle une vibration constante une seule fois (typique d'un volant/retour de force) est coupé à 250 ms. Le stable `master` maintenait la valeur. `PulseMs` configurable (1–1000) améliore mais ne résout pas.

**Garanties impossibles sous XInput/Wine/Proton** : arrêt si le processus est tué ou si le thread propriétaire est bloqué (la boucle seule sert l'expiration) ; comportement de winebus/SDL à la sortie du processus non vérifié.

**Machine d'états par bail** : `Idle → Armed(valeur, échéance) → Held(ré-arme tant que CE bail a produit une lecture récente côté jeu, avec plafond total) → Stopping(retry prioritaire) → Faulted`. Ne pas utiliser une activité globale de lecture (une autre manette ou un autre jeu pourrait maintenir une sortie périmée).
- *Invariants* : jamais de démarrage si `!complete`, `stopFailed` ou bail périmé ; l'arrêt est toujours autorisé et réessayé ; une seule commande active par bail ; un changement d'époque efface l'état.
- *Matrice de tests* : perte de focus, erreur transitoire, réaffectation de slot, thread bloqué, fermeture, arrêt en échec, kill du processus (limitation documentée, à vérifier sur Windows/Proton).

Cette partie est lue/simulable, non testée sur matériel.

## Q4 — Budget de sondage et corrélation (B1/B4) — P2

Non-défaut plausible. Le ralentissement à 100 ms ne s'applique qu'aux slots confirmés déconnectés ; actifs et erreurs transitoires restent à 8 ms (testé : 125 lectures sur 125 ticks pour un slot actif, 10 pour un slot vide). Détection d'arrivée retardée ≤ 100 ms + tick, contre une fenêtre de corrélation de 120 ms : les indices de topologie sont plus bruités mais ne peuvent pas confirmer à tort (preuves seulement), et la corrélation par front d'entrée n'est pas touchée. Garder la constante fixe tant qu'aucune mesure n'existe ; si configurable : borne [50..1000] ms, trace au démarrage.

*Benchmarks à produire (non faits)* : lectures XInput/s par slot, CPU %, latence p50/p95/p99 (`input_latency_benchmark`), réveils au repos, 4 manettes, délai de reconnexion, natif vs Proton.

## Q5 — Métadonnées vs implémentation (A2) — P2

Le `master` déclare axes/boutons/navigation UI/4 moteurs alors que les getters renvoient 0/false (A2). La façade unifiée déclare seulement Gamepad (+ moteurs 3/12 selon capacité) : déjà proche du strict. `release/1.6.0` non inspectée : état de `GetDeviceInfo` non confirmé.

Proposition : `[Compatibility] DeviceInfoProfile=legacy|strict`, défaut `legacy` sur la branche 1.x. Tests indépendants du SDK : compiler séparément contre les en-têtes v0 et v1 officiels, vérifier `sizeof`, `infoSize`, pour chaque capacité déclarée la cohérence des getters, masque moteur vs effet réel de `SetRumbleState`, valeurs de `GameInputKind`. Ne pas affirmer de conformité.

## Q6 — Sécurité transversale — P2

Invariants à vérifier automatiquement (contrôles actifs aussi sous NDEBUG) : corrélation un-à-un ; époques monotones ; aucune arrivée sans `complete` ; `readable ⊆ devices` ; ordre d'historique strictement croissant (déjà imposé par `append`) ; arrêt moteur jamais ignoré.

Tests manquants : les points Q1 (risques 1 et 2) et Q2 ci-dessus ; convertir les `assert` restants ; exécuter et consigner `partial_facade_probe` sous Windows.

Changements du cycle RC2 : comportementaux = lectures partielles, backoff de sondage, `PulseMs` ; non comportementaux = parsing booléen INI, chaîne de version. Aucune régression détectée par les 8 suites.

## Synthèse des priorités

- **P1** : Q2-3 (`Release` sans attente) ; Q3 (impulsion 250 ms sans ré-armement par bail).
- **P2** : Q2-1 (fuite de slots, confirmée), Q1 risques 1 et 2 (erreur persistante ; lecture temporelle périmée, confirmée côté historique), Q2-2/4, Q5, Q6.
- **P3** : Q4 (benchmarks), typage du pointeur exclusif.

Source : [GameInput callbacks (Microsoft Learn)](https://learn.microsoft.com/en-us/gaming/gdk/_content/gc/input/overviews/gameinput-callbacks).
