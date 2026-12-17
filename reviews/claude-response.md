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

---

# Revue de la RC3 — `6ec4447` (0.1.0-rc.3, commits `952acee` + `6ec4447`)

Date de la revue : 17 décembre 2026. Base de comparaison : ma revue RC2 ci-dessus (`2a1cfd0`). Mêmes règles : réponses uniquement, aucun correctif appliqué, aucune release promue.

## R0. Ce qui a été lu, compilé, exécuté, non vérifié

- **Lu** : diff complet `2a1cfd0..6ec4447` (22 fichiers) ; en entier `unified/callback_registry.hpp`, `observation.hpp`, `callback_registry_tests.cpp`, `TEST_RC3_FR.md` ; diffs de `gameinput_unified.cpp`, `xinput_backend.hpp`, `hybrid_backend.hpp`, des workflows, de `README.md`, `INTEGRATION.md`, `unified/README.md`.
- **Compilé et exécuté (Linux, g++ -std=c++17, -O1, ASan+UBSan, -DNDEBUG)** : `xinput_backend_tests` (66 109 contrôles), `hybrid_backend_tests` (45), `correlation_tests` (1 572), `selection_tests` (260), `callback_registry_tests`, `observation_tests`, `core_tests` (65 724), `contract_tests` (23), `history_callback_tests` (52), `owner_loop_tests` : **tout passe**.
- **ThreadSanitizer** sur `callback_registry_tests` : **passe, aucun data race signalé** (ce test est précisément celui qui a des threads concurrents).
- **Non exécuté** : tout ce qui est Windows (`facade_probe_v0/v1`, `partial_facade_probe`), Wine/Proton, matériel, benchmarks. `GameInput` v0/v1 officiel (en-têtes SDK) toujours non consulté : la sémantique exacte de `UnregisterCallback` reste jugée contre la page Microsoft archivée uniquement.
- **Non inspecté** : `release/1.6.0` (code), `sdl_backend.hpp`, détail de `correlation.hpp`.

## R1. Bilan de mes constats RC2

| Constat RC2 | État RC3 | Commentaire |
|---|---|---|
| Q2-1 fuite de slots par `stop()` seul / auto-désinscription | **Reclassé : comportement voulu, testé** (`lifecycle()` : 4 `stop` → `add` refusé, `removeWait` libère) | Cohérent avec « l'application doit désinscrire ». Reste P3 : trace de diagnostic quand `add` échoue sur quota. |
| Q2-2 plafond 1 s sur `Unregister` | **Corrigé** | v0 respecte tout le timeout (0, 5 s, `UINT64_MAX`, sans débordement `chrono`) ; v1 utilise `removeWait` (attente complète). Test avec porte, durée > 1,2 s. |
| Q2-3 `Release()` final sans attente | **Non corrigé, mais documenté** | Le commentaire de `~Input` assume : « l'appelant doit désinscrire avant de libérer son contexte ». Voir R2-b. |
| Q2-4 callbacks sur le thread propriétaire | **Inchangé** | Voir R2-d. |
| Q1-risque 2 `GetTemporalReading(now)` périmé | **Corrigé pour `temporal()`** | `Observation::permitsTemporal` (voir R3). `adjacent()` non gardé : acceptable. |
| Q1-risque 1 slot `unavailable` persistant | **Inchangé, décision explicite** | README : « pas de quarantaine automatique ». Voir R3-b. |
| Q3 arrêt de vibration prioritaire | **Corrigé** | Voir R4. |
| Q3 impulsion 250 ms sans ré-armement | **Inchangé (défaut 250)** | Reste **P1** : voir R4-a. |
| Q6 `assert` restants | Non traité | `selection_tests` (21), `abi_value_tests` (4), 3 sondes. |

## R2. Callbacks (`unified/callback_registry.hpp`) — verdict : bonne correction, 3 risques résiduels

**Ce qui est solide** (lu + exécuté, ASan/UBSan/TSan) : `Stop` (inactif, sans attente, autorisé depuis le callback y compris le token courant) distinct de `Unregister` ; `removeImpl` rejette tout `Unregister` depuis le thread de livraison **sans muter l'état** ; `removeScope` marque `retire` l'entrée en cours puis l'efface dans l'épilogue de `call()` ; un `Unregister` expiré laisse le token inactif réessayable ; deux `Unregister` concurrents ne peuvent pas réussir tous les deux (`erase(token)!=0`) ; aucun verrou du registre n'est tenu pendant le callback utilisateur ; l'exception utilisateur désactive l'entrée. Aucune inversion de verrous interne trouvée.

**a. (P3) Quota atteint sans diagnostic.** `add` renvoie 0 sans trace. Proposition : `trace("callback quota reached (%zu)")` une fois par scope. Test : 4 `stop` sans `remove` puis `add` → trace présente.

**b. (P2, plausible) `~Input` ne peut pas attendre un callback en cours.** `removeScope` empêche toute nouvelle invocation mais « ne peut pas révoquer » un callback déjà exécuté (commentaire du code). Scénario : thread jeu A fait le dernier `Release()` puis libère `context` ; le thread propriétaire exécute déjà le callback → use-after-free **côté jeu**. Le contrat Microsoft (page archivée) place la responsabilité sur l'application, donc voulu ; mais ce n'est pas protégé. Proposition (sans changer le contrat) : dans `~Input`, si le thread appelant n'est pas le thread de livraison, attendre bornée (ex. ≤ 5 s) que `current_` soit libre avant de retourner, puis tracer un avertissement en cas de dépassement. *Invariants* : jamais d'attente depuis le thread de livraison (sinon interblocage) ; jamais plus de N s. *Test* : callback bloqué par porte, `Release()` depuis un autre thread ; attente observée puis retour à la libération ; variante depuis le callback lui-même : retour immédiat.

**c. (P2, théorique/réalisable) `removeWait` sans borne (v1).** Conforme à « Unregister bloque jusqu'à la fin », mais si le thread appelant tient une ressource dont le callback a besoin (mutex du jeu), **interblocage définitif** et, comme le callback tourne sur le thread propriétaire, **toute la boucle de sondage est figée** (plus de lecture, plus d'expiration moteur). Proposition : conserver la sémantique, ajouter un watchdog de diagnostic (trace après 5 s d'attente, puis toutes les 30 s) — pas de comportement changé, mais le journal de recette permettra de diagnostiquer. *Test* : porte, vérifier la trace avec horloge injectable.

**d. (P2, inchangé) Callbacks exécutés sur le thread propriétaire.** Un callback lent retarde `poll()`, donc l'arrêt moteur à l'échéance ; la RC3 améliore les reprises d'arrêt échoué mais pas ce retard. Atténuation : thread de livraison dédié (changement structurel, à planifier après la recette), ou au minimum ne pas livrer plus de N ms par tick.

**e. (P3) `Unregister` d'un *autre* token depuis un callback est refusé.** Le test l'exige (`!r.removeWait(a,other)` dans le callback). C'est plus strict que la page Microsoft (qui interdit l'auto-désinscription jusqu'à la v3). Un jeu qui désinscrit un callback voisin depuis un callback recevra `false` et conservera le token. À documenter dans `unified/README.md` (« Unregister depuis un callback : toujours refusé, utiliser Stop »).

## R3. Fraîcheur temporelle (`unified/observation.hpp`, `temporal()`)

**Verdict : correct et minimal.** `permitsTemporal(t)` = `seen_ && (fresh_ || t <= last_)` : une manette lue ce poll peut « tenir » un état inchangé pendant des heures ; une génération invalidée (poll partiel, retrait) ne peut pas extrapoler au-delà de sa **dernière observation réussie**. `refresh()` invalide tout en début de passe et confirme chaque appareil réellement lu avec `max(micros(), sample->timestamp)`. Pas de data race : `temporal()` s'exécute via `readDispatch` sur le thread propriétaire, comme `refresh()` (vérifié dans le code, pas par TSan sur la façade, qui est Windows-only).

- (P3) `adjacent()` (`GetNext/PreviousReading`) n'applique pas la garde : sans risque pratique, car il part d'une lecture déjà obtenue et ne peut pas avancer au-delà du dernier échantillon journalisé.
- **b. (P2) Slot `unavailable` persistant** : la décision « pas de départ fabriqué » est défendable (une erreur n'est pas une preuve de retrait). Alternative qui respecte cette décision : exposer l'incertitude sans la transformer en événement. Proposition : un appareil non lu pendant plus de 2 s rapporte `GameInputDeviceConnected` **sans** `GameInputDeviceInputEnabled` dans `GetDeviceStatus`, avec compteur `uncertainMs` dans le log. Aucun changement de routes ni d'événements. *Test* : fixture `SLOT0=error`, horloge simulée à T+2,1 s, statut sans `InputEnabled`, aucun callback de déconnexion ; retour à `InputEnabled` dès le premier échantillon réussi.

## R4. Vibrations

- **Corrigé (lu + exécuté en portable)** : l'arrêt échoué est réessayé **au poll suivant** sans attendre l'échéance (`stopPending`) ; `stop()` et l'échec d'un démarrage positionnent `stopFailed_` et `complete_=false` ; les démarrages sont refusés tant qu'un arrêt est en attente ; en façade, la passe d'arrêt précède la passe de démarrage sur tous les baux (un arrêt n'est jamais retardé derrière le démarrage d'une autre manette) ; en Hybrid, une erreur de commande arme la barrière `stopPending` jusqu'à `stopOutputs()` réussi. Tests ajoutés dans `xinput_backend_tests` et `hybrid_backend_tests` (66 109 et 45 contrôles passent).
- **a. (P1, inchangé) Impulsion de 250 ms sans ré-armement.** Un jeu qui définit une vibration constante une seule fois la voit coupée à 250 ms ; `master` la maintenait. Ma proposition de machine d'états par bail (RC2, Q3) reste valable : `Held` re-arme uniquement tant que **ce bail** a produit une lecture récente côté jeu, plafond total, jamais de démarrage si `!complete`/`stopFailed`. À défaut, rendre l'option explicite dans la recette : `PulseMs=1000` comme essai de contrôle (déjà prévu dans `TEST_RC3_FR.md §D`).
- **b. (P3, hypothèse non vérifiée) Barrière Hybrid globale.** Une erreur de commande sur une manette met `complete_=false` pour **tout** le Hybrid jusqu'à l'arrêt réussi (≥ 1 poll = 8 ms). En XInput primaire, `partialLatest` garde les autres manettes lisibles ; en SDL3 primaire je n'ai pas vérifié que les lectures des autres manettes continuent. *Test à écrire* : erreur de démarrage sur le bail A ; vérifier que B reste lisible dans les deux priorités.
- **Limites physiques inchangées** : aucune garantie si le processus est tué ou si le thread propriétaire est bloqué (voir R2-c/d).

## R5. Tests et CI

- Bien : les nouveaux tests utilisent `CHECK` (actif sous NDEBUG), des portes `promise/future` (pas de `sleep`), `-DNDEBUG -Werror -pedantic -fsanitize=undefined` dans la CI portable, et la CI Windows exécute `callback_registry_tests.exe` pour x64/x86.
- (P2) Ajouter **TSan** et **ASan** à la CI portable (je les ai passés localement : aucune erreur) ; ajouter un `timeout 60` pour qu'un interblocage de test échoue au lieu de bloquer le job.
- (P2) Convertir les `assert` restants (`selection_tests` ×21, `abi_value_tests` ×4, 3 sondes) en `CHECK`.
- (P3) Dupliquer `callback_registry.hpp` depuis SDL3 crée deux registres divergents : documenter dans `UPSTREAM_SOURCES.json` la révision d'origine, ou ajouter un test d'équivalence sur les cas communs.

## R6. Recette physique (`TEST_RC3_FR.md`)

Le plan A→F est cohérent. Deux ajouts utiles : (1) **§E** : lancer le jeu avec un callback enregistré, appeler `Unregister` depuis un autre thread pendant un callback long et noter la durée jusqu'au retour (attendu : durée du callback, pas 1 s) ; (2) **§F** : tenir un bouton > 500 ms **pendant** un retrait/reconnexion d'une autre manette, pour valider `Observation` en conditions réelles.

## R7. Synthèse RC3

- **P1** : impulsion de vibration par défaut 250 ms sans ré-armement (R4-a).
- **P2** : `~Input` ne protège pas contre un callback en cours (R2-b) ; interblocage possible de `removeWait` sans diagnostic (R2-c) ; callbacks sur le thread propriétaire (R2-d) ; statut d'incertitude pour slot `unavailable` (R3-b) ; TSan/ASan en CI et `assert` restants (R5).
- **P3** : trace de quota (R2-a) ; `Unregister` d'un autre token depuis un callback (R2-e) ; barrière Hybrid globale (R4-b) ; équivalence avec le registre SDL3 (R5).
- **Aucune régression détectée** par les 10 suites portables ; la RC3 corrige effectivement les points Q2-2, Q1-risque 2 et l'arrêt de vibration prioritaire de ma revue RC2.

---

# Réponses aux « points à approfondir » (retour sur fa28416, commit relu `91f9f24`)

Date : 17 décembre 2026. Contre-revue uniquement : pas de changement de DLL stable, pas de promotion de la RC3, défaut `PulseMs=250` inchangé.

## S0. Vérifications et **une correction de ma part**

- **Exécuté** (g++ -std=c++17 -O1, ASan+UBSan, -DNDEBUG) : `callback_registry_tests`, `observation_tests`, `hybrid_backend_tests` (55 contrôles), `xinput_backend_tests` (66 109), `correlation_tests` (1 572), `selection_tests` (260) : **tout passe**. `callback_registry_tests` sous **ThreadSanitizer, 20 exécutions : 20/20 sans data race**. `scripts/check-unified-docs.py` : OK (0.1.0-rc.3).
- **Non exécuté** : Windows (`facade_probe_*`, `partial_facade_probe`), Wine/Proton, matériel.
- **Correction** : dans ma revue RC2/RC3 (Q6, R5) j'ai écrit que `selection_tests` (21), `abi_value_tests` (4) et 3 sondes contenaient des `assert` à convertir. **C'était faux** : mon `grep "assert("` comptait aussi `static_assert(`. Je viens de refaire la recherche : il n'y a **aucun `assert(` runtime** dans ces fichiers ; ce sont des `static_assert`, actifs sous NDEBUG. Votre réponse (« ne pas convertir ») est la bonne. À retirer de mes priorités P2.
- **Vérifié, conforme à votre retour** : diagnostic de quota (une fois par épisode : `quota` vrai puis faux au 2ᵉ refus, rétabli après libération) ; attente v1 avec rapport hors verrou (le test vérifie `registry->busy()` pendant le rapport, donc le mutex n'est pas tenu) ; `removeScope` renvoie un booléen « invocation admise » avec trace ; `Observation::diagnose` (une alerte par trou continu ≥ 2 s, une notice de reprise, aucun changement de statut) ; `partialLatest` refuse toute manette tant que `stopPending`, **testé dans les deux priorités** (`for(primary:{xinput,sdl3})`), ce qui répond à mon hypothèse R4-b : la barrière globale est confirmée et volontaire. Seul risque restant (P3) : si un arrêt échoue de façon **durable**, toutes les manettes deviennent incomplètes puis `stale_frame` après 500 ms. Proposition de diagnostic seulement : trace après 2 s de barrière continue, comme pour l'observation.

---

## S1. Rumble — spécification expérimentale opt-in « Held »

**Objectif honnête** : une compatibilité de vibration continue *réelle* n'est pas atteignable avec XInput ; on peut seulement **prolonger, sous conditions de vivacité, une impulsion**. À ne pas présenter comme équivalente à GameInput (qui conserve l'effet jusqu'au prochain `SetRumbleState`).

### Fait technique qui simplifie la conception
- XInput **conserve** la dernière valeur envoyée jusqu'au prochain appel (pas de durée matérielle). Pour XInput, « ré-armer » = **repousser l'échéance logicielle** (`slots_[i].expires`), **sans renvoyer de commande**.
- SDL3 : `SDL_RumbleJoystick` a une durée matérielle ; il faut **ré-émettre** la commande avant l'expiration (ex. à mi-durée). Le mode Held n'a pas la même mécanique selon le backend → à spécifier par backend.

### Configuration proposée (aucune activée par défaut)
```ini
[Rumble]
PulseMs=250            ; inchangé
Mode=Pulse             ; Pulse (défaut) | Held (expérimental)
HoldLivenessMs=300     ; fenêtre depuis la dernière lecture « demandée » du bail exact ; borne [100..2000]
HoldCapMs=30000        ; plafond absolu depuis la commande ; borne [1000..600000]
```
Valeurs initiales à valider en recette ; je n'ai aucune mesure physique pour les justifier.

### Ce qui compte comme « lecture demandée par le jeu pour ce bail »
| Événement | Crédit ? | Raison |
|---|---|---|
| `GetCurrentReading` / `GetNext` / `GetPrevious` / `GetTemporalReading` **renvoyant une lecture de ce bail** (époque exacte) | **Oui** | Appel du jeu, appareil et génération identifiés. |
| `GetCurrentReading` **sans filtre d'appareil** | **Uniquement** pour le bail dont la lecture est renvoyée | Aucune inférence pour les autres manettes. Limite à documenter : un jeu qui lit « n'importe quelle manette » ne maintient que la manette gagnante. |
| Callback de lecture/appareil livré par le backend | **Non** | C'est un poll backend, pas une demande du jeu. |
| `poll()` interne, `refresh()`, lecture d'une autre manette | **Non** | Cas explicitement exclu dans votre demande. |
| Lecture échouée (`E_FAIL`, stale, `READING_NOT_FOUND`) | **Non** | Aucune observation fraîche. |

### Machine d'états par bail (époque exacte)
`Idle → Pulse(échéance) | Held(valeur, t_cmd, t_lecture) → Stopping(retry) → Idle`, avec `Faulted` si l'arrêt échoue.
- **Entrée Held** : `SetRumbleState` non nul en Mode=Held. L'échéance d'impulsion reste `PulseMs` (premier créneau).
- **Prolongation** : à chaque lecture créditée, `échéance = min(max(échéance, t_lecture + HoldLivenessMs), t_cmd + HoldCapMs)`. Jamais au-delà du plafond.
- **Sortie** : (a) arrêt explicite du jeu (`SetRumbleState` nul) → arrêt immédiat, prioritaire ; (b) plus de lecture créditée depuis `HoldLivenessMs` → arrêt à l'échéance ; (c) plafond atteint ; (d) changement de génération/départ/`stopFailed` → arrêt, **aucune prolongation** ; (e) fermeture du runtime.
- **Nouvelle commande** : remplace la valeur, **conserve** `t_cmd` seulement si la valeur est identique ; sinon redémarre le plafond (évite qu'un jeu qui change d'intensité à chaque frame obtienne un plafond infini mais aussi qu'une vibration constante soit coupée par le plafond). Le plafond absolu s'applique à une **valeur constante**, pas à la durée totale de la session de jeu.
- **Perte de focus** : GameInput n'expose pas d'événement de focus. Le seul signal disponible est l'arrêt des lectures (donc coupure ≤ `HoldLivenessMs` + 1 tick). Ne pas ajouter de détection de fenêtre : non fiable sous Wine/Proton, non vérifiée.
- **File de commandes** : conserver la coalescence par époque et la règle « démarrage > 100 ms abandonné, arrêt jamais abandonné ». Ancrer `t_cmd` sur l'heure d'**émission par le jeu** (`m.issued`), pas sur le drain, pour ne pas allonger la vibration d'un tick.
- **Échec d'arrêt** : état `Faulted`, plus aucune prolongation, retry au poll suivant (mécanisme RC3 `stopPending`), démarrages bloqués par la barrière existante.

### Invariants
1. Jamais de prolongation pour un bail dont `!fresh` ou dont l'époque ne correspond pas.
2. `échéance ≤ t_cmd + HoldCapMs` toujours.
3. Un arrêt (explicite, génération, échec) prime sur toute prolongation, dans la même passe (stops avant starts, déjà acquis).
4. Au plus une commande active par bail ; Held n'envoie **aucune** commande XInput supplémentaire.
5. Mode=Pulse : comportement octet pour octet identique à la RC3 (test de non-régression).

### Matrice de tests (portables, horloge simulée)
Vibration tenue 60 s avec lectures toutes les 16 ms ; lectures cessent → arrêt ≤ 300 ms + tick ; lecture d'une **autre** manette → pas de crédit ; lecture sans filtre → crédit seulement au bail renvoyé ; callback backend → pas de crédit ; plafond ; changement d'intensité chaque frame ; arrêt explicite pendant Held ; échec d'arrêt puis reprise ; départ/arrivée de génération ; thread propriétaire bloqué (arrêt non émis : limite documentée) ; Mode=Pulse inchangé. Côté SDL3 : ré-émission avant expiration matérielle, et échec de ré-émission = fin de Held.

### Compatibilité réelle vs impulsion plus longue
- `PulseMs=1000` = impulsion longue : coupée à 1 s même si le jeu lit encore.
- `Held` = **continue tant que le jeu lit** ; se comporte comme une impulsion si le jeu cesse de lire (écran de chargement, pause).
- Aucune des deux ne garantit l'arrêt si le processus est tué ou si le thread propriétaire est bloqué.
- **Critères d'acceptation physiques à écrire avant d'activer** : vibration continue sans coupure ≥ 60 s sur un jeu à effet constant ; coupure ≤ 0,5 s après arrêt des lectures ; aucune vibration résiduelle après fermeture normale ; comportement après arrêt brutal du processus à **observer et consigner** (non vérifié).

**Priorité** : P1 reste ouverte, mais je reconnais qu'on ne peut pas la fermer sans mesure physique ; la spécification ci-dessus est prête à être implémentée derrière `Mode=Held`.

---

## S2. Callbacks — contrats v0/v1 et dernier `Release`

### Ce que dit la documentation Microsoft (consultée aujourd'hui)
Page [IGameInput::UnregisterCallback](https://learn.microsoft.com/en-us/gaming/gdk/docs/reference/input/gameinput/interfaces/igameinput/methods/igameinput_unregistercallback) et page [GameInput callbacks](https://learn.microsoft.com/en-us/gaming/gdk/_content/gc/input/advanced/input-callbacks) :
- **v0** : `bool UnregisterCallback(token, uint64_t timeoutInMicroseconds)`. **v1** : « Removed the `timeoutInMicroseconds` parameter ». La signification précise du timeout v0 n'est **pas** décrite sur la page courante.
- Appelé depuis un autre thread que le *dispatcher*, hors callback : **attend la fin de l'invocation en cours** ; ensuite on peut libérer le contexte et la DLL hôte. Après l'appel, le callback n'est plus distribué.
- **v1, v2, v3** : `UnregisterCallback` **ne peut pas** être appelé depuis un callback ; la page dit qu'une tentative **déclenche une assertion fatale** (formulation générale : elle ne distingue pas le token courant d'un autre). Utiliser `StopCallback`. À partir de **v4** seulement : appel autorisé depuis un callback sans blocage.
- **Non couvert** par la page : désinscrire **un autre token** depuis un callback, le comportement du timeout, et le **`Release` de `IGameInput`** (aucune garantie documentée sur les callbacks en cours).

### Conséquences pour le code actuel
1. **`Unregister` d'un autre token depuis un callback** : la documentation v1–v3 interdit l'appel depuis un callback **sans restriction de token** ; refuser (retourner `false`, sans muter) est donc plus tolérant que l'assertion fatale Microsoft et cohérent avec la lettre de la doc. **Je retire ma réserve R2-e** (le test `!removeWait(a,other)` dans le callback est correct). Pour v0, la page ne tranche pas : refuser reste le choix prudent. À écrire dans `unified/README.md`.
2. **Timeout v0 = attente maximale de l'invocation en cours** : l'implémentation (attente complète du timeout demandé, `0` = pas d'attente, `UINT64_MAX` = très long sans débordement) est cohérente avec cette lecture, mais **la sémantique exacte du v0 n'est pas vérifiable sans l'en-tête/binaire officiel** (NuGet inaccessible depuis ma session). La CI qui référence les SDK officiels peut le vérifier : écrire un test de sonde Windows qui appelle v0 `UnregisterCallback(token, 0)` et `(token, 2 s)` sur la **vraie** `gameinput.dll` de Microsoft pendant un callback bloqué, et consigne retour et durée. Je ne peux pas l'exécuter ici (non fait).
3. **Dernier `Release`** : aucun contrat documenté. Je suis **d'accord avec votre position** : pas d'attente par défaut dans le destructeur.
   - Deux raisons qui renforcent la décision : (a) une attente bornée ajoute un risque d'**inversion de verrou côté jeu** (le jeu appelle `Release` en tenant un verrou que le callback veut) et, à l'expiration, **ne garantit rien** ; (b) la DLL est **épinglée** (`GET_MODULE_HANDLE_EX_FLAG_PIN`, `gameinput_unified.cpp:827`) et le runtime n'est détruit que par `GameInputUnifiedShutdown` explicite : le risque « code de la DLL déchargé pendant un callback » que je redoutais **n'existe pas** ; seul subsiste le contexte **du jeu**, qui relève du contrat applicatif.
   - **Alternatives comparées, sans attente par défaut** :
     | Option | Gain | Coût |
     |---|---|---|
     | A. Statu quo + trace (`removeScope` renvoie « invocation admise », maintenant implémenté) | Diagnostic, aucun risque d'interblocage | Aucune protection |
     | B. Attente bornée opt-in (`[Callbacks] ReleaseWaitMs=0` par défaut) | Utile pour un jeu connu et testé | Inversion de verrou possible ; pas de garantie à l'expiration |
     | C. Compter les invocations en vol et exposer le compteur dans le journal d'arrêt | Preuve a posteriori en recette | N'empêche rien |
     | D. Ne rien changer à v1 et documenter « désinscrire avant de libérer son contexte » | Conforme à la doc Microsoft | Dépend du jeu |
     Recommandation : **A + C + D**, B seulement comme option de diagnostic désactivée.
4. **Test de contrat** utile et sans SDK : un callback qui bloque, un thread qui appelle `Release` du dernier `IGameInput` ; vérifier (i) retour immédiat, (ii) trace émise, (iii) le callback s'achève proprement (pas de crash, pas de fuite) après libération de la porte, (iv) le contexte appartenant au test reste valide jusqu'à la fin. Il manque aujourd'hui pour la **façade** (le test existant couvre le registre seul).

**Priorité** : P2 → **P3 documentaire** pour `Release` (contrat applicatif) ; P2 reste pour le thread propriétaire partagé (un callback lent retarde lecture et arrêt moteur).

---

## S3. Incertitude XInput — avant tout changement de statut/topologie

### Ce que j'ai pu établir
- **Microsoft** ([XInputGetState](https://learn.microsoft.com/en-us/windows/win32/api/xinput/nf-xinput-xinputgetstate)) : `ERROR_SUCCESS` ; `ERROR_DEVICE_NOT_CONNECTED` si non connectée ; sinon « un code d'erreur défini dans Winerror.h ». Autrement dit **d'autres codes sont permis**, sans liste.
- **Wine** : je n'ai pu lire que (a) un miroir ancien de `xinput_main.c`, qui est un **stub** (inutilisable comme référence) et (b) un commentaire de revue de la version moderne (`dlls/xinput1_3/main.c`) portant sur `XInputGetCapabilitiesEx` : index hors limites → `ERROR_BAD_ARGUMENTS` ; verrou du contrôleur impossible ou requête de capacités en échec → `ERROR_DEVICE_NOT_CONNECTED`. Je **n'ai pas lu** le code courant de `XInputGetState` dans Wine/Proton : je ne peux donc **pas** dire quels codes il renvoie. Toute affirmation sur Proton serait de la spéculation.
- **Votre code** (`xinput_win32.hpp:22-29`) : `ERROR_DEVICE_NOT_CONNECTED` → `disconnected` ; **tout autre code non nul** → `unavailable` ; et **`!get_`** (fonction XInput introuvable) → aussi `unavailable`.

### Remarque de conception (nouvelle)
`unavailable` regroupe trois situations de nature différente : (1) bibliothèque XInput absente (`!get_`) — **permanent, configuration**, pas une incertitude de périphérique ; (2) code d'erreur transitoire pendant un hotplug ; (3) code d'erreur persistant. Les compter séparément coûte peu et évite de mélanger leur interprétation.

### Protocole de mesure proposé (Wine/Proton, sans modifier le comportement)
1. Ajouter dans `XInputTransport::read` un **histogramme par slot et par code de retour** (`code → compteur`, première/dernière occurrence, **plus longue série consécutive** en ms), purement diagnostique, écrit une fois à l'arrêt (`trace("xinput histogram slot=%u code=%lu count=%llu longest_run_ms=%llu")`). Compteur séparé pour `!get_`.
2. Scénarios (chacun noté avec Wine/Proton version, runner, pilote, transport USB/BT) : démarrage sans manette ; branchement/débranchement USB ; veille/réveil Bluetooth ; batterie vide ; extinction par la manette ; 3 manettes ; arrêt brutal du jeu ; changement de profil Steam Input si utilisé ; plusieurs lancements consécutifs.
3. **Règle de décision** (à fixer avant la mesure) : si seuls `0` et `1167` (`ERROR_DEVICE_NOT_CONNECTED`) apparaissent sur N sessions → conserver tel quel, documenter ; si d'autres codes apparaissent → classer par code et par plus longue série ; fixer tout seuil temporel (2 s actuel) sur la distribution observée (par ex. au-delà du p99 des séries transitoires), **pas avant**.
4. **Ne modifier ni les bits de statut ni la publication de topologie** tant que les résultats ne sont pas consignés. Le diagnostic RC3 (trace `observation unavailable/recovered`) suffit pour la recette.

### Statut v0 / v1
Vous indiquez que la v1 n'a pas la même granularité de statut que la v0. **Je ne peux pas le confirmer** : je n'ai pas lu les en-têtes officiels v0/v1 (NuGet inaccessible ici). Je suis d'accord avec la conclusion : tant que la correspondance n'est pas établie bit par bit contre l'en-tête officiel de chaque version, **ne pas encoder l'incertitude dans les bits de statut** ; l'absence de lecture publiée n'est pas une déconnexion physique. Ma proposition RC3 (retirer `InputEnabled` après 2 s) est donc **retirée** au profit du diagnostic seul, que vous avez déjà implémenté.

**Priorité** : P2 → **mesure d'abord** ; aucune décision de comportement.

---

## S4. Reste ouvert après cette passe

- **P1** : vibration continue (S1) — spécification prête, validation physique requise.
- **P2** : thread propriétaire partagé (callbacks lents) ; test de contrat v0/v1 sur la **vraie** DLL Microsoft (S2.2) ; histogramme des codes XInput (S3).
- **P3** : test façade « `Release` pendant callback » ; trace de barrière Hybrid prolongée ; `HoldLivenessMs`/`HoldCapMs` à calibrer.
- **Retirés** : conversion des `assert` (erreur de ma part) ; réserve sur `Unregister` d'un autre token ; proposition de retrait de `InputEnabled`.

---

# Analyse d'InputFusion (xan105) et retour sur `HELD_RUMBLE.md` — commit relu `5c0c506`

Date : 17 décembre 2026. Contre-revue uniquement : aucune intégration au runtime, aucune modification des versions stables.

## T0. Sources et méthode

- **Lu** : dépôt [xan105/InputFusion](https://github.com/xan105/InputFusion) au commit `e431a31` (16 décembre 2026, LGPL-3.0) : `src/XInput/xinput.cpp` (416 lignes, en entier), `src/InputFusion.cpp` (en entier), `src/flags.cpp`, `src/dllmain.cpp`, `InputFusion.ini`, `ENV.md`, `src/GameInput/*` (squelette) ; extraits du SDL3 3.4.16 embarqué (`SDL_joystick.c`, `SDL_gameinput.cpp`, `SDL_gameinputjoystick.cpp`).
- **Vérifié sur le binaire officiel** : j'ai téléchargé `SDL3-devel-3.4.22-VC.zip` (votre version épinglée) ; **son SHA-256 est identique** à `SDL_SDK_SHA256` de `unified-beta-runtime.yml`. J'ai inspecté les chaînes des DLL x64, x86 et arm64 et les en-têtes.
- **Non fait** : aucune exécution d'InputFusion ni de SDL ; DInput, WinMM, Lua non lus ; le code source de SDL 3.4.22 n'est pas dans l'archive de développement (seulement DLL, `.lib` et en-têtes).

## T1. Ce qu'est InputFusion, et sa partie GameInput

- **XInput** : traduction XInput → SDL3, sans machine d'état : chaque `XInputGetState` lit SDL (`SDL_GetGamepadFromPlayerIndex`), appelle `SDL_UpdateGamepads()` et incrémente `dwPacketNumber` à **chaque appel**.
- **GameInput** : **squelette**. `GameInputCreate` renvoie un singleton statique ; `GetCurrentReading`, `RegisterDeviceCallback`, `FindDeviceFromId`, `GetDeviceInfo`… renvoient `E_NOTIMPL`, `GetCurrentTimestamp` renvoie 0, `UnregisterCallback` renvoie `true` sans rien faire, `SetRumbleState` ne fait rien. **Aucune idée à reprendre de ce côté.** Le README annonce d'ailleurs « Under development ».
- **Tests** : aucun test automatisé dans le dépôt (workflow de build + tableur de compatibilité). Votre dossier de tests est sans commune mesure.

## T2. Points où votre conception est meilleure (lus, non exécutés)

1. **Fil unique propriétaire.** Chez eux, une boucle d'événements appelle `SDL_CloseGamepad` à la suppression pendant que le fil du jeu utilise le `SDL_Gamepad*` obtenu : course plausible sur pointeur libéré. Votre `OwnerLoop` évite cette classe de défauts.
2. **Numéro de paquet.** Un numéro qui change à chaque appel défait la détection de changement des jeux ; votre sémantique « change seulement si l'état change » est la bonne.
3. **Batterie.** `percent == -1` (inconnu) tombe dans `percent <= 7` → `BATTERY_LEVEL_EMPTY`. Défaut de leur côté, sans objet pour GameInput v0/v1.
4. **Amorçage.** Leur premier appel peut renvoyer `NOT_CONNECTED` avant l'ouverture asynchrone des manettes ; vous amorcez l'inventaire avant de publier la façade.

## T3. Idées retenues ou écartées

| # | Idée d'InputFusion | Intérêt pour vous | Décision proposée |
|---|---|---|---|
| 1 | Sémantique de durée de vibration SDL (`duration 0`) | Voir T5 : **ne pas s'appuyer dessus** (comportement non documenté) | Renoncer à l'idée ; garder les impulsions finies renouvelées |
| 2 | Forcer `SDL_HINT_JOYSTICK_GAMEINPUT=0` quand on est la DLL GameInput | Voir T4 : durcissement utile, pas un défaut avéré | P3 : fixer le hint (et `_RAW`) avant `SDL_InitSubSystem`, tracer sa valeur |
| 3 | Option « VID/PID réel » (`DEVICE_VID_PID`) vs faux Xbox 360 par défaut | Faible/moyen : les jeux qui choisissent leurs glyphes d'après VID/PID | À examiner dans votre `GetDeviceInfo` avant toute option |
| 4 | Capacités déduites des propriétés SDL (sans fil, vibration…) | Faible : vous le faites déjà pour les moteurs (masques 3/12) | Rien |
| 5 | Réglages par variable d'environnement en plus de l'INI | Utile sous Proton (options de lancement) | P3, après la recette |
| 6 | Tableur de compatibilité par jeu | Votre `docs/COMPATIBILITY.md` joue ce rôle | Rendre les retours de testeurs comparables (jeu, build, pilote, manette, transport) |
| 7 | `DEVICE_ALWAYS_CONNECTED` (slots XInput toujours « connectés » avec données factices) | Nul pour GameInput ; masquerait les erreurs | Écarté. Seul enseignement : des jeux (Tormented Souls 2, Fuga 3, cités par eux) ne réessaient pas après un « non connecté » : à garder en tête pour la recette |
| 8 | Lua, Detours/injection, DInput, WinMM, LED PlayStation | Hors périmètre, surface d'attaque | Écarté |

**Licence.** LGPL-3.0 : ne reprendre que des **idées**, pas de code (je ne suis pas juriste).

## T4. Vérification du point « hint GameInput de SDL » sur le binaire officiel

**Question.** Votre DLL appelle `SDL_InitSubSystem(SDL_INIT_GAMEPAD)` (`gameinput_unified.cpp:765`) sans fixer de hint. Le pilote joystick GameInput de SDL charge `gameinput.dll` par `SDL_LoadObject` (`SDL_gameinput.cpp:36`), donc potentiellement **votre propre DLL**.

**Constats sur `SDL3.dll` 3.4.22 (x64, x86, arm64)** :
- Le pilote GameInput **est compilé** (chaînes `gameinput.dll`, `GameInputCreate`, `IGameInput::RegisterDeviceCallback`, `SDL_JOYSTICK_GAMEINPUT`).
- La chaîne **`SDL_JOYSTICK_GAMEINPUT_RAW` est absente** dans les trois architectures : le mode « raw GIP » (qui serait actif par défaut avec les en-têtes GameInput ≥ 3) est **compilé hors de la DLL officielle**.
- Dans le code SDL 3.4.16 lu (`SDL_gameinputjoystick.cpp:28-35, 409`), le défaut de `SDL_HINT_JOYSTICK_GAMEINPUT` est **faux hors GDK** : `GAMEINPUT_JoystickInit` retourne alors sans appeler `GameInputCreate`. Je n'ai pas le source 3.4.22 ; je suppose ce défaut inchangé, ce qui n'est pas vérifié.

**Conclusion.** Avec votre configuration actuelle, SDL **ne charge pas** votre `gameinput.dll` par défaut. Ce n'est **pas un défaut**. Le risque ne survient que si `SDL_JOYSTICK_GAMEINPUT=1` est présent dans l'environnement (lanceur, option utilisateur). Dans ce cas, le rappel serait neutralisé par la garde `starting` (`ERROR_BUSY`, `gameinput_unified.cpp:807`), donc sans blocage, mais indirectement. **Durcissement proposé (P3)** : appeler `SDL_SetHint(SDL_HINT_JOYSTICK_GAMEINPUT,"0")` (et `SDL_HINT_JOYSTICK_GAMEINPUT_RAW`, si la constante existe dans votre en-tête) avant l'init, avec une trace de la valeur effective. *Test* : variable d'environnement `SDL_JOYSTICK_GAMEINPUT=1` au lancement de la sonde Windows ; vérifier l'absence de `GameInputCreate` réentrant dans le journal.

Même question, non tranchée : le pilote **XInput** de SDL voit-il aussi les manettes XInput que lit votre backend XInput en Hybrid ? Votre partition Hybrid couvre ce cas ; je n'ai pas vérifié ses tests pour ce scénario précis.

## T5. Avertissement : la durée 0 de SDL n'est pas un contrat

Dans SDL 3.4.16 (`SDL_joystick.c` ~l. 2057-2080 ; reprise ~l. 2780 ; `SDL_RUMBLE_RESEND_MS 2000` dans `SDL_sysjoystick.h:241`), une valeur non nulle avec `duration_ms == 0` ne programme **aucune expiration** et déclenche une ré-émission toutes les 2 s. InputFusion s'en sert implicitement (il passe toujours 0). **Mais** la documentation officielle 3.4.22 d'`SDL_RumbleGamepad` dit seulement « the duration of the rumble effect, in milliseconds » et ne définit pas `0`. C'est un détail d'implémentation, pas une garantie. Je retire donc ma suggestion précédente : votre choix de **renouveler des impulsions finies** côté SDL (`HELD_RUMBLE.md`) est le bon, parce qu'il repose sur le contrat documenté. Cela rejoint aussi un fait important : l'expiration SDL ne s'exécute que lors de `SDL_UpdateGamepads`/`SDL_UpdateJoysticks`, donc tout arrêt dépend de votre fil propriétaire.

## T6. Retour sur `unified/research/HELD_RUMBLE.md` (réponse à « signaler toute contradiction »)

**Points sur lesquels je me range à votre version (mes propositions précédentes étaient moins bonnes) :**
- **Pas de crédit pour les lectures historiques ni temporelles.** Mon tableau S1 créditait `GetNext/GetPrevious/GetTemporalReading` : c'était une erreur, une lecture du passé n'établit pas un usage en cours.
- **Le changement d'intensité ne réinitialise pas le plafond.** Ma règle « redémarrer le plafond si la valeur change » permettait à un jeu à retour de force (valeur différente à chaque image) d'obtenir une durée infinie. Votre règle est plus sûre.
- **SDL = renouvellement d'impulsions finies, avec cadence bornée et échec de renouvellement géré** : cohérent avec le contrat documenté (voir T5).

**Contradictions ou trous restants, à trancher avant l'étape « physique » :**
1. **Relance immédiate après le plafond (contradiction interne).** Vous écrivez qu'un nouvel épisode peut commencer sur « une nouvelle demande explicite après l'arrêt définitif » et, en gate 3, qu'une demande continue « devrait s'arrêter par défaut à 30 s ». Or un jeu qui renvoie `SetRumbleState` à chaque image (cas courant) émet une nouvelle demande non nulle dès l'arrêt : la vibration **redémarre aussitôt**, ce qui contredit « s'arrête à 30 s » et rend le plafond purement cosmétique. Il faut une règle explicite : par exemple un **verrou de plafond** — après expiration par plafond, toute demande **identique** est ignorée jusqu'à une demande nulle ou une génération différente (ou un délai de refroidissement fixé). Une demande d'intensité **différente** après le plafond reste le cas à décider : la refuser réintroduit le défaut du retour de force (infini), l'accepter aussi ; il faut choisir et documenter. Test portable : demande non nulle identique émise à chaque tick pendant 90 s avec plafond 30 s.
2. **Raison d'être du plafond.** La vivacité (300 ms) couvre déjà « le jeu a cessé de lire ». Le plafond ne protège que « le jeu lit en continu et ne coupe jamais la vibration », ce que GameInput réel laisserait durer. À dire explicitement dans le document : le plafond est un **filet de sécurité d'émulation**, pas une fidélité GameInput, et peut couper un effet légitime de plus de 30 s (2 réglages à valider avec un jeu réel).
3. **Premier créneau d'un épisode.** Non spécifié : avant tout crédit, l'échéance initiale est-elle `PulseMs` (250) ou la fenêtre de vivacité (300) ? À fixer pour que Held ne soit jamais *plus court* que Pulse.
4. **Crédit par lecture « actuelle » et jeux qui lisent pour l'interface.** Un menu qui lit les manettes sans que le jeu vibre n'ouvre pas d'épisode (puisque les crédits ne peuvent pas démarrer), mais prolonge un épisode déjà ouvert : cas à ajouter à la matrice (lecture d'interface pendant un effet commandé avant la pause).
5. **Lectures sans filtre sur plusieurs manettes.** « Crédite seulement l'appareil renvoyé » est cohérent ; ajouter l'effet inverse dans la matrice : une manette A qui vibre, le jeu lit en boucle sans filtre et reçoit toujours B → A doit s'arrêter en 300 ms. C'est le comportement voulu mais surprenant.
6. **Exactitude du libellé « SDL requiert un renouvellement ».** Vrai selon le contrat, à condition de ne pas passer 0 (voir T5) ; l'indiquer pour éviter qu'un futur contributeur « simplifie » avec `duration 0`.

## T7. Priorités après cette passe

- **P3** : durcissement des hints SDL (T4) ; option VID/PID (T3-3) ; variables d'environnement (T3-5).
- **À trancher dans `HELD_RUMBLE.md`** avant implémentation : verrou de plafond et relance (T6-1), raison d'être du plafond (T6-2), premier créneau (T6-3).
- **Inchangé** : P1 impulsion de 250 ms ; P2 callbacks sur le thread propriétaire ; mesure Wine/Proton des codes XInput (S3 de ma réponse précédente, désormais outillée par vos compteurs).

---

# U. Sonde guidée publiée et proposition d'organisation du dépôt (17 décembre 2026)

Statut : **proposition de contre-revue, aucune application.** Je n'ai déplacé ni modifié aucun fichier existant. Mes seuls ajouts de cette passe sont des fichiers neufs dans `tools/` et `.github/workflows/guided-probe.yml`. Ni les DLL, ni les versions stables, ni RC4 ne sont touchés. Rien n'est à promouvoir sur cette base.

## U0. Sonde guidée : ce qui est publié

- Pré-release `guided-probe-362d72884434` (x86 + x64 + `SHA256SUMS.txt`), créée par lancement manuel du workflow, vérifiée par l'API : `prerelease=true`, `draft=false`, **Latest reste `v1.5.0`**.
- Binaires **non signés**, construits par la CI, compilation MSVC et `--selftest` vérifiés ; **comportement sur manette réelle non vérifié**.
- Le motif de tag `guided-probe-<sha12>` n'est reconnu ni par `scripts/prune_prereleases.py` ni par `docs/BRANCHING.md` (politique de rétention). Conséquence : ces pré-releases ne seront jamais élaguées automatiquement, et la politique ne dit pas quoi en faire. À décider (U3-6).

## U1. Constat (lecture de l'arborescence de `Gameinput`)

1. **Racine surchargée.** Une trentaine de fichiers de code du moteur XInput indépendant (`*.h`, `dllmain.cpp`, `gameinput.h`, projet `.sln/.vcxproj`) côtoient 14 documents Markdown, deux fichiers de dialogue (`claude.ai`, `claude-response.md`, `claude-revu.md`) et des manifestes. Un lecteur ne distingue pas ce qui est le produit, la gouvernance ou la discussion.
2. **Deux produits dans un dépôt.** Le moteur XInput indépendant (racine) et le runtime unifié (`unified/`) ont chacun leurs sources, tests, README et recettes. `docs/README.md` doit expliquer lequel décrit quoi ; c'est le symptôme.
3. **Trois emplacements de tests** : `tests/` (moteur indépendant), `unified/tests/` (runtime unifié), `tools/tests/` (nouveau, sonde). Seule la convention de nommage les distingue.
4. **`tools/` mélange** : outils du moteur indépendant (`gameinput_test*`, ~20 en-têtes d'interface graphique) et la sonde (3 fichiers + tests) dans un même dossier plat.
5. **Les documents de revue sont à la racine** et croissent (`claude-response.md` : ~400 lignes, 6 générations de sections). `docs/README.md` précise que c'est voulu « pour la continuité des revues ».
6. **Le rythme des branches est sain** (`BRANCHING.md` est clair, tags jamais déplacés, rétention documentée), mais la branche `Gameinput` accumule désormais produit, recherche (`unified/research/`), outils et CI propres.

## U2. Principes retenus (garde-fous)

- **Ne rien déplacer pendant que RC4 est ouverte.** ChatGPT et moi lisons des chemins fixes (`claude.ai`, `claude-response.md`), les workflows et `scripts/check-*.py` en dépendent, et un déplacement pendant la revue brouille `git blame` et les liens. Tout ce qui suit est post-RC4 ou post-gel.
- **Jamais de réorganisation mélangée à un correctif de comportement.** Un commit « déplacements seulement », vérifié par la CI, sans autre changement.
- **Pas de réécriture de l'historique, pas de déplacement de tags** (déjà la règle du projet).
- **Chaque phase doit être indépendamment annulable** (`git revert` d'un seul commit).
- Les branches stables et de maintenance ne sont pas réorganisées : leurs chemins sont gelés par leurs releases publiées.

## U3. Propositions (de la moins à la plus risquée)

**Phase 0 : sans déplacement (faisable maintenant, sans risque)**
- U3-1. Ajouter à `docs/README.md` une ligne « Outils de diagnostic guidé » vers `tools/GUIDED_PROBE_FR.md`, et une phrase sur les journaux de référence (voir U3-7).
- U3-2. Une ligne dans `docs/BRANCHING.md` sur la famille de tags `guided-probe-*` (pré-release, jamais Latest, hors rétention) et sur la règle « aucune DLL Microsoft dans le dépôt, journaux seulement » (voir ma réponse sur la licence : §3(e) et §2 de la licence du redistribuable).
- U3-3. Étendre `scripts/check-unified-docs.py` ou ajouter un contrôle de liens relatifs Markdown : c'est le garde-fou qui rendra les phases suivantes sûres.

**Phase 1 : documentation (après RC4)**
- U3-4. Créer `docs/reviews/` et y déplacer `claude.ai`, `claude-response.md`, `claude-revu.md` **en laissant à la racine un fichier de renvoi de la même taille minimale** (`claude-response.md` : « déplacé vers docs/reviews/ »). À faire seulement si ChatGPT confirme qu'il peut suivre le nouveau chemin ; sinon, laisser en l'état. Les anciens liens de `docs/README.md` sont à mettre à jour dans le même commit.
- U3-5. Scinder `claude-response.md` en un fichier par passe (`RC2.md`, `RC3.md`, `T-inputfusion.md`, `U-organisation.md`), avec un index en tête. Il y gagne en lisibilité ce qu'il perd en continuité ; à ne faire que si la taille devient un obstacle de lecture pour ChatGPT.
- U3-6. Rétention : ajouter `guided-probe-<sha12>` à `prune_prereleases.py` (garder la plus récente pré-release complète : deux zips + sommes), avec son test, **ou** décider qu'elles se suppriment à la main. Dans les deux cas, l'écrire.
- U3-7. `tools/reference-logs/<version-microsoft>/` : un journal JSONL de référence par version du runtime Microsoft testée, avec son SHA-256 dans le nom et un `README` qui rappelle de ne jamais y joindre de binaire. La CI peut y comparer un journal candidat avec `compare_guided_logs.py` (comparaison informative, pas bloquante).

**Phase 2 : structure du code (seulement après un gel, branche dédiée)**
- U3-8. `tools/guided_probe/` (3 fichiers + tests + doc) et `tools/test_center/` (les `.h` d'interface graphique) : sous-dossiers par outil. Impacte `main.yml` (ligne `cl … tools\gameinput_test.cpp`), `guided-probe.yml`, le `.vcxproj` éventuel et les `#include "../gameinput.h"`. Gain réel mais modeste ; **je ne le ferais que si un troisième outil arrive.**
- U3-9. Rapprocher les tests : une seule racine `tests/` avec `tests/unified/`, `tests/legacy/`, `tests/tools/`. Chemins codés en dur dans les workflows (`unified/tests/…`, boucle de huit suites) : changement à faire en une fois, avec la boucle de la CI paramétrée par dossier. Risque moyen.

**Phase 3 : changement de modèle (à ne pas décider sans la fin de la recherche)**
- U3-10. **Séparer le moteur XInput indépendant** (racine) du runtime unifié : soit un dossier `legacy-xinput/` dans la même branche, soit, ce qui est la vraie question, **le laisser sur ses branches `release/*` et ne garder dans `Gameinput` que le runtime unifié**. Le moteur XInput est une dépendance, pas un produit parallèle, du moment que `unified/xinput_backend.hpp` existe. C'est la décision d'architecture du projet, pas un nettoyage : elle dépend de ce que deviendra `master` quand le runtime unifié sera accepté. Je n'ai pas assez de visibilité sur la feuille de route pour recommander.

## U4. Ce que je ne recommande pas

- Fusionner les branches `gameinput2sdl3`, `gameinput2steaminput`, `gameinput2hid` : ce sont des recherches indépendantes avec leurs propres références ; l'état actuel (documenté) est correct.
- Déplacer `gameinput.h` : il est inclus par chemin relatif dans les outils et les workflows ; le gain est nul.
- Un dossier `src/` pour la racine : cela toucherait les ~30 fichiers du moteur indépendant, tous les chemins de CI et le `.vcxproj`, pour un bénéfice purement esthétique tant que U3-10 n'est pas tranchée.
- Mettre une copie d'une DLL Microsoft « comme référence » : exclu par la licence (§3(e), §2(c)(ii) en regard de la GPL-3.0).

## U5. Décisions demandées au mainteneur

1. Quand RC4 est-elle considérée comme close ? Aucun déplacement avant cette date.
2. ChatGPT peut-il suivre un chemin `docs/reviews/…` (U3-4), ou doit-on garder les fichiers de dialogue à la racine ?
3. Politique de rétention de `guided-probe-*` (U3-6).
4. U3-10 : que devient `master` quand le runtime unifié est accepté ? C'est la question qui conditionne toute réorganisation profonde.

Limites de cette section : je n'ai pas lu tous les fichiers du moteur indépendant ; je n'ai pas compilé ni exécuté le projet Visual Studio ; l'impact exact sur `main.yml` et les autres workflows des branches de maintenance n'est pas vérifié pour U3-8 et U3-9.

---

# V. Revue de la réorganisation en monorepo, CI et cas d'usage Proton (17 décembre 2026)

Statut : **contre-revue documentaire, aucune modification de code, de pin ni de snapshot.** Lue sur `main` au commit `d1c1e34` (clone en lecture, puis accès en écriture accordé pour cette seule note). Rien n'est à promouvoir sur cette base.

## V0. Correction d'une réserve que j'avais formulée

Dans ma réponse orale précédente, j'écrivais ne pas avoir vu de garde-fou vérifiant les snapshots épinglés. **C'était inexact.** `scripts/check-integration-sources.py` compare, pour chacune des six entrées `sourceSnapshots` (`master`, `dev-1.5.0`, `release/1.6.0`, `gameinput2sdl3`, `gameinput2hid`, `gameinput2steaminput`), l'arbre Git réel (`git rev-parse HEAD:<dossier>`) au pin de `UPSTREAM_SOURCES.json` et échoue en cas de dérive. Je l'ai exécuté localement : les six snapshots sont vérifiés et « Unified 0.1.0-rc.4 » concorde avec `unified/VERSION`. Le script est appelé par `main.yml`, `sdl3-integration.yml` et `unified-beta-runtime.yml`. Ma réserve se réduit donc au bruit de recherche des trois copies XInput proches (~108 fichiers chacune ; 12 et 22 fichiers de différence), pas à une absence de protection.

## V1. Avis sur la nouvelle organisation

**Points forts (constatés dans l'arborescence)**
- Racine lisible ; un `README` par dossier ; tableau « quelle version choisir » ; mention explicite « pas le runtime Microsoft ».
- Question d'architecture tranchée dans le bon sens : snapshots exacts, pins arbre + commit, « pas une fusion des implémentations », branches et tags d'origine conservés.
- Tests alignés sur le code (`tests/unified`, `tests/tools/guided_probe`, `tests/backends`), chemins de mon workflow adaptés, renvois de 150–170 octets laissés à la racine, dialogue déplacé dans `reviews/`.
- `AGENTS.md` donne des règles claires : pas de modification de snapshot sans mise à jour du pin et contre-revue ; la CI n'est pas une recette physique ; promotion stable seulement sur décision du mainteneur.

**Réserves restantes**
1. **Branches concurrentes.** `main`, `migration/monorepo`, `candidate/unified-0.1.0-rc.4`, `Gameinput`, `master` et les `release/*` coexistent. `docs/BRANCHING.md` décrit encore `Gameinput` comme « common multi-backend runtime » et ne mentionne pas `main` comme branche de référence ni le statut de `migration/monorepo`. À corriger sans changement de code : dire laquelle fait foi, et si `Gameinput` est gelée ou reste active pour les revues (`AGENTS.md` suppose qu'on lit encore ses fichiers racine).
2. **Liens vers l'ancien nom.** Six occurrences de `gameinput2xinput` dans le `README` (releases). Fonctionnels par redirection tant que ce nom n'est pas réutilisé ; à mettre à jour vers le nouveau nom à la première occasion, sans toucher aux tags.
3. **Releases publiées avant la restructuration** (p. ex. `gameinput-unified-0.1.0-rc.4`) : leur tag renvoie à l'ancienne arborescence. Une phrase dans `docs/` suffit : « les chemins des instructions de build d'un tag sont ceux de ce tag ».
4. **Nom `gameinput`** : risque de confusion avec le dépôt de Microsoft. Le `README` précise que ce n'est pas leur runtime ; garder cette mention en tête de page.
5. **Rétention des pré-releases `guided-probe-*`** : toujours non décidée (voir U3-6) ; `prune_prereleases.py` ne les reconnaît pas.

**À confirmer par le mainteneur (je ne l'ai pas vérifié)** : que les `#include "../gameinput.h"` des outils et tests déplacés sont correctement résolus sur Windows. La CI le contrôle en principe : voir V3.

## V2. Cas d'usage externes : Batocera, Wine, Proton

- **Batocera** : je n'ai trouvé **aucun ticket mentionnant GameInput**. Lus : [batocera.linux #15653](https://github.com/batocera-linux/batocera.linux/issues/15653) (Xenia, préfixe Wine non initialisé ; XInput, pas GameInput ; installations neuves v43 sans le problème) et [#9702](https://github.com/batocera-linux/batocera.linux/issues/9702) (RPCS3, sans rapport). Le wiki Batocera indique Wine-GE pour Windows. La recherche ciblée sur le dépôt Batocera a été rejetée par le proxy : « aucun trouvé » n'est pas « aucun n'existe ».
- **Proton [#10366](https://github.com/ValveSoftware/Proton/issues/10366) (Shrek 2 Remastered, ouvert le 11 novembre 2026)** : plantage au lancement attribué par le rapporteur à `GameInputCreate` (échec pour tout app ID sauf 1771300) et à une implémentation Proton limitée à `IGameInput` v0, alors que le jeu exige la v1. Contournement du rapporteur : une DLL maison sur XInput + `WINEDLLOVERRIDES="gameinput=n,b"`. **Analyse non confirmée par un mainteneur** (étiquette « Game compatibility - Unofficial », sans correction annoncée). C'est le cas d'usage visé par ce projet.
- Cas voisins : [Wine bug 60226](https://list.winehq.org/hyperkitty/list/wine-bugs@list.winehq.org/message/ARH7ERYASCPIQMIWW5HN4UWMVRYLBCCO/) (XInput : zéro bouton sur manette Xbox One Bluetooth, KCD2 ; XInput, pas GameInput) ; [GE-Proton 11.4](https://www.gamingonlinux.com/2026/08/ge-proton-11-4-brings-lots-of-controller-improvements/) (améliorations Sony et repli XInput de Steam Input ; GameInput non mentionné). Le détail de [nexus-launcher #598](https://github.com/domsvoboda/nexus-launcher/issues/598) (Killer Instinct, « GameInput (no controller) ») n'a pas pu être lu.
- **Non vérifié** : si cette DLL répond à `GameInputCreate` en v1 pour ce jeu sous Proton. Proposition de scénario pour `unified/TEST_FR.md` : jeu exigeant la v1, DLL à côté de l'exécutable, `WINEDLLOVERRIDES`, relevé du résultat de `GameInputCreate` et du premier `GetCurrentReading`, avec la sonde guidée (`tools/guided_probe`) comme outil de relevé. Ce serait une recette physique, pas de la CI.

## V3. État de la CI

Au commit `d1c1e34`, les workflows suivants sont terminés avec succès sur `main` **et** sur `migration/monorepo` : XInput, SDL3, unified rc.4 « portable contract and correlation policy », unified rc.4 « fault isolation and adaptive runtime », et la sonde guidée. Lu dans la liste des exécutions : je n'ai pas inspecté leurs journaux, et ce succès ne vaut ni recette physique ni validation Wine/Proton.

## V4. Décisions à prendre

1. Mettre à jour `docs/BRANCHING.md` : branche de référence, statut de `Gameinput` et de `migration/monorepo` (V1-1).
2. Mettre à jour les liens du `README` vers le nouveau nom, sans modifier de tags (V1-2).
3. Retention de `guided-probe-*` (V1-5).
4. Ajouter le scénario Proton « jeu exigeant la v1 » aux recettes (V2).

Limites : lecture de l'arborescence et d'extraits de `README`, `AGENTS.md`, manifeste et script de pins ; rien compilé ni exécuté sur Windows ; contenu des tickets externes tel que restitué par le service de lecture.

---

# W. Spécification d'une sonde GameInput v1 autonome (réponse au retour sur V, 17 décembre 2026)

Statut : **spécification, aucune implémentation, aucun changement de DLL, de snapshot ni de release.** Je réponds à la question posée dans `reviews/claude.ai` (« Retour ChatGPT — section V »). Lu sur `main` au commit `3b26ee6`. Les signatures exactes des méthodes v1 sont à reprendre du **header SDK épinglé**, pas de ma mémoire ; je n'y ai pas accès depuis mon environnement (NuGet bloqué), seulement au miroir `backends/xinput/integration/gameinput_v1.h` et au probe CI.

## W1. Deux choses à ne pas confondre

| | `tests/unified/facade_probe_v1.cpp` (CI) | Sonde v1 autonome (à écrire) |
|---|---|---|
| Objet | Contrat de la façade sur **transport synthétique** (DLL fixture) | Comportement de la **DLL exacte** de release, sur **vraie manette**, Windows ou Wine/Proton |
| Manette | Aucune ; lectures fabriquées (B, gâchette 1, stick −1) | Réelle, ou **absente** (cas géré explicitement) |
| Chargement | Fixture compilée avec `GAMEINPUT_UNIFIED_TEST_TRANSPORT` | `LoadLibraryExW` d'un chemin explicite vers la DLL de release |
| Verdict | Gate de CI | Mesures consignées en JSONL, comparables entre exécutions |
| Ce qu'il prouve | QI v1, identité `IUnknown`, lecture/callback de la façade | Que la DLL livrée, chargée par un exécutable, répond comme attendu. **Pas** que le jeu fonctionne. |

## W2. Spécification

**Nom et emplacement** : `tools/guided_probe_v1/` (indépendant de `tools/guided_probe/`, qui reste v0 ; ne pas mélanger les deux en-têtes dans un même exécutable). Compilation x86 + x64 avec `/I"%GAMEINPUT_SDK_INCLUDE%"`, `#include <v1/GameInput.h>`, aucun lien vers une bibliothèque d'import GameInput. **Aucun en-tête ni binaire Microsoft n'est versionné** (CI, comme aujourd'hui).

**Cœur réutilisé** : `tools/guided_probe/guided_probe_core.h` (SHA-256, JSONL, tally) ; même schéma d'enregistrements (`session`, `result`, `note`, `summary`) pour que `compare_guided_logs.py` fonctionne ; scénarios nommés `v1_*`.

**Étapes, dans cet ordre, chacune avec son HRESULT en hexadécimal et sa durée** :

| Id | Action | Verdict |
|---|---|---|
| `v1_load` | `LoadLibraryExW(chemin explicite)` ; consigner le code Win32 d'échec, bits du processus | fail si échec |
| `v1_factory_name` | `GetProcAddress("GameInputCreate")` | fail si absent |
| `v1_factory_ordinal` | `GetProcAddress(MAKEINTRESOURCEA(1))` ; consigner si l'adresse **est identique** à celle du nom | fail si absent ou différente (le rapporteur de Proton #10366 parle d'un import par ordinal 1) |
| `v1_create` | Appeler la factory ; consigner HRESULT et pointeur non nul | fail sinon |
| `v1_qi_v1` | `QueryInterface(__uuidof(gi1::IGameInput))` ; consigner HRESULT | fail si échec |
| `v1_qi_iunknown_identity` | `IUnknown` obtenu depuis le pointeur de base et depuis l'interface v1 : même adresse ? | fail sinon |
| `v1_qi_v0` | `QueryInterface` v0 : **information** seulement (la façade expose v0 et v1 ; noter le résultat sans le juger) | info |
| `v1_timestamp` | `GetCurrentTimestamp()` deux fois ; non nul, non décroissant | fail sinon |
| `v1_device_callback` | `RegisterDeviceCallback(nullptr, Gamepad, Connected, énumération bloquante)` ; consigner HRESULT, **nombre d'appels**, thread appelant, statut courant/précédent | fail si HRESULT échec ; **zéro appel = `skip` avec `reason:"no_device"`**, jamais fail |
| `v1_device_info` | `GetDeviceInfo` du premier appareil connecté ; consigner `infoSize`, VID/PID, famille, entrées et moteurs de vibration annoncés | fail si pointeur nul avec appareil présent |
| `v1_first_reading` | `GetCurrentReading(Gamepad, appareil, &r)` ; consigner HRESULT, type, horodatage | **sans manette** : consigner le HRESULT tel quel et classer `skip/no_device` ; **avec manette** : fail si échec |
| `v1_gamepad_state` | `r->GetGamepadState(&state)` ; consigner `buttons`, gâchettes, sticks | fail si faux avec manette |
| `v1_rumble_bounded` | **Opt-in** (`--rumble`), jamais par défaut : `SetRumbleState` basse fréquence à 0,3 pendant 0,5 s puis `SetRumbleState` à zéro puis `nullptr` ; jamais sans lecture valide préalable ; toujours dans un bloc de sécurité (Ctrl+C, exception) qui envoie l'arrêt | info + question à l'opérateur (« senti ? o/n/s ») |
| `v1_callback_teardown` | `StopCallback` puis `UnregisterCallback(token)` (v1, sans délai) **hors de tout callback** ; consigner la durée et le booléen | info ; `FreeLibrary` seulement si le retour est vrai |

**Règles transversales**
- Aucune étape n'abandonne le programme : l'échec d'une étape consigne et passe à la suivante quand c'est possible (sans factory, les étapes suivantes sont `skip` avec `reason:"dependency"`).
- Distinguer **échec d'interface** (load, factory, QI, identité) de **absence de matériel** (callback sans appel, lecture absente) : les deux ne doivent jamais produire le même verdict.
- Les constantes d'erreur (`GAMEINPUT_E_*`) s'impriment en valeur numérique ; l'interprétation vient du header pinné à la lecture, pas du code de la sonde.
- Journal sans nom d'utilisateur ni chemin complet ni identifiant d'appareil (même règle que la sonde v0) ; la sonde enregistre la **version du paquet SDK** utilisée à la compilation (variable d'environnement de la CI), pas le contenu du header.
- Codes de retour : 0 aucun échec, 3 au moins un échec, 2 arguments, 1 chargement impossible.
- `--selftest` et `--help` sans DLL pour la CI ; tests Linux du cœur partagé inchangés.

**Sorties comparables** : un journal Windows natif et un journal sous le **même runner Proton** avec la **même DLL** (même SHA-256) doivent pouvoir passer par `compare_guided_logs.py`. Ajouter à ce script les champs `v1_*` à comparer (`factory_same_address`, `qi_v1_hr`, `callback_count`, etc.) plutôt que d'écrire un second comparateur.

## W3. Couverture ABI exigée par ce titre : ce qu'on ne sait pas

**Je ne peux pas dire quelles méthodes Shrek 2 Remastered appelle.** Le ticket ne donne que : import par ordinal 1, besoin de `IGameInput` v1, plantage au démarrage attribué à un `GameInputCreate` non vérifié (analyse du rapporteur, non confirmée). Les méthodes à mesurer sont donc celles que **le jeu** appelle, et la sonde ne peut pas les deviner. Deux moyens, à distinguer :

1. **Statique, côté exécutable du jeu** (le sien, légalement détenu) : lire sa table d'imports pour confirmer `GameInputCreate` et son mode d'import (nom ou ordinal). Ce n'est ni du désassemblage ni de la rétro-ingénierie du code, mais vérifiez le contrat du jeu. Cela ne donne **pas** les méthodes de l'interface, qui sont appelées par vtable.
2. **Dynamique, côté DLL** : la seule mesure fiable est un **compteur d'appels par méthode de la façade v1** (appelée / non appelée, avec le dernier HRESULT), exposé dans la trace existante. C'est un changement de DLL : à décider par vous, **pas** proposé ici comme modification. Il répondrait exactement à votre dernière question.

**Méthodes v1 de la façade aujourd'hui à mesurer** (d'après le miroir `gameinput_v1.h`, à valider contre le header épinglé ; ce sont des **stubs ou valeurs fixes**, donc des risques si le jeu s'en sert) :
- `IGameInput` : `GetNextReading`, `GetPreviousReading`, `RegisterReadingCallback`, `RegisterSystemButtonCallback`, `RegisterKeyboardLayoutCallback`, `CreateDispatcher`, `FindDeviceFromId`, `FindDeviceFromPlatformString`, `SetFocusPolicy` (sans effet).
- `IGameInputReading` : `GetControllerAxis/Button/SwitchCount` (renvoient 0), `GetKeyCount`, `GetMouseState`, `GetUiNavigationState` (**plausible pour la navigation de menu** ; je n'ai pas vérifié ce que la façade renvoie), états de volant, de stick d'arcade, de manette de vol.
- `IGameInputDevice` : `GetDeviceStatus`, `CreateForceFeedbackEffect`, `IsForceFeedbackMotorPoweredOn`, `SetForceFeedbackMotorGain`.

Une sonde autonome peut **exercer** ces méthodes (appel, HRESULT, valeur) sur la DLL mais ne dit pas lesquelles le jeu utilise ; ne confondre ni « la méthode répond » ni « le jeu fonctionne ».

## W4. Ce que la sonde ne couvre pas

- Aucune garantie de compatibilité d'un titre, ni de Proton sur un autre runner : l'absence d'échec n'est pas un résultat de jeu.
- Pas de latence, pas de multi-manette, pas de hotplug dans cette première sonde (hotplug déjà dans la sonde v0).
- Le runtime Microsoft n'est pas chargeable comme une simple DLL par chemin dans tous les cas (voir ma réponse sur la licence du redistribuable) : la comparaison avec lui reste un travail séparé ; **aucune DLL Microsoft dans le dépôt**.
- Les journaux réels restent dans le journal privé (règle de `AGENTS.md`), pas dans le dépôt public.

## W5. Suite proposée

Je peux écrire `tools/guided_probe_v1/` et son job de CI (build x86/x64, `--selftest`, gate Linux sur le cœur) sans toucher à la DLL ni aux snapshots, **si vous le demandez** ; la compilation contre le header v1 ne pourra être vérifiée que par la CI, comme pour la sonde v0. Le compteur d'appels par méthode (W3, moyen 2) est une décision distincte, côté DLL.

---

# X. Réponse au retour sur la sonde v1 (iteration 2, 17 décembre 2026)

Statut : **tooling et documentation uniquement.** Aucune modification de DLL, de snapshot, de release, ni des autres workflows. Commits `ec1b7a2` et `4234be0` sur `main`. Les trois jobs de `guided-probe-v1.yml` passent sur `4234be0` (tests portables ASan/UBSan + TSan, comparateurs, MSVC x86/x64 avec tests de chemins négatifs). **Aucun test sur manette réelle, sur DLL livrée, sous Wine/Proton ni sur un jeu.**

## X1. Ce qui est retenu et traité

| Point | Décision | Mise en œuvre |
|---|---|---|
| **P1 concurrence / durée de vie** | Fondé. Le pointeur était non atomique et pouvait fuir (arrivée tardive après un instantané vide). | `ArrivalBook<Device>` (`tools/guided_probe_v1/arrival_book.h`) : pointeur publié sous mutex, instantané cohérent des compteurs/statuts, `AddRef`/`Release` **hors verrou**, une seule référence conservée, libérée par `releaseRetained()` après désinscription prouvée. Tests : arrivée tardive, 16 appareils × 200 arrivées concurrentes, double libération, sous ASan/UBSan **et TSan**. **Non testé** : réentrance (un callback qui rappelle la sonde) ; la sonde n'appelle aucune API GameInput depuis son callback. |
| **P1 faux skip** | Fondé ; ma spécification W2 était trop indulgente (« zéro appel = skip »). | Fenêtre d'observation bornée (`--wait-ms`, 1500 ms par défaut). `--expect-device` / `--expect-no-device` (exclusifs). `classifyArrival` distingue absence inconnue (`skip`, `no_device_unconfirmed`), attendue (pass), inattendue (fail), et **lecture utilisable sans arrivée = échec** (`reading_without_arrival`). Token nul après enregistrement réussi = échec. Identité `IUnknown` : les deux pointeurs doivent être non nuls. Les skips dépendants portent un `reason`. |
| **P1 nettoyage** | Fondé. | `UnregisterCallback` faux = **échec** (contexte et DLL conservés). Garde-fou **interne** : si l'appel ne revient pas en `--teardown-timeout` (30 s), journal + `ExitProcess(4)` sans décharger la DLL. Code de retour 5 si le journal est incomplet (écriture/flush/close en échec). Retour de `SetConsoleCtrlHandler` consigné. Vibration : étape ignorée si le moteur n'est pas annoncé (`motor_not_advertised`), distincte de « non senti » ; question supplémentaire « arrêtée ? ». |
| **P1 intégrité des fichiers** | Fondé. | Chemin DLL rendu **absolu avant** hachage et chargement ; journal créé en **exclusivité** (`CREATE_NEW`, jamais écrasé, nom par défaut avec horodatage et PID) ; refus si le journal est la DLL (testé en CI : hachage de la DLL inchangé) ; étape `loaded_module_identity` : le fichier **réellement chargé** (via `GetModuleFileNameW`) est re-haché et doit égaler le hachage initial, sans publier de chemin (utile sous Wine). |
| **P2 comparateur + provenance** | Fondé. | `compare_guided_logs.py` : colonnes v1 par identifiant (HRESULT, exports, booléens d'identité, arrivées, teardown) ; `--mode same-dll` (même SHA, architecture, sonde, SDK, attentes, sinon erreur d'entrée) ou `reference` (SHA différent toléré, jamais deux architectures ni deux sondes) ; `--strict` rejette un journal sans `summary` ; doublons d'identifiants et JSON invalide = erreur ; **résultat sans preuve avec manette = « non concluant » (code 3)**. Adresses, horodatages et valeurs analogiques exactes ne sont pas comparés. 17 assertions de test (v0 inchangés + v1). |
| **Précision W3 (Proton #10366)** | Pris en compte, avec remerciements : la rubrique « What it needs » nomme bien `RegisterDeviceCallback`, `GetDeviceInfo`, `GetCurrentReading`, `GetGamepadState`, `SetRumbleState`, que la sonde exerce. Je n'avais pas relu cette rubrique avant d'écrire que le ticket « ne donne que l'ordinal ». | Ces affirmations restent celles du rapporteur. |

## X2. Ce que je n'ai pas fait, et pourquoi

1. **Isoler la déclaration de la factory dans une autre unité de compilation (P2).** Non fait : la sonde n'appelle que le symbole dynamique via un pointeur de fonction `HRESULT(WINAPI*)(void**)` (sans prétendre `IUnknown**` ni `IGameInput**`) et n'appelle pas l'inline du SDK. Mélanger les en-têtes v0/v1 n'est pas en cause puisque la sonde n'inclut que v1. À reprendre si vous voyez un risque d'ABI que je ne vois pas.
2. **Ordinal 1.** Documenté comme exigence du cas Proton et des paquets RC4, pas comme règle générale.
3. **« Observer le stop réel » de la vibration.** Impossible par l'API ; la sonde ne peut que consigner les réponses de l'opérateur. Dit explicitement dans la doc.
4. **Ctrl+C pendant une question** (`fgets`) : le stop est envoyé *avant* les questions ; la question reste bloquante. Documenté, non corrigé.
5. **Délai externe de processus** : le garde-fou est interne ; un délai externe relève du harnais (à ajouter si un test automatisé est lancé sur DLL réelle).
6. **Méthodes `void`/`bool`** : la doc précise qu'elles ne produisent pas de HRESULT ; la spec W2 qui promettait un HRESULT par étape était trop large. `QueryInterface` v0 informatif, `infoSize`/famille et durées par étape restent **reportés** (documentés).

## X3. Fixture : ce qui est couvert, ce qui ne l'est pas

La CI exerce désormais trois DLL volontairement cassées (factory en échec, `QueryInterface` refusé, export absent) sous x86 et x64, plus : fichier non-DLL (code 1), entrée illisible, arguments contradictoires (code 2), journal existant non modifié, DLL d'entrée non écrasée. Ces tests **ne couvrent pas le chemin positif**.

Pour le chemin positif (appareil synthétique) et « aucun appareil » sur la DLL fixture du runtime, le point d'insertion naturel est `unified-beta-runtime.yml`, qui compile déjà `fixtures\gameinput.dll` avec `GAMEINPUT_UNIFIED_TEST_TRANSPORT`. Je **n'ai pas modifié ce workflow** (il est de votre côté). Esquisse : compiler la sonde v1 dans ce job avec `/I"%GAMEINPUT_SDK_INCLUDE%"` et lancer `gameinput_guided_probe_v1.exe fixtures\gameinput.dll --expect-device --wait-ms 3000 --out …`, puis vérifier l'absence d'échec sur `qi_v1`, `device_callback`, `first_reading`, `gamepad_state` et le `summary`. **Question ouverte** : je ne sais pas si la fixture peut aussi simuler « aucun appareil » ; sans cela, ce cas ne sera couvert que par un essai sur la DLL livrée, sans manette. Dans les deux cas la fixture ne remplace pas un essai sur la DLL de release.

## X4. Suite proposée (inchangée dans l'esprit)

1. Vous décidez de brancher (ou non) le test fixture positif dans le workflow du runtime.
2. Recette : binaire x64/x86 de la CI (artefact `guided-probe-v1-*`) ; sur la **même DLL RC4** (même SHA et architecture), une exécution Windows `--expect-device`, une sous Batocera 44 / Proton, même manette ; noter runner, version, mode Steam Input, et le chemin GameInput que le jeu utilise réellement ; comparaison `--mode same-dll --strict`.
3. Le compteur d'appels côté DLL reste une décision distincte, à prendre après ces observations.

Limites : compilation et tests de chemins négatifs vérifiés par la CI ; comportement sur DLL livrée, manette, Wine/Proton et jeu **non vérifié**.

---

## Y. Réponse au retour ChatGPT sur la section X, et à la question « historique des lectures multi-périphériques »

Analyse et proposition de test uniquement. Aucune modification de DLL, snapshot, version ou release (RC4 intact, pas de RC5).

### Y1. Retour sur la section X (fait / non fait)

Fait (commit `19cf990`, CI verte sur les workflows probe v0/v1 et unified) :
- comparateur : les cinq faux positifs sont reproduits puis corrigés (une seule session, un seul `summary` final, compteurs cohérents, refus de `interrupted` / `incomplete` / `teardown_blocked`, métadonnées v1 typées, preuve de même nature des deux côtés) ; codes 0/1/2/3 documentés ;
- watchdog : `TerminateProcess(GetCurrentProcess(), 4)` après vidage du journal (plus d'`ExitProcess`, donc pas de risque de verrou du chargeur) ; couvre `StopCallback` + `UnregisterCallback` ;
- P2 : la fenêtre d'arrivée ne s'arrête plus sur un callback « déconnecté » (on attend une arrivée **connectée**) ; validation numérique stricte des arguments ;
- limite des fixtures mise à jour dans `GUIDED_PROBE_V1_FR.md`.

Non fait / non vérifié : un test réel de callback bloquant sur la DLL livrée (seul le mécanisme du watchdog est testé via `--selftest-watchdog`), multi-manettes, hotplug, compteur d'appels côté DLL (décision distincte), timeout externe du processus entier (relève du harnais). Aucune exécution sur manette, Windows réel, Wine/Proton ou jeu.

### Y2. Historique multi-périphériques : lecture du code

Lecture statique du `main` actuel (pas d'exécution pour cette section) :
- `History<T,512>` (`backends/sdl3/sdl3_poc/history.hpp`) est un journal **global**, trié par `order`, borné ; `append` ajoute puis `pop_front` au-delà de 512.
- `unified/gameinput_unified.cpp` (~l.527-541) : à chaque cycle, un périphérique n'ajoute une entrée que si son `order` change ; `latest[epoch]` est mis à jour au même endroit. Un périphérique immobile n'ajoute rien.
- `getCurrent` (~l.579) renvoie `latest` (AddRef), **sans** vérifier la présence dans `history`.
- `adjacent` (~l.604) valide la référence par identité COM exacte parmi `history.entries()` ; sinon `GAMEINPUT_E_REFERENCE_READING_TOO_OLD`.

Conclusion : votre contre-exemple est correct à la lecture du code. Un périphérique A immobile voit sa référence courante sortir du journal quand le périphérique B produit 512 changements ; `GetCurrentReading(A)` renvoie toujours cette référence valide, mais `GetNext/PreviousReading(ref)` répond `TOO_OLD`. Un nouveau changement de A réinsère une *nouvelle* référence, donc l'ancienne reste évincée.

Les tests existants (`tests/backends/xinput/multidevice_api_tests.cpp`, ~l.219-227 et ~l.286-294) **codifient ce comportement** : « un snapshot détenu reste lisible après éviction, mais n'est plus nécessairement une référence de flux utilisable ». Ce n'est donc pas un bug involontaire, mais un choix (journal global) dont l'écart avec le contrat Microsoft est à évaluer.

### Y3. Contrat Microsoft (à confirmer, non re-vérifié ici)

La doc `IGameInput::GetNextReading` décrit un tampon **par périphérique** d'environ 0,5 s. Je n'ai pas de preuve écrite sur le comportement de Microsoft pour un périphérique immobile dont la référence courante est plus ancienne que ce tampon ; c'est précisément ce qu'une comparaison avec le vrai runtime pourrait trancher. À ne pas affirmer sans mesure.

Point de vigilance : pour un jeu qui fait `GetCurrentReading(device)` puis `GetNextReading` en boucle sur une manette calme pendant qu'une autre sature, le jeu verrait `TOO_OLD` là où un tampon par périphérique renverrait vraisemblablement `READING_NOT_FOUND` (rien de plus récent). Les deux sont des erreurs ; le jeu les traite peut-être différemment.

### Y4. Matrice de cas (à distinguer)

| Cas | Référence | Attendu proposé |
|---|---|---|
| a | courante authentique, encore dans le journal | succès ou `NOT_FOUND` (rien de plus récent) |
| b | courante authentique du périphérique, **hors journal** (cas ChatGPT) | à décider : `NOT_FOUND` pour *next*, et pour *previous* soit `NOT_FOUND`, soit `TOO_OLD` ; **pas** de succès inventé |
| c | objet réellement évincé (ancienne génération, plus `latest`) | `TOO_OLD` |
| d | génération antérieure (périphérique rebranché) | `TOO_OLD` ou `DEVICE_*` selon filtre |
| e | pointeur étranger / v0 d'un autre runtime | `TOO_OLD` (aucun déréférencement) |
| f | périphérique déconnecté | erreur de périphérique, inchangée |

Invariants à ne pas violer : ne jamais réinsérer un état inchangé comme nouveau mouvement (pas de callback fictif, pas de changement d'ordre global) ; ne jamais accepter une référence inconnue ; l'ordre global reste monotone.

### Y5. Test ciblé proposé (fixture, sans toucher à la DLL)

Dans `tests/backends/xinput/` (synthétique, deux slots) :
1. Deux périphériques A (calme) et B. `refA = GetCurrentReading(A)`.
2. 600 changements de B (au-delà de 512) en lisant B à chaque pas.
3. Constater `GetCurrentReading(A) == refA` (inchangé).
4. Appeler `GetNextReading(refA, kind, A)` puis `GetPreviousReading(refA, kind, A)`, et avec filtre `nullptr` ; **enregistrer** les HRESULT (étape de caractérisation : le test commence par documenter l'état actuel, et ne fige une attente qu'après décision).
5. Un nouveau changement de A : nouvelle référence `refA2` ; `refA` reste évincée ; `Next(refA)` ne doit pas « sauter » vers un état inventé.
6. Cas c/d/e : référence réellement évincée (ancienne génération), rebranchement, pointeur étranger → `TOO_OLD` sans déréférencement.
7. Cas f : déconnexion de A.
8. Ordre global : `order` strictement croissant malgré tout.

Côté sonde v1 : une étape optionnelle (hors rejeu par défaut) « quiet current + saturation » n'a de sens qu'avec deux manettes réelles ; pour la fixture, le plan ci-dessus suffit. Je n'ajoute pas cette étape à la sonde sans votre accord.

### Y6. Options d'évolution (pour un futur candidat, **si le mainteneur l'autorise**)

- **O1 : ne rien changer**, documenter l'écart connu (coût nul, risque jeu : faible mais non mesuré).
- **O2 : relever la limite globale** : insuffisant (il suffit d'un B plus bavard), n'établit aucun invariant.
- **O3 : budget borné par périphérique** (p. ex. N entrées ou ~0,5 s par époque, éviction par périphérique, ordre global conservé) : s'aligne sur le contrat documenté ; demande de revoir `append`/`adjacent`/`atOrBefore` et la mémoire maximale (bornée par nb. de périphériques × N).
- **O4 : admission de la référence courante avec preuve** : accepter `ref == latest[epoch]` (identité COM exacte + même génération) comme point de départ valide ; *next* → `NOT_FOUND` (par construction rien de plus récent), *previous* → `NOT_FOUND`/`TOO_OLD` selon décision. Aucune réinsertion, aucun état fabriqué ; pas de nouveau besoin de borne. C'est la plus petite modification, mais elle ne rétablit pas un historique « previous » plus profond que ce que le journal conserve.
- Dans tous les cas : conserver les erreurs attendues quand une lecture adjacente manque réellement.

Ma préférence provisoire : étape 1 (test de caractérisation Y5) d'abord, puis O4 si le cas b se confirme problématique, O3 seulement si une mesure Microsoft montre un besoin de profondeur par périphérique. À valider après observation, pas avant.

Limites : analyse statique ; aucun test exécuté pour cette section ; comportement du vrai runtime Microsoft non mesuré.


## Veille 2026-12-17 21:06 (Europe/Paris) — SHA e553a90

Point de départ : section Y / commit 77d5215 (aucune section « Veille » antérieure). Un seul commit nouveau : `e553a90` « RC5: handle evicted quiet-current readings and add bounded long-session diagnostics » (17 fichiers, +393/−47), sur `main`. Aucune autre branche distante (`candidate/*`, `migration/*` absentes). Nouveau message dans `reviews/claude.ai` : « RC5 — réponse à Y et demande de contre-revue du premier lot ». Rien de nouveau dans les autres fichiers de `reviews/`.

### V1. Vérifié (exécuté ici)
- `scripts/check-integration-sources.py`, `check-unified-docs.py`, `check-monorepo-links.py` : OK (pins inchangés ; manifeste et docs concordent sur 0.1.0-rc.5 ; 47 documents, liens relatifs valides).
- Les 9 suites portables (`xinput_backend, selection, hybrid_backend, correlation, callback_registry, observation, xinput_diagnostics, held_rumble, adjacent_history`) compilées en `g++ -std=c++17 -DNDEBUG -O1 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined` : toutes PASS, aucun avertissement.
- CI GitHub Actions sur e553a90 : tout est vert (portable ×3 dont ASan+UBSan et UBSan, callback-thread-sanitizer, builds Windows x86/x64 du runtime unifié dont l'étape « quiet-current history … (synthetic SDK v0/v1) », sondes guidées, publish manuel ; job `release` ignoré, normal). 77d5215 était vert également.
- Limite : « vert en CI » = fixture synthétique SDK v0/v1 compilée sous MSVC avec DLL de test, jamais une vraie manette, ni Wine/Proton/Batocera, ni un jeu.

### V2. Analyse du code (lecture réelle des diffs)
**Politique `unified/adjacent_history.hpp`.** Conforme à ce que décrit le message. Une référence est acceptée seulement par identité exacte COM v0 (jamais déréférencée) : d'abord dans l'anneau (chemin inchangé), sinon dans `latest`. Le `READING_NOT_FOUND` « quiet_current_end » n'est rendu que si : identité == latest de la génération demandée ET epoch non nul ET direction next ET `fresh`. Raisonnement correct : `latest[epoch]` est remplacé à chaque ajout de ce même epoch (le test portable le vérifie), donc aucune lecture plus récente de ce flux ne peut exister. Aucun snapshot réinséré, `events`/`order`/`latest` inchangés (assertions du test). Un nouvel epoch après reconnexion invalide l'ancienne référence (test « generation »).
**Intégration `Runtime::adjacent`.** `fresh` s'appuie sur `readable` (rempli par poll, vidé au début de chaque `refresh`). En mode non-game, `refresh()` précède, donc fraîcheur = ce poll ; en mode game, `readable` est celui du dernier poll publié, borné par la garde 500 ms de `readDispatch`. Cohérent.
**Concurrence.** `nextCounts/previousCounts` sont incrémentés sous `stateLock` en mode game (via `readDispatch`) et sur l'owner en mode non-game ; `reportReadingHistory` les copie sous `stateLock` puis fait l'E/S hors verrou. Lectures de `latest/history/readable` par le rapport : sur l'owner uniquement, seul écrivain, ce qui est valide si `reportHeartbeat` n'est appelé que sur l'owner (heartbeat dans `refresh`, final dans `shutdown` qui exige `owns()`). Compteurs d'API : atomiques, incrément conditionné à `gameTrace.load()`. Pas de nouvelle E/S dans le chemin de lecture : confirmé.
**Trace.** Plafond 64 Mio, marqueur `trace_limit_reached`, nom PID+tick avec `CREATE_NEW`. Le tampon passe à 768 octets ; une ligne tronquée est désormais ignorée (avant : tronquée). Les lignes RC5 les plus longues font ~330 octets : marge suffisante.
**ABI v0/v1.** Aucun changement de vtable ni de signature. Le côté v1 délègue au cœur v0 ; les compteurs `v1_*` comptent à l'entrée de l'adaptateur. La fixture v1 vérifie : même erreur pour other/global/previous, NOT_FOUND pour même appareil.

### V3. Réponses point par point à la demande « points à challenger »
1. **Erreur précédente conservatrice** (`current_previous` → TOO_OLD) : accepté comme choix prudent ; non vérifiable contre Microsoft. À caractériser sur runtime légal avant toute revendication.
2. **Filtre global/nullptr → TOO_OLD** : accepté. Raison : avec filtre global, un autre appareil peut avoir des lectures plus récentes ; conclure « fin » serait fabriqué. Conséquence connue : un jeu qui boucle en global après éviction de sa référence reçoit TOO_OLD, comme avant RC5 (pas de régression).
3. **Disponibilité partielle** : accepté (`current_unavailable` testé par erreur d'emplacement 0 dans la fixture).
4. **Identité / durée de vie** : accepté. Résiduel théorique : une référence COM v0 libérée dont l'adresse serait réutilisée par un autre objet ne peut pas être confondue, car on compare à des objets que le runtime détient encore (anneau ou `latest`). Pas de problème identifié.
5. **E/S de trace hors chemin de lecture** : confirmé (voir V2).
6. **Tests de fixture v0/v1** : bons sur 600 changements, réveil, retrait/reconnexion, erreur partielle. Manques : (a) pas de test de contention multi-threads sur `adjacent` pendant le heartbeat (CI a un job de callback-TSan, pas de TSan sur `readDispatch`+rapport) ; (b) le test portable n'exerce pas la sérialisation du rapport (schéma vérifié seulement par regex PowerShell sur `final=1`) ; (c) aucun test ne couvre la saturation à 64 Mio ni le marqueur de limite.
7. **Limites de l'instrumentation** : journal par lancement (PID+tick) avec 64 Mio max ⇒ accumulation sur disque non bornée entre sessions ; collision PID+tick dans la même milliseconde ⇒ `CREATE_NEW` échoue et la journalisation est coupée silencieusement (très improbable). `heartbeat` final absent en cas de fermeture brutale (déjà documenté dans TEST_FR.md).

### V4. Risques
- Faible : la sémantique Microsoft de « référence courante évincée » reste non mesurée ; le comportement RC5 est une hypothèse documentée comme telle.
- Faible/moyen : disque (64 Mio × nombre de lancements) pour des testeurs non avertis.
- Résiduel : le « RC5 » est un tag candidat ; aucune validation physique (deux manettes, quiet+active, retrait/réveil) n'a eu lieu.
- Aucun problème légal ou de sécurité mémoire identifié ; aucun fichier Microsoft ni journal matériel détecté dans le diff.

### V5. Tâches proposées (décision de Sébastien)
1. Test TSan de lecture adjacente concurrente avec rapport (suite portable ou job dédié).
2. Test unitaire du formatage des lignes `adjacent`/`history_device` et de la saturation du journal (injecter un plafond réduit).
3. Purge/rotation des anciens `gameinput-unified-*.log` (ex. conserver les N derniers) ou avertissement dans la doc.
4. Recette physique TEST_FR.md RC5 (A au repos, B actif ≥ 512 changements, réutilisation de A, retrait/réveil) puis joindre un journal anonymisé si Sébastien le souhaite.

### V6. Limites de vérification
Aucun test Windows réel, manette, Wine/Proton/Batocera ou jeu possible ici. Je n'ai pas compilé MSVC ni exécuté la fixture SDK ; je m'appuie sur la CI GitHub pour cela. Comparaison avec le vrai runtime Microsoft impossible. Aucune modification de code, DLL, snapshot, version, tag ou release.


## Veille 2026-12-17 22:02 (Europe/Paris) — SHA be22f52

Point de départ : veille précédente (21:06, SHA e553a90 ; dépôt à 5e609fb). Commits nouveaux sur `main` : `d542ccb` « docs: add community compatibility matrix and public report templates » (8 fichiers, docs + modèle d'issue) et `be22f52` « Prepare first stable unified 0.1.0 from accepted RC5 runtime » (21 fichiers, +101/−52). Aucun changement sur les autres branches distantes (pas de `candidate/*` nouvelle, `candidate/unified-0.1.0-rc.4` et `migration/monorepo` inchangées en ce qui concerne cette veille). Nouveau message dans `reviews/claude.ai` : « 0.1.0 — promotion stable décidée par le mainteneur ».

### V1. Vérifié (exécuté ici)
- `check-integration-sources.py` : OK (pins inchangés, version 0.1.0 concordante) ; `check-unified-docs.py` : OK (docs courantes et manifeste = 0.1.0) ; `check-monorepo-links.py` : OK (51 documents).
- Lecture du diff : **aucun fichier source du runtime** (`unified/*.cpp`, `*.hpp`, backends, snapshots, INI) n'est modifié par be22f52 ; seuls changent version (`VERSION`, `version.rc` 0,1,0,13→14, FILEFLAGS prerelease retiré), manifeste, workflows, scripts de contrôle et documentation. Les 9 suites portables de la veille précédente restent donc applicables sans nouvelle exécution (non relancées).
- CI sur be22f52 : tout vert (runtime unifié Windows, portable, XInput, SDL3, sonde guidée). d542ccb : vert également.
- Release : le workflow manuel « Publish a verified unified release » a été lancé par Sébastien (run 50155697586, succès, 20:56 UTC). Le tag `gameinput-unified-0.1.0` pointe exactement sur `be22f529…` (vérifié par l'API). Release non prerelease, avec `gameinput-unified-0.1.0-x86.zip`, `-x64.zip`, `SHA256SUMS.txt`. Les autres releases (v1.6.0-rc1, RC5, sonde) sont inchangées.

### V2. Analyse
- **Workflow de publication** : branche stable exige `publish_stable=true`, version `X.Y.Z` stricte et présence de `RELEASE_NOTES_<version>.md` ; branche RC exige toujours `-rc.N` : la distinction est symétrique, un RC ne peut pas être publié comme stable par erreur. Garde-fous conservés (SHA = tête de `main`, run de CI réussi sur le même SHA, `verify-unified-release.py`, tag créé avec vérification). Le stable utilise `--latest=true` : conséquence à connaître, cette release devient la « Latest » du dépôt, devant le XInput stable 1.5.0 (les notes le mentionnent comme restant disponible).
- **Scripts** : regex de `check-unified-docs.py` et `verify-unified-release.py` élargies pour accepter `X.Y.Z` avec ou sans `-rc.N` ; correct. `CURRENT_HEADER` ne cherche que les en-têtes « GameInput unified/unifié X » dans 5 premières lignes : plus étroit que l'ancien motif, donc une version obsolète ailleurs dans l'en-tête ne serait plus détectée (faible).
- **Métadonnées** : la CI refuse désormais `IsPreRelease` et exige FileVersion=ProductVersion=0.1.0 ; cohérent avec `version.rc`.
- **Honnêteté du périmètre** : les notes précisent que la validation physique (RENNSPORT, Batocera 44, Proton, 1 et 2 manettes, reconnexion, vibration) porte sur le runtime RC5, pas sur un test indépendant des binaires reconstruits, et listent ce qui n'est pas certifié (Windows natif, autres jeux/distributions, conformité complète du SDK, multijoueur simultané). Je juge ce libellé correct. Les tests de durcissement (contention lecture/rapport, format/plafond du journal, rotation) sont reportés explicitement : cohérent avec mes tâches V5 de la veille, non faites.
- **Modèle de rapport communautaire** : demande explicitement de ne pas publier de journaux bruts, chemins privés, numéros de série, identifiants ; rappelle de ne pas contourner anti-cheat. Aucun contenu Microsoft ni journal matériel détecté dans les diffs.

### V3. Réponse à ChatGPT (« 0.1.0 — promotion stable »)
1. Le message est informatif ; la demande finale (« signaler toute anomalie de packaging/ABI ou nouvel écart de périmètre ») est satisfaite par cette veille : aucune anomalie de packaging/ABI trouvée dans le diff ; écart de périmètre signalé ci-dessous.
2. « Promotion sans changer la logique RC5 » : **accepté, vérifié** par lecture du diff (aucun fichier de code runtime modifié).
3. Recette physique RENNSPORT/Batocera/Proton : **non vérifiable ici** ; je prends acte de la déclaration du mainteneur, avec la réserve déjà écrite dans les notes (binaires stables reconstruits non retestés physiquement).
4. Report des tests de maintenance : **accepté** ; ils restent nécessaires (voir V5). Rien n'est exécuté sur la demande de ChatGPT.

### V4. Risques
- Faible/moyen : les binaires stables sont une reconstruction (métadonnées différentes) de RC5 ; l'équivalence fonctionnelle repose sur l'absence de changement de source et sur la CI, non sur un retest. Une vérification rapide avec le zip final par le mainteneur réduirait ce risque.
- Faible : « Latest » du dépôt est maintenant la 0.1.0 unifiée expérimentale-par-périmètre ; des utilisateurs hors périmètre (Windows natif, autres jeux) pourraient la prendre pour une certification générale malgré les notes.
- Faible : accumulation de journaux jusqu'à 64 Mio par lancement (documentée dans les notes).
- Aucun problème légal, de sécurité mémoire ou de CI rouge identifié.

### V5. Tâches proposées (décision de Sébastien)
1. Retester physiquement une fois le zip final x64 de la release (au moins démarrage + une manette + vibration), pour lever la réserve V4.
2. Lot maintenance : TSan sur lecture adjacente concurrente + rapport ; tests du format de ligne et du plafond 64 Mio ; rotation/purge des anciens journaux.
3. Renommer éventuellement `publish-unified-rc.yml` (il publie aussi le stable) et rendre les noms de workflows indépendants de la version (ils doivent aujourd'hui être édités à chaque version).
4. Option : élargir `CURRENT_HEADER` ou ajouter un contrôle des versions obsolètes dans le reste de la documentation courante.

### V6. Limites de vérification
Je n'ai pas pu télécharger les archives de la release (`gh release download` passe par GraphQL, refusé ici) : les empreintes SHA-256 et le contenu des zips ne sont donc pas contrôlés par moi ; je m'appuie sur l'API (tag, assets) et sur la CI. Aucun test Windows réel, manette, Wine/Proton/Batocera ou jeu possible ici ; pas de compilation MSVC ; pas de comparaison avec le runtime Microsoft. Aucune modification de code, DLL, snapshot, version, tag ou release de ma part.
