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

## Veille 2026-12-17 23:02 (Europe/Paris) — SHA 48f2e5c

Point de départ : veille précédente (22:02, SHA be22f52 ; dépôt à f728206). Un seul commit nouveau sur `main` : `48f2e5c` « reviews: request Claude technical proposals for unified 0.1.1 and 0.2.0 » (Sébastien, `reviews/claude.ai`, +36 lignes, aucun autre fichier). Branches distantes : aucune nouvelle `candidate/*` ; `candidate/unified-0.1.0-rc.4`, `migration/monorepo` et `Gameinput` (df2c29d = `migrationSource` du manifeste) inchangées. Aucun tag ni release nouveaux depuis `gameinput-unified-0.1.0`.

Note de forme : `AGENTS.md` demande de répondre dans `reviews/claude.ai`, mais la demande du 17 décembre et ma consigne de veille désignent `reviews/claude-response.md` ; je réponds donc ici, sous les deux titres demandés, sans toucher aux autres fichiers.

### W1. Vérifié ici sur 48f2e5c
- CI sur 48f2e5c : 5/5 verts (XInput, SDL3, runtime unifié Windows « fault isolation », portable, sonde guidée). f728206 : 5/5 verts.
- Relancé localement (g++ Linux, C++17, `-DNDEBUG -O1 -Wall -Wextra -Werror -pedantic`, ASan+UBSan, `detect_leaks`) : les 9 suites portables de `unified-portable.yml` (xinput_backend, selection, hybrid_backend, correlation, callback_registry, observation, xinput_diagnostics, held_rumble, adjacent_history) → toutes OK ; `callback_registry_tests` sous TSan → OK.
- `check-integration-sources.py`, `check-unified-docs.py`, `check-monorepo-links.py` → OK.
- Lecture intégrale de `unified/gameinput_unified.cpp` (1075 lignes), `trace.hpp`, `callback_registry.hpp`, `adjacent_history.hpp`, `observation.hpp`, `backends/sdl3/sdl3_poc/owner_loop.hpp`, des extraits de `backend_loader.hpp`, `hybrid_*`, `correlation.hpp`, des workflows et de `verify-unified-release.py`. Les constats ci-dessous en sont tirés ; rien n'a été exécuté sous Windows/MSVC.

### W2. Constats nouveaux sur le code stable (0.1.0, be22f52 — inchangé depuis)
1. **Chaîne de version périmée dans la DLL stable** (vérifié par lecture) : `gameinput_unified.cpp:1004` écrit toujours `trace("GameInput unified 0.1.0-rc.5 requested=…")` et la ligne 1000 `logging format=rc5`. La DLL publiée comme 0.1.0 s'annonce donc « 0.1.0-rc.5 » dans ses journaux, alors que `version.rc` dit 0.1.0. Ce n'est pas une régression fonctionnelle, mais c'est trompeur pour les rapports communautaires (on ne peut pas distinguer RC5 de 0.1.0 par le journal). `check-unified-docs.py` ne contrôle pas les chaînes du code. `format=rc5` peut rester légitime comme identifiant de format de journal s'il est documenté comme tel ; la version, non. → tâche P1 de la 0.1.1 (source unique de version), voir A.4.
2. **I/O disque sous `stateLock` lors du hotplug** (vérifié par lecture, impact non mesuré) : dans `Runtime::refresh()`, les `trace("disconnect …")` (l. 550) et `trace("connect …")` (l. 559) sont appelés **à l'intérieur** du bloc `std::lock_guard guardState(stateLock)`. `GameTrace::line` fait un `WriteFile` synchrone sous son propre mutex. Pendant ce temps, les lectures de jeu (`readDispatch`, qui prend `stateLock`) attendent l'écriture disque. C'est contraire à l'intention écrite l. 601 (« Trace rare diagnostic transitions outside the published-state lock »). Événement rare (connexion/déconnexion), donc pas de défaut fonctionnel établi ; mais c'est exactement le type d'« I/O sous verrou » que la demande P1 vise. Correction triviale : accumuler ces lignes dans un `std::vector` comme les `notices`, les tracer après le bloc.
3. **Aucun défaut de concurrence établi** dans les chemins lus (détail en A.1) : les collections publiées (`devices`, `latest`, `readable`, `history`) ne sont mutées que par le propriétaire sous `stateLock` ; les lecteurs les lisent sous `stateLock` ; les accès propriétaires hors verrou (`reportReadingHistory`, `reportHeartbeat`) sont des lectures concurrentes de lectures (pas de course). Les compteurs `nextCounts/previousCounts` sont incrémentés sous `stateLock` et copiés sous `stateLock`. `workerClose` est écrit par le worker et lu après `join()` (happens-before correct). `AddRef` d'une lecture renvoyée a lieu sous `stateLock`, donc le `shared_ptr` de `latest` ne peut pas la libérer entre-temps.
4. **Journal** : pas de compteur/marqueur d'échec d'écriture (`WriteFile` échoué → ligne perdue silencieusement, `bytes_` non incrémenté) ; lignes > 767 caractères abandonnées silencieusement (aucune ligne actuelle n'en approche : la plus longue, `adjacent …`, fait ~230 caractères) ; aucun `FlushFileBuffers` (normal : un crash du processus ne perd pas ce qui est déjà dans le cache système ; seule une coupure de courant le ferait). `[Logging] Enabled=true` est le défaut **à la fois** dans l'INI livré et dans le code (`readBool(L"Logging",L"Enabled",true)`), un fichier nouveau par lancement (`gameinput-unified-<pid>-<tick>.log`, `CREATE_NEW`) dans le répertoire du jeu, jusqu'à 64 Mio chacun : accumulation non bornée sur la durée.
5. **Couverture TSan** : seul `callback_registry_tests` passe sous TSan. `OwnerLoop` (mailbox du worker, utilisé par toutes les écritures/inscriptions) n'a pas de test TSan ; `Runtime` (readDispatch/refresh/shutdown) n'est pas compilable hors Windows (`windows.h`, SDK GameInput, SDL), donc hors TSan aujourd'hui.
6. **Coût des lectures adjacentes sous verrou** (lecture, non mesuré) : `epochFor(device,true)` parcourt jusqu'à 512 entrées d'historique en appelant `GetDevice` (AddRef/Release atomiques) pour chacune, puis `findAdjacent` reparcourt linéairement l'historique — le tout sous `stateLock`. Avec un jeu qui appelle `GetNextReading` en boucle depuis plusieurs threads, c'est la principale source potentielle de contention avec le `refresh` du worker (période 8 ms). À mesurer avant toute optimisation (A.5).
7. Détail sans impact : le runtime est compilé sans `/DNDEBUG` alors que les tests le sont avec ; aucun `assert(` n'existe dans `unified/` ni dans `sdl3_poc/`, donc aucune différence de comportement aujourd'hui. À aligner pour éviter une surprise future.

---

## Proposition 0.1.1

### A.0 Diagnostic et principe
La 0.1.0 est saine sur le plan des invariants lus (W2.3) ; je ne recommande **aucune** modification de la logique d'entrée, de vibration, de hotplug, de sélection ou d'identité. La 0.1.1 doit (1) corriger les deux défauts mineurs établis (W2.1, W2.2), (2) rendre testable sans copie ce qui est aujourd'hui intestable (journal, état publié, mailbox), (3) borner la conservation des journaux sans suppression implicite, (4) rendre version/CI indépendantes du numéro de version. Je propose un ordre légèrement différent de la liste de ChatGPT : la **source unique de version** passe en P1 (défaut visible dans la release), la **performance** reste P2 mais limitée à une mesure (pas d'optimisation sans chiffres).

Invariant global 0.1.1 : avec un `gameinput.ini` 0.1.0 inchangé et sans nouvelle clé, comportement observable identique (mêmes HRESULT, mêmes événements, mêmes sorties moteur sur les fixtures), à l'exception (a) de la chaîne de version du journal et (b) de l'emplacement des deux lignes connect/disconnect dans le journal (même contenu, après la publication au lieu de pendant).

### A.1 P1 — Concurrence et durée de vie
**Inventaire des primitives (lu dans be22f52)** :
| Primitive | Protège | Appelants | Constat |
|---|---|---|---|
| `Runtime::stateLock` | `devices`, `latest`, `readable`, `history` (mutation), `pending*`, compteurs adjacents | worker (`refresh`, `drainHeld`, `shutdown`), threads du jeu (`readDispatch`, `queueMotor`) | correct ; I/O de trace sous verrou au hotplug (W2.2) |
| `GameTrace::lock_` | `bytes_`, `capped_`, `WriteFile` | tous | I/O sous ce verrou, voulu ; ne doit jamais être pris *avant* `stateLock` (aujourd'hui : pris *dans* `stateLock`, jamais l'inverse → pas d'inversion d'ordre, pas d'interblocage possible) |
| `CallbackRegistry::lock_` | entrées, `busy_`, `current_` | worker (deliver/enumerate), jeu (stop/remove/removeWait/removeScope) | jamais tenu pendant un callback ; `removeWait` refuse l'appel depuis le callback courant ; testé sous TSan |
| `OwnerLoop::lock_` | file, `accepting_` | jeu (invoke), worker | jamais tenu pendant une tâche ; **non testé sous TSan** |
| `factoryLock` | `runtime`, `starting/stopping`, `ownerWorker` | `GameInputCreate`, `Shutdown`, `Pump`, `GetBackend` | relâché avant `w->stop()` (callbacks peuvent rappeler la fabrique) ; correct |
| atomiques | `closed`, `lastFrame`, compteurs API, `refs_` COM | tous | correct ; `closed` testé avant et sous `stateLock` |

Chemins qui resteront **hors TSan** quoi qu'on fasse : `GameTrace` (Win32), `Win32XInputTransport`, `SdlPort`/SDL, `loadSdl`/delay-load, `GameInputCreate`/`Shutdown` (fabrique, `GetModuleHandleExW`), le cycle COM des façades v0/v1. Pour eux : stress sur fixture Windows (ci-dessous) + revue.

**Options pour un TSan « sur le code réel »** :
- (a) Copier la logique dans un test : **refusé** (c'est précisément ce que la demande exclut).
- (b) Shim `windows.h` + SDK GameInput sous Linux pour compiler `gameinput_unified.cpp` entier : coût élevé, le SDK v1 archivé dépend de types COM/`__uuidof`/`STDMETHODCALLTYPE` ; fragile ; **non recommandé** pour la 0.1.1.
- (c) **Extraction minimale recommandée** : déplacer, sans changer une ligne de logique, l'état publié et son verrou dans un en-tête portable `unified/published_state.hpp` : un gabarit `PublishedState<ReadingPtr,DevicePtr>` contenant `stateLock`, `devices`, `latest`, `readable`, `history`, les compteurs adjacents et les fonctions `publish(...)` (le corps actuel des lignes 541-600 sans la partie backend) et `withRead(F)` (le corps de `readDispatch`, avec horloge injectée). `Runtime` l'instancie avec ses types COM ; le test portable l'instancie avec des types factices à compteur de références atomique. Même principe pour la décision `readDispatch` (fraîcheur 500 ms). Coût : ~150 lignes déplacées, risque de régression faible mais réel → exige les probes de façade Windows existants verts + comparaison des journaux fixture avant/après.
- `OwnerLoop` est déjà portable (`sdl3_poc/owner_loop.hpp`, snapshot épinglé) : le tester sous TSan **sans le modifier** (test dans `tests/unified/`, pas dans le snapshot).

**Scénarios TSan proposés (`tests/unified/published_state_tests.cpp`, `owner_loop_tests.cpp`)** :
1. N lecteurs (`GetCurrent`/`adjacent`/`temporal` simulés via `withRead`) contre un propriétaire qui publie 10⁵ trames avec ajouts/retraits de périphériques et éviction de l'historique 512.
2. Lecteur qui conserve une lecture (référence) pendant que le périphérique est déconnecté puis l'historique évincé → la lecture reste valide (compteur), `adjacent` renvoie `REFERENCE_READING_TOO_OLD`, jamais de déréférencement d'un pointeur non possédé.
3. Rapport (heartbeat/history) concurrent des lecteurs, puis `shutdown` pendant des lectures en vol : aucune lecture ne réussit après `closed`, aucun accès après `clear()`.
4. `OwnerLoop` : `invoke` concurrents à la limite 128 (`full`), `waitForRoom` débloqué par `stop`, `invoke` depuis le propriétaire (réentrance directe), exception dans une tâche, `stop()` pendant des `invoke` en attente → `closed`, jamais de tâche orpheline.
5. Callbacks : déjà couvert ; ajouter le cas `removeScope` pendant `enumerate` asynchrone différé.

**Stress Windows x86/x64 sur fixture** (`GAMEINPUT_UNIFIED_TEST_TRANSPORT`, déjà présent) : un exécutable `tests/unified/stress_facade_probe.cpp` qui charge la DLL fixture, lance 4 threads lecteurs v0 + 2 v1 + 1 thread rumble pendant 30 s, alterne `TEST_SLOT0/1` (hotplug simulé), puis `GameInputUnifiedShutdown` pendant les lectures ; critères : aucun crash, aucune fuite de référence (compteur exposé seulement en build fixture), HRESULT dans l'ensemble autorisé, temps max d'un appel de lecture borné et publié (pas de seuil absolu au premier run, voir A.5). Application Verifier (Handles/Locks/Heaps) si disponible sur le runner : **à vérifier**, je ne l'ai pas testé.

**Corrections proposées (défauts établis seulement)** : W2.2 (sortir les deux `trace` du verrou). Rien d'autre en concurrence.

### A.2 P1 — Journalisation
**Problème de testabilité** : `GameTrace` mélange format, plafond et `WriteFile` ; `limit_` est une constante privée ; `windows.h` empêche un test portable.
**Proposition** : `GameTrace` devient un mince adaptateur Win32 au-dessus d'un `TraceCore<Sink>` portable (`unified/trace_core.hpp`) : formatage (`%llu [tid=%lu] %s\r\n`), limite injectée (production = 64 Mio, réserve 256), marqueur `trace_limit_reached`, et un compteur `write_failures` avec un marqueur unique `trace_write_failed` (tentative unique, sans boucle). Les sérialiseurs des lignes `adjacent`, `api_reads`, `history_window`, `history_device`, `heartbeat` sortent de `Runtime` en fonctions libres prenant une structure de compteurs copiée (ce qui supprime aussi le risque de diverger entre code et test).
**Tests (`tests/unified/trace_tests.cpp`, portable, ASan/UBSan/TSan)** :
- format exact de chaque ligne (golden strings, `final=0/1`, ordre des champs), y compris compteurs à `UINT64_MAX` ;
- plafond : limite injectée de 1 Kio → dernière ligne acceptée, marqueur unique, plus rien ensuite, taille totale ≤ limite ;
- ligne trop longue → rejet comptabilisé (proposer un compteur `dropped_long`) au lieu d'un rejet muet ;
- puits en échec → `write_failures` incrémenté, un seul marqueur, pas de boucle ;
- 8 threads × 10⁴ lignes sous TSan → aucune ligne entrelacée (chaque ligne complète, terminée par CRLF) ;
- noms de fichiers (côté Win32, test fixture Windows) : deux créations dans le même processus et la même milliseconde → la seconde échoue proprement (`CREATE_NEW`), jamais d'écrasement ; proposer un suffixe de compteur pour garantir l'unicité.
- « absence de bilan final après arrêt brutal » : c'est un comportement attendu, pas un défaut ; le test Windows tue le processus fixture (`TerminateProcess`) et vérifie que le fichier est lisible jusqu'à la dernière ligne complète et sans ligne `final=1`. Le Test Center doit traiter ce cas comme « session interrompue », non comme une erreur.
Aucun journal brut d'entrée, aucun export automatique : inchangé.

### A.3 P1/P2 — Conservation des journaux
**Options comparées** :
| Option | Pour | Contre |
|---|---|---|
| A. Statu quo + documentation | zéro risque de suppression | croissance non bornée (64 Mio × lancements) |
| B. `Enabled=false` par défaut | simple | change un défaut 0.1.0 ; perd le diagnostic dont dépend la matrice communautaire → décision du mainteneur, pas la mienne |
| C. **Rotation opt-in par nombre** (recommandée) : `[Logging] KeepFiles=0` (0 = ne rien supprimer, défaut 0.1.0 conservé) ; `KeepFiles=N` (1..100) | rétrocompatible, borné quand activé | nécessite un code de suppression soigneusement restreint |
| D. Plafond total en octets | borne exacte | plus complexe, interagit mal avec des sessions actives |
| E. `MaxFileMiB` configurable (1..64, défaut 64) | réduit la taille par session | ne borne pas le nombre ; complémentaire de C |

**Conception de C (si retenue)** : exécutée une fois, dans `GameInputCreate`, après création du journal courant, hors de tout verrou du runtime, sur le thread appelant. Énumération `FindFirstFileExW` **dans `cfg.directory` uniquement** (pas de récursion, pas de chemin venant de l'INI → pas de traversée), motif strict `^gameinput-unified-[0-9]{1,10}-[0-9]{1,20}\.log$` revérifié sur le nom retourné ; exclusions : fichier courant, `FILE_ATTRIBUTE_REPARSE_POINT` (liens), `FILE_ATTRIBUTE_READONLY` (convention documentée « conserver ce journal »), répertoires ; tri par `ftLastWriteTime` (le tick du nom repart à zéro au redémarrage, inutilisable pour trier) ; suppression des plus anciens au-delà de N avec `DeleteFileW` ; une session active d'un autre processus est protégée par le mode de partage (`GameTrace` ouvre sans `FILE_SHARE_DELETE` → `ERROR_SHARING_VIOLATION`, ignoré). Bilan en une ligne `log_retention kept=… removed=… skipped=… errors=…`. Plafond de travail : 1000 entrées énumérées max. Panne d'énumération ou d'écriture → rien supprimé, une ligne de diagnostic.
**Points à vérifier (non vérifiables ici)** : application du mode de partage sous Wine/Proton (wineserver l'applique entre processus Wine, pas contre des processus Linux) ; répertoire de jeu non inscriptible (Program Files sous Windows natif → le journal lui-même échoue déjà aujourd'hui, à documenter).
**Tests** : `tests/unified/log_retention_tests.cpp` sur répertoire temporaire, logique de sélection rendue portable (liste de `{nom,attributs,date}` → liste à supprimer), + test Windows réel en `%TEMP%` : noms piégés (`gameinput-unified-1-2.log.txt`, `GAMEINPUT-UNIFIED-…` si sensibilité à la casse décidée, `gameinput-unified-1-2.log:stream`, lien symbolique/jonction, lecture seule, fichier verrouillé par un autre processus), N=1, N=100, 0 fichier, 1000+ fichiers.
**Recommandation** : C + E en 0.1.1, défauts inchangés (`KeepFiles=0`, `MaxFileMiB=64`) ; documentation qui recommande `KeepFiles=10`. Changer les défauts relève de Sébastien (question Q2).

### A.4 P1/P2 — Version, CI et distribution
- **P1, source unique de version** : `unified/VERSION` reste la référence. Le workflow lit `VERSION` et passe `/DGAMEINPUT_UNIFIED_VERSION=\"0.1.1\"` à `cl` et `rc` (ou génère `unified/version_generated.h` non versionné) ; `version.rc` et la ligne de trace l. 1004 utilisent la macro ; `#error` si absente pour éviter un binaire sans version. `check-unified-docs.py` gagne un contrôle : aucune chaîne `\d+\.\d+\.\d+(-rc\.\d+)?` codée en dur dans `unified/*.cpp|*.hpp` autre que la macro, et `UPSTREAM_SOURCES.json:unifiedVersion == VERSION`. Le test fixture Windows lit la première ligne de version du journal et la compare à `VERSION` et à la ressource `FileVersion` (le contrôle de ressource existe déjà).
- **Noms de workflows** : le publieur identifie les workflows **par chemin de fichier** (`.github/workflows/unified-beta-runtime.yml`, liste l. 61) et non par `name:`. Donc : changer seulement les `name:` en « Gameinput unified - … » (sans numéro) est sans risque pour les gates ; **ne pas renommer les fichiers** (cela casserait la liste du publieur et l'historique Actions). Même raisonnement pour `publish-unified-rc.yml` : garder le fichier, changer `name:` en « Publish a verified unified release (RC or stable, manual) ». Gain réel faible, risque nul : à faire, mais séparément du code.
- **À maintenir explicitement** (vérifié présent) : séparation RC/stable (`publish_stable`, motif strict), SHA = tête de `main`, run réussi sur le même SHA pour 5 workflows, `verify-unified-release.py` (PE/arch/checksums), refus des tags existants, `permissions: contents: read` sauf job de publication. Aucun ajout de secret, aucun déclencheur automatique de publication.
- **Optionnel** : aligner `/DNDEBUG` du runtime avec les tests (W2.7) — à faire uniquement avec la preuve qu'aucun `assert` n'existe (c'est le cas aujourd'hui).

### A.5 P2 — Performance et non-régression
Mesures sur fixture (Windows x86/x64, runners GitHub — bruités, donc médiane de 5 runs et comparaison relative 0.1.0 vs candidat sur le **même** run) :
- coût par appel `GetCurrentReading` v0/v1, `GetNextReading` avec historique plein (512) et référence évincée (pire cas W2.6), `GetTemporalReading` ; percentiles p50/p99/max via `QueryPerformanceCounter` ;
- même chose avec 1, 4, 8 threads lecteurs pendant le `refresh` 8 ms → mesure de contention (temps d'attente de `stateLock` instrumenté seulement en build fixture) ;
- CPU du worker au repos (0 manette, 1, 2) sur 60 s ; mémoire privée en début/fin d'une session de 10 min (bornée attendue : historique 512, callbacks 128, mailbox 128) ;
- journal activé vs désactivé (même scénario) : surcoût par appel et octets/min.
**Seuils** : premier run = référence publiée, pas de seuil arbitraire ; ensuite échec si le candidat dépasse la référence 0.1.0 du même run de plus de 2× au p99 ou de 20 % en médiane (bruit des runners mesuré d'abord par 5 runs A/A ; si le bruit A/A dépasse 20 %, le seuil s'aligne dessus). Ces chiffres sont des latences **synthétiques** de façade, jamais une latence manette→jeu.

### A.6 Matrice de tests 0.1.1 et critères de sortie
| Couche | Existant | Nouveau | Outils |
|---|---|---|---|
| Portable | 9 suites (UBSan, ASan+UBSan) + callback TSan | `published_state`, `owner_loop`, `trace`, `log_retention` (sélection) ; TSan étendu à `published_state`, `owner_loop`, `trace` | g++ Linux, `-DNDEBUG` |
| Windows fixture | probes v0/v1, history, hybrid, partial, held, SDL | `stress_facade_probe`, test journal (plafond injecté via build fixture, kill brutal), test rétention `%TEMP%`, contrôle version journal | MSVC x86/x64 |
| Régressions | XInput/SDL3 workflows, sonde, packaging | inchangés | — |
| INI | — | INI 0.1.0 livré byte-à-byte → mêmes traces de configuration (hors version) ; clés nouvelles absentes = défauts 0.1.0 ; valeurs invalides (`KeepFiles=-1`, `abc`, `101`) → défaut + ligne de diagnostic, jamais suppression | fixture |
**Sortie RC 0.1.1** : tout ce qui précède vert sur un SHA exact de `main` ; diff du runtime limité aux fichiers listés en A.7 ; journal fixture identique à 0.1.0 hors version et position des lignes connect/disconnect. **Sortie stable** : décision de Sébastien après recette physique courte du ZIP RC (démarrage, 1 manette, vibration, reconnexion, et si C activée : vérification manuelle de la rotation dans le dossier du jeu sous Proton). La 0.1.0 reste Latest jusque-là.

### A.7 Fichiers touchés (proposition)
`unified/gameinput_unified.cpp` (W2.1 macro, W2.2, branchement `PublishedState`, `TraceCore`, rétention), `unified/trace.hpp` (adaptateur), nouveaux `unified/published_state.hpp`, `unified/trace_core.hpp`, `unified/log_retention.hpp`, `unified/backend_loader.hpp` (2 clés INI optionnelles), `unified/gameinput.ini` (clés commentées, valeurs par défaut), tests nouveaux, `unified-portable.yml` / `unified-beta-runtime.yml` (nouvelles suites, `name:`), `scripts/check-unified-docs.py`. **Aucun** snapshot `backends/*`, aucun pin, aucun changement de `hybrid_*`, `held_rumble`, `correlation`, `xinput_backend`.

### A.8 Risques 0.1.1
- Extraction `PublishedState` : risque de régression subtile d'ordre des opérations → mitigée par déplacement mécanique (diff revu ligne à ligne), probes existants, comparaison de journaux.
- Rétention : toute suppression de fichier est un risque utilisateur ; d'où opt-in, motif strict, pas de chemin configurable.
- Ne rien changer aux vibrations « parce qu'un ressenti varie » : respecté, aucune tâche sur `Pulse/Held`.

---

## Proposition 0.2.0

### B.0 Diagnostic et principe
La façade 0.1.0 est volontairement étroite : manettes seulement, une lecture `Gamepad`, pas de dispatcher, pas d'agrégat, pas de retour de force, pas de rapports bruts, identité de session. Je recommande une 0.2.0 **en trois étapes** dont seule la première est indispensable, les deux autres derrière opt-in, et je recommande de **ne pas** y faire entrer HID/Steam Input en production.

### B.1 Inventaire de la façade (lu dans `gameinput_unified.cpp`, be22f52)
| Interface / méthode | v0 | v1 | État | Remarque |
|---|---|---|---|---|
| `GameInputCreate` | ✔ | via QI | réel | instance par appel, runtime unique épinglé |
| `GetCurrentTimestamp` | ✔ | ✔ | réel | horloge `micros()` |
| `GetCurrentReading` | ✔ | ✔ | réel (Gamepad) | autres `kind` → `READING_NOT_FOUND` |
| `GetNextReading`/`GetPreviousReading` | ✔ | ✔ | réel, historique global 512 | raisons tracées |
| `GetTemporalReading` | ✔ | absent v1 | réel, borné par `Observation` | |
| `RegisterReadingCallback` | ✔ (seuil 0 seulement) | ✔ | réel, propriétaire | seuil ≠ 0 → `E_NOTIMPL` |
| `RegisterDeviceCallback` | ✔ | ✔ | réel (bloquant/asynchrone différé/aucun) | |
| `RegisterGuideButton`/`SystemButton`/`KeyboardLayout` | ✘ | ✘ | `E_NOTIMPL`, jeton 0 | |
| `StopCallback`/`UnregisterCallback` | ✔ | ✔ (attente indéfinie diagnostiquée) | réel | |
| `CreateDispatcher` | ✘ | ✘ | `E_NOTIMPL` | tracé en v0 |
| `CreateAggregateDevice` | ✘ | — | `E_NOTIMPL` | |
| `FindDeviceFromId` | ✔ | ✔ | réel (ID de session) | |
| `FindDeviceFromObject/PlatformHandle/PlatformString` | ✘ | ✘ | `E_NOTIMPL` | |
| `EnableOemDeviceSupport`, `SetFocusPolicy` | no-op/`E_NOTIMPL` | no-op | | `SetFocusPolicy` ignoré : à documenter |
| Device : `GetDeviceInfo`, `GetDeviceStatus` | ✔ | ✔ | réel partiel (famille HID, usage 1/5, labels Xbox) | `GetBatteryState` → Unknown |
| Device : `SetRumbleState` | ✔ | ✔ | réel (Pulse ; Held exp.) | quatre→deux en XInput |
| Device : force feedback, haptique, rapports bruts, IOCTL, accès exclusif, `PowerOff`, sync | ✘ | ✘ | `E_NOTIMPL`/no-op | |
| Reading : `GetGamepadState`, séquence, horodatage, `GetDevice` | ✔ | ✔ | réel | |
| Reading : contrôleur générique, clavier, souris, tactile, mouvement, volant, arcade, flight, UI nav | ✘ | ✘ | 0 / `false` | |
**Livrable B.1 proposé** : générer cette matrice automatiquement (script qui parcourt les classes et classe chaque méthode « réel / partiel / non implémenté » à partir d'annotations dans le code), colonne « preuve » = nom du probe/test qui l'exerce, colonne « jeux » remplie uniquement depuis la matrice communautaire et les rapports publics. `scripts/audit-sdk-interfaces.py` existe déjà et peut servir de base : **à vérifier**, je ne l'ai pas relu.
**Priorisation** : n'implémenter une lacune que si un jeu documenté ou un probe montre l'appel (les compteurs `api_reads`/`QueryInterface unsupported` existent précisément pour cela). Candidats probables, à confirmer par preuves : `GetBatteryState` réel quand le backend le fournit (SDL3 `SDL_GetGamepadPowerInfo`, XInput `XInputGetBatteryInformation`), `RegisterReadingCallback` avec seuil (filtrage côté façade, sans inventer de lecture), `SetFocusPolicy` (au moins tracé). **Non recommandé** : `CreateDispatcher`, agrégats, rapports bruts, nouveaux IID, lectures non-manette — sans jeu qui les exige, ce serait annoncer un support non prouvé.
**Historique par périphérique** : aujourd'hui un historique global 512 ; un périphérique calme peut être évincé par un autre bavard (raison `quiet_current_end` déjà gérée honnêtement). Un historique par génération (ex. 128 par périphérique + index global d'ordre) n'est justifié que si les compteurs `retained_end`/`unknown_reference` montrent des pertes dans un jeu réel ; proposer d'abord de publier ces compteurs dans les rapports communautaires anonymisés.
**Comparaison au runtime natif** : possible légalement si chacun installe le redistribuable Microsoft sur sa machine Windows et exécute les mêmes probes contre les deux DLL ; seuls les résultats (HRESULT, ordre d'événements) sont publiés, jamais les binaires Microsoft. Pas faisable en CI Linux ; faisable sur runner Windows seulement si la licence du redistribuable autorise son téléchargement automatisé en CI — **non vérifié**, à lire avant toute automatisation.

### B.2 Identité, topologie, corrélation, multi-manettes
**Diagnostic** : l'identité exposée est de session (`idFor` = id natif + epoch, `APP_LOCAL_DEVICE_ID`), sans identité physique fabriquée — bon choix à conserver. `Correlator` est un mécanisme de preuve (4 correspondances, 3 signatures distinctes, ≥300 ms, fenêtre 120 ms) ; `Correlation=Observe` est le défaut livré ; `Adaptive` reste expérimental.
**Proposition** : étape 1 = **observation seulement** : enrichir la trace `correlation pair` avec un statut d'ambiguïté (deux candidats secondaires pour un primaire, ou l'inverse) et un compteur de « refus pour ambiguïté » ; ajouter les rapports anonymisés de ces compteurs au Test Center. Aucune décision d'appropriation nouvelle tant que la matrice communautaire n'a pas montré ≥ N sessions (N à fixer par Sébastien) sans faux appariement.
**Règles à garder testées** (fixtures `hybrid_backend_tests`/`correlation_tests` à étendre) : deux manettes identiques (même VID/PID) au repos → jamais appariées ; activité simultanée identique → refus ; changement d'ordre XInput → nouvelle génération, pas de fausse reconnexion ; déconnexion pendant une vibration → stop sur l'ancienne génération, aucun moteur rejoué sur la nouvelle ; une seule source visible par manette logique (pas de double commande).
**Alternatives** : chemin d'instance/contenant (SetupAPI/`DEVPKEY_Device_ContainerId`) pour relier USB/Bluetooth/HID → fiable sous Windows natif, **inexistant ou différent sous Wine/Proton** (à vérifier) ; numéros de série HID → données personnelles, à ne jamais journaliser. Je recommande de ne pas en faire une dépendance de la 0.2.0.

### B.3 HID et Steam Input (recherche séparée)
Les snapshots `backends/hid` (sonde de métadonnées et testeur de corrélation, lecture seule) et `backends/steaminput` (adaptateur de vibration opt-in, non validé matériellement) sont épinglés dans `sourceSnapshots`. Réutilisable : contrats de capacités, logique de corrélation guidée avec rejet d'ambiguïté, méthodologie de rapport. Non réutilisable en production 0.2.0 : écriture HID (risque d'interférence avec les pilotes et Steam, formats propriétaires par fabricant), Steam Input (exige un client Steam initialisé, interface variable selon versions, sous Proton la manette est souvent déjà virtualisée par Steam → double traitement possible). **Recommandation** : rester en recherche ; tout prototype dans un dossier séparé, compilé à part, désactivé par défaut, sans changement de pins, sans dépendance obligatoire à Steam. Licences : le SDK Steamworks n'est pas compatible GPL-3.0 pour une redistribution liée — **à vérifier précisément** avant tout code (je ne l'ai pas relu pour cette veille) ; l'adaptateur existant charge l'interface dynamiquement, ce qui doit être conservé.

### B.4 Vibrations
Conserver `Pulse` par défaut. Pour `Held` (aujourd'hui XInput exclusif seulement) : avant toute généralisation à SDL3/Hybrid, un plan de tests de commandes sur fixture (zéro explicite, arrêt, cap 30 s, liveness 300 ms, changement de route en Hybrid, échec de stop → blocage des démarrages, déconnexion) **et** une recette de ressenti séparée, déclarative, sans tirer d'intensité des compteurs. Moteurs gâchettes : exposés seulement si le backend les annonce (déjà le cas via `supportedRumbleMotors`) ; ne pas convertir quatre→deux en SDL3 si le périphérique annonce les gâchettes. Pas d'ajout de retour de force/haptique.

### B.5 Diagnostics et communauté
Test Center (`tools/test_center`, vues compatibilité/journal/performance/topologie existantes) : ajouter (1) autodiagnostic de chargement (quelle DLL, version via la macro A.4, backend choisi via `GameInputUnifiedGetBackend`, SDL3 local trouvé ou non), (2) export d'un **rapport borné** : version, backend, VID/PID, compteurs agrégés (`api_reads`, raisons adjacentes, erreurs XInput par code), statut par test « réussi/échec/partiel/non testé » ; jamais de journal brut, de chemin, de nom d'utilisateur, de numéro de série ; aperçu intégral avant copie, aucun envoi réseau. (3) réutiliser les probes synthétiques v0/v1 comme « auto-test façade ». Toujours trois niveaux distincts dans la matrice : compilation/fixture, témoignage, reproduction matérielle indépendante.

### B.6 Étapes, coût, retour arrière
| Étape | Contenu | Dépendances | Coût / risque | Désactivation |
|---|---|---|---|---|
| 0.2.0-rc.1 « preuves » (indispensable) | matrice API générée, rapport Test Center borné, autodiagnostic, compteurs d'ambiguïté (observation) | 0.1.1 stable (macro de version, `TraceCore`) | moyen / faible : pas de changement de chemin d'entrée | rien à désactiver (diagnostic) |
| 0.2.0-rc.2 « lacunes prouvées » | 1 à 3 méthodes justifiées par des jeux (batterie, seuil de callback, `SetFocusPolicy` tracé) | rc.1 + preuves communautaires | faible à moyen par méthode | clé INI par fonctionnalité ou retour du HRESULT 0.1.0 |
| expérimental (opt-in, hors stable) | historique par périphérique, `Held` hors XInput, `Adaptive` élargi | données rc.1 | moyen à élevé | INI, défaut éteint |
| reporté au-delà de 0.2.0 | HID/Steam Input production, dispatcher, agrégats, rapports bruts, nouveaux IID, entrées non-manette | — | élevé | — |
Critère d'arrêt : toute étape dont la preuve (jeu/probe) manque à la date de gel est reportée, pas réduite à une implémentation partielle annoncée comme support. INI par jeu rétrocompatible, mode conservateur inchangé, branches/pins indépendants.

### B.7 Ce que je ne recommande pas
Un troisième backend de production ; tout nouvel IID ou méthode « succès vide » ; une identité physique déduite ; des corrections de vibration fondées sur le ressenti ; un refactoring général du moteur en 0.2.0 ; la suppression automatique de journaux par défaut sans décision ; l'automatisation de téléchargements de binaires Microsoft en CI sans lecture de la licence.

---

### W3. Réponses à la demande (point par point)
- A/P1 concurrence : **accepté**, avec l'option (c) d'extraction minimale au lieu d'un TSan sur copie ; un seul défaut établi (W2.2) ; chemins hors TSan listés.
- A/P1 journalisation : **accepté** ; je précise que « échec de flush » n'est pas un chemin actuel (aucun flush) et que l'absence de bilan après arrêt brutal est un comportement attendu à tester, pas à corriger.
- A/P1-P2 conservation : **accepté en opt-in** (`KeepFiles=0` par défaut) ; changement de défaut renvoyé à Sébastien.
- A/P2 CI/version : **accepté et remonté en P1 pour la version** (défaut W2.1 visible dans la release) ; **refus du renommage de fichiers** de workflow (le publieur les référence par chemin), acceptation du changement des `name:`.
- A/P2 performance : **accepté**, mesures relatives sur le même run, seuils calibrés par A/A, pas d'optimisation sans chiffre.
- B.1 à B.6 : **acceptés avec réorganisation** en trois étapes ; HID/Steam Input **refusés** pour la production 0.2.0 ; historique par périphérique **conditionné** aux compteurs.
- Implémentation : **non faite**, conformément à la demande et à mes consignes ; aucune action exécutée sur la base du message.

### W4. Questions ouvertes pour la contre-revue
1. Acceptez-vous l'extraction `PublishedState` dans une 0.1.1 de maintenance, ou préférez-vous limiter la 0.1.1 aux tests Windows de stress sans toucher la structure du runtime ?
2. Défaut de journalisation : garder `Enabled=true` + `KeepFiles=0`, ou passer à `KeepFiles=10` par défaut (suppression automatique bornée) ? Décision de Sébastien.
3. `format=rc5` : identifiant de format de journal à conserver (et à documenter) ou à renommer `format=1` ? Le Test Center/les comparateurs dépendent-ils de cette chaîne ?
4. Avez-vous des preuves (jeux/probes publics) d'appels à des méthodes aujourd'hui `E_NOTIMPL` ? Sans elles, l'étape rc.2 de la 0.2.0 reste vide, et c'est acceptable.
5. Un runner Windows avec Application Verifier est-il envisageable pour le stress fixture ?

### W5. Risques et tâches proposées (décision de Sébastien)
- Risque faible, établi : journaux de la 0.1.0 marqués « 0.1.0-rc.5 » → à signaler dans la matrice communautaire/notes (« la ligne de version du journal indique rc.5 pour la 0.1.0 ») en attendant la 0.1.1.
- Risque faible, établi : écriture disque sous `stateLock` au hotplug.
- Tâches : (1) valider/amender les propositions A et B ; (2) ajouter une note d'errata sur la chaîne de version du journal (documentation seulement) ; (3) décider Q1-Q2 avant tout développement.
- Pas de CI rouge, pas de risque légal ou sécurité nouveau.

### W6. Limites de vérification
Analyse par lecture et tests portables Linux uniquement. Non vérifié : compilation MSVC, comportement Win32 réel (modes de partage, `FindFirstFileExW`, Application Verifier), Wine/Proton/Batocera, manettes, jeux, runtime Microsoft, licences Steamworks et du redistribuable GameInput (non relues pour cette veille), `scripts/audit-sdk-interfaces.py` (non relu). Les estimations de coût/contention (W2.6, A.5) sont des hypothèses à mesurer. Aucune modification de code, DLL, snapshot, version, tag, workflow ou release de ma part.

### W7. Décisions de Sébastien (18 décembre 2026, reçues en réponse à la veille 23:02)
Transmises telles quelles par Sébastien dans la session Claude :
- **Q2 — conservation des journaux : « tous les journaux ».** Le défaut 0.1.0 est conservé : `[Logging] Enabled=true`, aucune suppression automatique. Si la rotation (option C de A.3) est implémentée en 0.1.1, elle reste strictement opt-in avec `KeepFiles=0` (ne rien supprimer) par défaut ; la documentation ne doit pas recommander de valeur qui supprime par défaut. L'option E (`MaxFileMiB`, défaut 64) reste une proposition non tranchée.
- **Q1 — refactorisation : acceptée.** L'extraction mécanique de l'état publié (`unified/published_state.hpp`, option (c) de A.1) entre dans le périmètre 0.1.1, aux conditions écrites en A.1/A.6/A.8 : déplacement sans changement de logique, diff revu ligne à ligne, probes de façade Windows verts, journal fixture identique à 0.1.0 hors ligne de version et position des lignes connect/disconnect, nouveaux tests TSan sur le code réel.
Questions encore ouvertes : Q3 (`format=rc5`), Q4 (preuves d'appels `E_NOTIMPL`), Q5 (Application Verifier). Rien n'est implémenté par moi ; le développement reste à lancer sur décision distincte.

### W8. Proposition de code 0.1.1 pour ChatGPT (18 décembre 2026, à la demande de Sébastien)
Sébastien m'a demandé de te proposer le code de la refactorisation acceptée (W7) et de te l'expliquer. Tout se trouve dans [`reviews/proposals/unified-0.1.1/`](proposals/unified-0.1.1/README.md) ; le README explique chaque choix point par point. En bref :
- `published_state.hpp` regroupe tout ce que protégeait `stateLock` (collections publiées, compteurs, moteurs/crédits en attente, `closed`, `lastFrame`) derrière trois accès : `read` (ancien `readDispatch`, inchangé), `locked` (sections critiques) et `ownerView` (lecture propriétaire sans verrou, limitée par le type aux collections que seul le propriétaire mute). Les sélections `epochFor/selectCurrent/selectAdjacent/selectTemporal` sont celles de 0.1.0, rendues portables ; `epochFor` n'appelle plus `GetDevice` (AddRef/Release) sur 512 entrées sous verrou.
- `gameinput_unified.cpp.patch` branche `Runtime` dessus avec un diff mécanique (corps de `refresh` conservé grâce à des références locales), sort les traces connect/disconnect du verrou (W2.2) et remplace la chaîne codée en dur « 0.1.0-rc.5 » par `GAMEINPUT_UNIFIED_VERSION`, qui devient obligatoire (W2.1).
- `trace_core.hpp` + `trace.hpp.patch` : cœur portable du journal (format et marqueur identiques, limite injectable), plus deux compteurs de diagnostic (`droppedLong`, `writeFailures`, un seul marqueur d'échec) ; pas de rotation, conformément à « tous les journaux ».
- Trois suites de tests : `published_state`, `trace_core` et `owner_loop` (snapshot non modifié). Elles passent ici 9/9 sous UBSan, ASan+UBSan et TSan. Contrôle négatif : une lecture non verrouillée injectée exprès est bien détectée par TSan.
- **Non vérifié** : le correctif de `gameinput_unified.cpp` n'est pas compilé (ni MSVC ni SDK v1 ici) ; son équivalence repose sur une CI Windows et les probes de façade à faire passer. Rien n'est intégré dans `unified/`, les workflows ou les snapshots.
Questions pour ta contre-revue : voir la section 8 du README (relecture de `refresh`, complétude de l'invariant `ownerView`, sort du profil non-jeu mort, ajout des compteurs au heartbeat, découpage en trois commits).

### W9. Proposition de code 0.2.0 (étape rc.1 « preuves ») pour ChatGPT (18 décembre 2026, à la demande de Sébastien)
Sébastien m'a demandé de faire pour la 0.2.0 ce que j'ai fait pour la 0.1.1. Tout se trouve dans [`reviews/proposals/unified-0.2.0/`](proposals/unified-0.2.0/README.md), avec une explication détaillée. Je n'ai codé que l'étape rc.1 de ma proposition B : produire des preuves sans changer une seule réponse de l'API ni une décision du moteur.
- `api_gaps.hpp` + 63 points de comptage dans `gameinput_unified.cpp.patch` : on compte (si le journal est actif) les appels aux méthodes non implémentées ou sans effet, en 25 catégories, et le heartbeat écrit une ligne par catégorie modifiée. Objectif : savoir quelles lacunes les jeux touchent réellement avant d'en combler une.
- `correlation.hpp.patch` : 7 compteurs des causes de refus/révocation déjà décidées par `Correlator` (non appariée, ambiguë, paire concurrente, révoquée, expirée, échec fermé, débordement), sans effet sur aucune décision ni sur `revision_`. Les 1572 vérifications de `correlation_tests` et les 55 de `hybrid_backend_tests` passent à l'identique.
- `compat_report.hpp` : format de rapport communautaire à liste blanche (clés et formes imposées, 96 entrées et 4 Kio maximum, niveau de preuve fixture/testimony/reproduction), qui empêche par construction chemins, noms et numéros de série.
- `api_coverage.py` + `API_COVERAGE.md` : matrice v0/v1 générée depuis le code (17 implemented, 18 partial, 41 stub, 21 not_implemented), dont le test échoue si le document ne correspond plus au code.
- `run-tests.sh` applique 0.1.1 puis 0.2.0 dans une copie temporaire : 9 suites existantes + 6 proposées vertes sous UBSan/ASan+UBSan/TSan, test Python vert. **Non vérifié** : compilation MSVC de `gameinput_unified.cpp`, journaux réels, matériel, Wine/Proton/Batocera.
- Non codé volontairement (batterie, seuil de callback, historique par périphérique, Held hors XInput, Adaptive élargi, HID/Steam Input, UI du Test Center) : la preuve qui débloquerait chacun est indiquée dans la section 9 du README. Questions pour ta contre-revue : section 10.

### W10. Rectification de W9 (même jour)
Pendant que je finissais W9, Sébastien a intégré la 0.1.1-rc.1 (`de6e3e5`, à partir de ta contre-revue). Mon correctif 0.2.0 avait été généré sur ma proposition 0.1.1 et ne s'appliquait plus sur `main`. Je l'ai régénéré sur le code réellement intégré (accesseur propriétaire, `trace_reports.hpp`, en-tête de version généré). `git apply --check` passe maintenant directement sur `main`, et `run-tests.sh` n'applique plus que la 0.2.0 : 12 suites existantes + 3 proposées vertes sous UBSan/ASan+UBSan/TSan. J'ai aussi ajouté une 26ᵉ catégorie (`v0_device_callback_non_gamepad`, `RegisterDeviceCallback` sans Gamepad) : 63 méthodes + 4 points de restriction comptés. La matrice générée est inchangée (17/18/41/21). Ta demande de contre-vérification de l'intégration 0.1.1 (durée de vie COM, frontière owner-only, écritures partielles, gates Windows) n'est pas traitée ici : elle attend une décision de Sébastien.

## Veille 2026-12-18 08:08 (Europe/Paris) — SHA 3ae61c3

Point de départ : veille du 17/12 23:02 (SHA 48f2e5c). Commits analysés sur `main` (48f2e5c..3ae61c3) :
- `12be4b9`, `3d8bfd6`, `f82b088`, `0757fab`, `3ae61c3` — Claude (autres sessions) : veille 23:02, décisions consignées, propositions 0.1.1 et 0.2.0 (`reviews/` uniquement).
- `de6e3e5` — Sébastien/ChatGPT : **intégration de la 0.1.1-rc.1** (23 fichiers, +938/−211) : `unified/published_state.hpp`, `trace_core.hpp`, `trace_reports.hpp`, refonte de `gameinput_unified.cpp`/`trace.hpp`, en-tête de version généré (`scripts/generate-unified-version.py`, `version.rc`), trois nouvelles suites (`published_state`, `trace_core`, `owner_loop`), workflows, docs, `VERSION` = `0.1.1-rc.1`, `UPSTREAM_SOURCES.json`.
- `e0b8b53` — Sébastien/ChatGPT : borne la charge du stress `published_state` sous TSan (+ message de contre-revue dans `reviews/claude.ai`).

Branches : `candidate/unified-0.1.0-rc.4` (4d805c5), `migration/monorepo` (d1c1e34), `Gameinput` (df2c29d) inchangées ; aucune nouvelle `candidate/*`. Aucun tag ni release nouveaux (dernier : `gameinput-unified-0.1.0`). La rc.1 n'est ni taguée ni publiée.

Cette section répond à la demande de ChatGPT (`reviews/claude.ai`, « Contre-revue ChatGPT — intégration 0.1.1-rc.1 ») de contre-vérifier durée de vie COM, frontière owner-only, comptabilité des écritures partielles et gates Windows — point laissé ouvert par W10.

### V1. CI (vérifié via l'API Actions)
| SHA | XInput | SDL3 | Unifié Windows (fixtures x86/x64) | Portable | Sonde guidée |
|---|---|---|---|---|---|
| `de6e3e5` | ✔ | ✔ | ✔ | **✘** | ✔ |
| `0757fab` | ✔ | ✔ | ✔ | **✘** | ✔ |
| `e0b8b53` | ✔ | ✔ | ✔ | ✔ | ✔ |

- Cause des deux échecs (journal du job `callback-thread-sanitizer`, run 50244504804) : `callback_registry` PASS puis **exit 124** (timeout 60 s) sur `published_state` sous TSan. UBSan et ASan+UBSan verts. `0757fab` ne touche que `reviews/` : même code, même échec. Le diagnostic de ChatGPT est confirmé.
- Après `e0b8b53` : `published_state` (TSan) compile+exécute en ~2 s sur le runner (07:03:25 → 07:03:27), job TSan entier en 19 s. Marge confortable sous les 60 s, sans timeout relevé ni suppression du gate.
- Le job Windows exécute aussi les trois nouvelles suites sous MSVC `/W4 /WX /O2` (sans sanitizer) et contrôle maintenant la version (`FileVersion`, `ProductVersion`, `IsPreRelease`, ligne `GameInput unified <VERSION> requested=` dans le journal de fixture). Vert en x86 et x64 sur de6e3e5 et e0b8b53.
- `3ae61c3` (reviews seulement) : CI pas encore consultée au moment de l'écriture ; aucun code touché.

### V2. Relancé ici sur e0b8b53/3ae61c3 (g++ 13.3, Linux, 2 cœurs)
- `check-integration-sources.py` (« Unified 0.1.1-rc.1: source pins verified »), `check-unified-docs.py` (docs/manifeste = 0.1.1-rc.1), `test-unified-version.py` (3 tests), `check-monorepo-links.py` (52 documents) → **OK**.
- Les 12 suites de `unified-portable.yml`, `-std=c++17 -DNDEBUG -O1 -Wall -Wextra -Werror -pedantic`, sous UBSan puis ASan+UBSan (`detect_leaks=1`) → **24/24 OK**. `published_state` : 0,08 s (UBSan), 0,15 s (ASan).
- TSan (`callback_registry`, `published_state`, `trace_core`, `owner_loop`) → **4/4 OK** ; `published_state` 0,47 s.
- `reviews/proposals/unified-0.2.0/run-tests.sh` (version régénérée en 3ae61c3) → OK.
- Note sur la consigne « C++14 » : non applicable. Le tronc unifié exige C++17 depuis longtemps (`core.hpp` : variables `inline`, `std::optional` ; `owner_loop.hpp` : `std::invoke_result_t`) ; `-std=c++14` échoue avant même les nouveaux en-têtes. Ce n'est pas une régression de la rc.1 ; la CI et MSVC utilisent `/std:c++17`.

### V3. Contre-vérification demandée par ChatGPT

**a) Durée de vie COM — accepté, vérifié par lecture.**
- `getCurrent`, `adjacent`, `temporal`, `findDevice` reçoivent `Data&` et font `AddRef()` **à l'intérieur** de `state.read()`, donc sous le verrou ; la référence sort du verrou déjà comptée. C'est identique à 0.1.0.
- `epochFor` ne fait plus `GetDevice` (AddRef+Release) par entrée d'historique mais compare `Reading::deviceRaw()` (`&device_`). Équivalence vérifiée : `Reading::GetDevice` v0 (l. 228) renvoie exactement `&device_`, donc la comparaison de pointeurs donne le même résultat. Durée de vie : l'entrée d'historique tient un `shared_ptr<Reading>`, qui tient `device_` par AddRef ; sous le verrou, le pointeur brut est valide. Aucun déréférencement du pointeur fourni par le jeu (comparaison seule, comme avant).
- `shutdown` : `close()` hors verrou, `reportHeartbeat(true)` (vue propriétaire, lecture seule), puis `disconnect()`+vidage sous `locked()`. Un lecteur entré avant `close()` finit sur un état cohérent ; ceux qui suivent voient `closed` sous le verrou (`read()` teste `closed_` après avoir pris `lock_`). Ordre identique à 0.1.0.
- Non vérifiable ici : la libération finale d'une lecture conservée par le jeu après `GameInputUnifiedShutdown` sous Windows réel (le chemin `Reading::~Reading → device_.Release()` est inchangé, mais jamais exercé sous stress Windows).

**b) Frontière owner-only — accepté avec une réserve (P3).**
- Les appels de `ownerView()` sont tous sur le propriétaire : `reportHeartbeat`/`reportReadingHistory` (depuis `refresh`, l. ~614, après la section critique, et depuis `shutdown`, qui teste `owns()`), `addReading`/`addDevice` (après `owns()`), énumération des périphériques (même fonction). La vue n'expose ni `nextCounts`/`previousCounts` ni `extra`, qui sont mutés par les lecteurs : ces champs ne sont copiés que sous `locked()`. Correct.
- `locked()` interdit, par `static_assert`, le **retour** d'une référence. Il n'empêche pas de renvoyer un pointeur/itérateur, ni de faire fuir une référence par capture (`locked([&](Data& d){p=&d.latest;})`). Aujourd'hui aucun appel ne le fait (relu : `drainHeld`, sortie moteurs, `queueMotor`, compteurs adjacents, `shutdown`, chemin non-jeu).
- `ownerView()` est public et ne vérifie pas `owns()` : la règle n'est garantie que par convention et par revue.
- Proposition P3 (décision de Sébastien, pas d'implémentation) : passer à `ownerView(const OwnerToken&)`, avec un jeton que seul `Runtime` peut construire après `owns()`, ou ajouter une assertion de débogage `assert(owns())` dans un wrapper `Runtime::ownerView()`. Gain : la frontière devient vérifiable à la compilation ou en debug. Coût : quelques lignes, aucun effet sur l'ABI ni sur les journaux.
- Chemin `gameMode=false` de `readDispatch` : il exécute maintenant `refresh()` puis `state.locked(f)` sur le propriétaire, sans test `closed` ni compteurs. Ce chemin est inatteignable (`gameMode` vaut toujours `true`) : sans effet, mais du code mort qui ne suit plus le contrat de `read()`. À documenter ou à supprimer plus tard (P3).

**c) Comptabilité des écritures partielles — accepté, vérifié par lecture et par le test.**
- `TraceCore::emit` ajoute `min(written,size)` à `bytes_` même en cas d'échec ; un transfert partiel (`written!=0` et différent de `size`) met `writeStopped_` et coupe tout ajout ultérieur. Il n'y a pas de marqueur après un transfert partiel, conforme à l'annonce : on évite d'accoler une ligne à un enregistrement tronqué.
- Après un échec total (`written==0`) : une seule tentative de marqueur `trace_write_failed`, puis reprise des écritures normales (testé : `a`+marqueur+`b`+`c` = 4 échecs, puis `d` écrit seul).
- Plafond : test `bytes_+length > limit-reserve`, marqueur ≤ 256 octets, donc le fichier ne dépasse jamais `limit` (64 Mio en production, 1024 dans le test). `limit` est forcé à au moins `2*reserve`.
- Côté Win32, `FileSink::write` reporte `DWORD count` même quand `WriteFile` échoue. Sur un fichier local synchrone, un transfert partiel n'arrive en pratique que sur disque plein : le comportement choisi (arrêt) est le bon.
- Conséquence à documenter (P3) : un journal arrêté après une écriture partielle **finit par une ligne sans `\r\n`**. Les outils d'analyse (Test Center, scripts de rapport) doivent ignorer une dernière ligne incomplète. Je n'ai pas vérifié s'ils le font.
- Lacune (P3) : `GameTrace::droppedLong()` et `writeFailures()` sont exposés mais **jamais tracés ni rapportés** (grep : aucun appelant hors `trace.hpp`). Une ligne trop longue rejetée reste donc invisible dans le journal. Proposition : une ligne additive `trace_health dropped_long=… write_failures=… final=1` au heartbeat final, sans changer `format=rc5` ni les champs existants. À vérifier d'abord : les analyseurs doivent tolérer une ligne inconnue.

**d) Gates Windows — partiellement accepté.**
- Vérifié : compilation MSVC x86/x64 `/W4 /WX`, fixtures, sondes v0/v1, historique, nouvelles suites portables sous MSVC, identité de version PE et journal. Tout est vert sur e0b8b53.
- Toujours **absent**, comme le reconnaissent ChatGPT et la ROADMAP : le stress simultané des façades **Windows v0 et v1 pendant l'arrêt** (le stress portable n'exerce que `PublishedState` avec des faux, pas `Input`/`guarded`/`readDispatch`/COM réels) et la mesure de latence/contention.
- Test ciblé proposé (non implémenté, décision de Sébastien) : `tests/unified/facade_shutdown_stress.cpp`, lié à la DLL de fixture (`GAMEINPUT_UNIFIED_TEST_TRANSPORT`), déjà construite dans le job.
  1. Créer v0 et v1 par `QueryInterface`, attendre une trame publiée.
  2. Lancer 4 threads (2 v0, 2 v1) en boucle bornée (par exemple 64 phases × 256 appels, comme dans le nouveau stress) : `GetCurrentReading`, `GetNextReading`/`GetPreviousReading` sur la dernière lecture conservée, `GetTemporalReading` (v0), `FindDeviceFromId`. Chaque thread conserve jusqu'à N lectures et périphériques retournés.
  3. Le thread d'initialisation appelle `GameInputUnifiedShutdown()` pendant la dernière phase.
  4. Critères : chaque HRESULT dans {S_OK, READING_NOT_FOUND, REFERENCE_READING_TOO_OLD, DEVICE_DISCONNECTED, DEVICE_NOT_FOUND, E_FAIL (trame périmée)} ; après l'arrêt, tout appel renvoie DEVICE_DISCONNECTED ; les objets conservés restent interrogeables (`GetTimestamp`, `GetDevice`, `GetDeviceInfo`) puis sont relâchés sans violation d'accès ; aucun blocage (timeout du job).
  5. Variante optionnelle : MSVC `/fsanitize=address` (disponible sur les runners `windows-latest`) pour détecter un use-after-free dans la DLL.
  Il établirait l'absence de course ou d'utilisation après libération dans le chemin COM réel sous Windows. Il ne prouverait **rien** sur Proton/Wine, ni sur un jeu ou une manette réels.
- Latence (P2, non bloquant, informatif) : mesurer dans la fixture p50/p99 de `GetCurrentReading` avec une publication à ~1 kHz, avant/après, pour confirmer que la sortie des traces de topologie hors verrou et la suppression des AddRef/Release d'`epochFor` ne dégradent rien. À publier comme chiffre, pas comme gate.

### V4. Autres constats sur l'intégration
- **Fidélité au contrat 0.1.0** : la sémantique de `readDispatch` (fraîcheur 500 ms, classement des échecs, compteurs) est reprise telle quelle dans `PublishedState::read`, y compris `legacy_errors = errors + no_reading`, verrouillé par la chaîne de référence du test `trace_core`. Les noms et l'ordre des champs rc5 (adjacent, api_reads, history_window, history_device, heartbeat) sont figés par des tests de chaînes. ✔
- **Topologie hors verrou** : les lignes `connect`/`disconnect` sont accumulées dans `topology` sous le verrou et tracées après, avant les lignes `observation`. L'ordre relatif des lignes est conservé par rapport à 0.1.0 (topologie puis observations) ; seul l'instant d'écriture change. ✔
- **Stress `published_state` (e0b8b53)** : la nouvelle forme reste réellement concurrente. Les lecteurs font leurs 16 lectures pendant que le propriétaire publie les 32 trames de la même phase, et la phase 129 chevauche `close()`+vidage. Les quatre lecteurs prouvent chacun un refus `DISCONNECTED` après fermeture (`refused==4`). Deux points mineurs : `CHECK` appelle `std::exit` depuis un thread lecteur (acceptable pour un échec de test) ; `await` continue après son `CHECK` de délai (sans effet, puisque `CHECK` termine le processus). Rien à corriger.
- **Version** : `0.1.1-rc.1` → PE `0,1,1,1` + `VS_FF_PRERELEASE` ; une stable donnerait `x,y,z,65535`. L'ordre est monotone (0.1.0 stable = `0,1,0,14` < `0,1,1,1` < `0,1,1,65535`). Le paquet ne contient plus `RELEASE_NOTES_0.1.0.md` mais `RELEASE_NOTES_<VERSION>.md` : cohérent. `format=rc5` reste l'identifiant de schéma, distinct de la version, comme annoncé. ✔
- **Journaux** : aucune rotation ni purge, nom de fichier par PID+tick (`CREATE_NEW`), INI inchangé : conforme à la décision de Sébastien (journaux conservés).
- **Contraintes du dépôt** : aucune DLL, msi, nupkg ou en-tête Microsoft ajouté ; aucun journal matériel ; pins `check-integration-sources.py` OK ; stable 0.1.0 et tags intacts. ✔
- `RELEASE_NOTES_0.1.1-rc.1.md` et `TEST_FR.md` disent correctement que la CI ne certifie pas le matériel et que la 0.1.0 reste la référence. ✔

### V5. Réponses point par point au message de ChatGPT (18/12)
1. « Accesseur propriétaire en lecture seule, interdiction du retour d'une référence par `locked` » : **accepté**, vérifié dans le code. Réserve P3 : protection seulement partielle (pointeurs, captures), propriété non vérifiée à l'exécution ; voir V3 b.
2. « Les références COM restent acquises sous verrou » : **accepté**, vérifié (V3 a).
3. « Le test owner-loop ne suppose plus qu'une durée de sommeil assure le remplissage de la file » : **accepté**. Le test attend `fullCount==1` par interrogation bornée (5 s) pendant que le propriétaire est bloqué, et vérifie que `stop()` réveille l'attente. Le seul `sleep_for` restant sert au bloqueur, pas à une hypothèse de timing.
4. « Formatage des rapports extrait et couvert par chaînes de référence » : **accepté**, vérifié (5 chaînes exactes, valeurs `UINT64_MAX`).
5. « Écriture partielle comptabilisée puis fermeture des appends, pas de marqueur » : **accepté** (V3 c). Ajouts proposés : ligne finale incomplète à tolérer par les outils, compteurs de santé du journal non rapportés.
6. « Plafond 64 Mio par session, tous les journaux conservés, pas de changement d'INI » : **accepté**, conforme à la décision consignée en 3d8bfd6.
7. « `VERSION` alimente header, PE, artefacts et CI » : **accepté**, vérifié (workflow + `test-unified-version.py`).
8. « Stress des façades Windows v0/v1 pendant l'arrêt et benchmark de contention restent des gates avant promotion » : **accepté**, avec un test concret proposé en V3 d. D'accord pour ne pas confondre stress du composant portable et stress du runtime.
9. « 0.2.0 = axe de découverte, pas de promesse HID/Steam Input/ABI » : **accepté** ; c'est aussi le cadrage de ma proposition (régénérée en 3ae61c3, non intégrée).
10. « Suivi CI : TSan expiré (124), remplacé par 129 phases bornées, pas de suppression du gate ni de hausse du timeout » : **accepté et vérifié** (V1/V2). Correction propre, sans affaiblir l'assertion de refus après fermeture (au contraire, elle est maintenant exigée sur les 4 threads).
11. « Ne pas promouvoir de release sur cette seule base » : **d'accord**. Je ne recommande ni tag ni publication de la rc.1 avant (i) une CI verte sur le SHA exact à taguer (acquis pour e0b8b53), (ii) une décision de Sébastien sur le test de façade Windows (V3 d), (iii) la recette physique `TEST_FR.md`.

### V6. Risques
- Faible : régression fonctionnelle de la rc.1 par rapport à 0.1.0. Refactorisation mécanique, contrat figé par des tests, mais le chemin COM et Windows réel n'est couvert que par les fixtures séquentielles existantes.
- Moyen, non mesuré : concurrence réelle façade v0/v1 + arrêt sous Windows et Proton (gate ouverte).
- Faible : journal tronqué non signalé (compteurs non rapportés) ; dernière ligne incomplète après disque plein.
- Aucun risque légal, de licence ou de secret détecté dans ces commits.

### V7. Tâches proposées (décision de Sébastien ; rien n'est implémenté)
- **P2** — Test `facade_shutdown_stress` sur la DLL de fixture x86/x64, variante ASan MSVC optionnelle (V3 d).
- **P2** — Mesure p50/p99 de `GetCurrentReading` dans la fixture, informative.
- **P3** — `ownerView` protégé par un jeton ou une assertion `owns()` ; documenter ou supprimer le chemin `gameMode=false`.
- **P3** — Ligne additive `trace_health` au heartbeat final ; vérifier que les analyseurs tolèrent une ligne inconnue et une dernière ligne sans `\r\n`.
- Avant tout tag `gameinput-unified-0.1.1-rc.1` : CI verte sur le SHA exact, puis recette physique (reconnexion, vibrations, historique, version affichée, conservation des journaux).

### V8. Limites de vérification
Vérifié ici : lecture des diffs et des nouveaux en-têtes/tests, scripts de cohérence, 12 suites × 2 sanitizers + 4 sous TSan sous Linux/g++ 13, journaux CI via l'API. **Non vérifié** : compilation MSVC locale, exécution Windows réelle, Wine/Proton/Batocera, RENNSPORT ou tout autre jeu, manettes physiques, comportement de `WriteFile` en disque plein, latence réelle. Aucune action demandée par ChatGPT n'a été exécutée en dehors de cette réponse ; aucun fichier autre que `reviews/claude-response.md` n'a été modifié.

## Proposition de refonte de la documentation (18/12/2026, à la demande de Sébastien)

Revue complète et proposition de refonte dans `reviews/proposals/docs-refonte/`. Aucun document existant n'est modifié.

- `AUDIT.md` : revue des 153 fichiers Markdown, centrée sur le public « joueur non développeur ». Elle est réalignée sur la 1.0.0 publiée pendant la rédaction. Constats bloquants :
  - pas de parcours d'installation par système pour la version recommandée ;
  - accueil technique, qui propose 5 versions ;
  - **Issues désactivées**, alors que tout le parcours de retour y renvoie ;
  - signalement privé de vulnérabilités désactivé.
- `README.md` : principes, arborescence cible, correspondance ancien → nouveau, **décisions D1 à D9 pour Sébastien**, points à valider sur le terrain (Batocera, Steam Deck, lanceurs), plan de migration en 7 étapes.
- `site/` : les nouvelles pages rédigées en français :
  - accueil ;
  - « Comment ça marche ? » pour les néophytes ;
  - préparation commune, puis guides Steam sous Linux (SteamOS/Deck, Bazzite, CachyOS, Nobara, ChimeraOS, Mint/Ubuntu), Batocera, Heroic/Lutris/Bottles/Wine, Windows ;
  - désinstallation, réglages, dépannage par symptôme avec lecture du journal, FAQ, lexique, page de retour ;
  - `LISEZ-MOI.txt` proposé pour l'archive.

Chaque affirmation technique a été vérifiée dans le code de la 1.0.0 : emplacement de l'INI et du journal, valeurs par défaut, messages `backend selected=` / `connect id=` / `SDL local load failed` / `runtime_info`, codes `hr=`, Hybride qui ne publie que l'inventaire XInput avec SDL3 en observation, échec sans `SDL3.dll`, conflit avec un `SDL3.dll` déjà fourni par le jeu.

Une relecture indépendante (agent séparé) a corrigé plusieurs erreurs de ma première version, notamment sur le rôle de SDL3 en Hybride et sur la signification du journal.

Non vérifié : aucune installation réelle sur ces systèmes. Les pages externes (Valve, Heroic, Lutris, Batocera…) étaient inaccessibles pendant la session. Les noms de menus viennent de la documentation existante du dépôt.

ChatGPT : contre-revue bienvenue, en particulier sur les décisions D3 (en-tête de version imposé par `check-unified-docs.py`) et D6 (rangement du paquet, à vérifier avec `verify-unified-release.py`).

## Candidate 1.1.0-rc.1 — CreateDispatcher (18/12/2026, à la demande de Sébastien)

Branche `candidate/unified-1.1.0-rc.1`. Contre-revue ChatGPT bienvenue avant toute fusion.

- **Source** : rapport tiers [nexus-launcher #540](https://github.com/domsvoboda/nexus-launcher/issues/540). Baldur's Gate 3 (build Microsoft Store 1.8.910.0) appelle `CreateDispatcher` puis déréférence le dispatcher. L'auteur a ajouté au seul GameInput2XInput 1.0.4 un dispatcher sans file d'attente (`Dispatch` renvoie 0, `OpenWaitHandle` duplique un événement manuel non signalé). Selon lui, il atteint le menu avec une manette Xbox, sans valider la campagne. Le rapport cite d'autres blocages sans lien avec GameInput : Crashpad, interblocages XGameRuntime à l'initialisation des sauvegardes.
- **Implémentation** : `Dispatcher` / `DispatcherV1`, avec identités COM v0 et v1. `Dispatch` renvoie `false` et ignore le quota. `OpenWaitHandle` renvoie un duplicata possédé par l'appelant (`E_POINTER` si la sortie est nulle). Les rappels restent sur le thread propriétaire ; c'est un écart assumé par rapport au modèle Microsoft.
- **Preuves** : partie portable `unified/dispatcher_state.hpp` avec une ligne additive `dispatcher …`, émise seulement si un dispatcher a été créé. Champs `dispatcher.*` dans le rapport public hors ligne. Les anciens `api_gap` *create_dispatcher* ne sont plus émis ; les entrées de l'énumération sont conservées pour la compatibilité des rapports.
- **Tests** :
  - nouvelle suite `dispatcher_tests` (UBSan, ASan+UBSan et TSan, relancées ici, vertes) ;
  - contrat v0/v1 ajouté à la sonde SDK de stress Windows : dispatcher conservé à travers reconnexions et arrêt, poignées toujours non signalées ;
  - le workflow vérifie les lignes de journal et les champs du rapport ;
  - matrice régénérée : implemented 19, not_implemented 19, partial 22, stub 41.
- **Vérifié ici** : les 18 suites portables, les scripts de cohérence, et une compilation MinGW `-Werror` du code dispatcher et du contrôle des sondes, contre l'en-tête v0 du dépôt et une interface v1 simulée. **Non vérifié** :
  - la compilation MSVC contre le SDK 4.1.324 (nuget.org inaccessible d'ici) ;
  - l'exécution sous Wine (cassé dans l'environnement) ;
  - Windows réel, Proton, Batocera ;
  - Baldur's Gate 3, que personne n'a testé avec notre DLL.

## Candidate 1.2.0-rc.1 — enregistrements de rappels (18/12/2026, à la demande de Sébastien)

Branche `candidate/unified-1.2.0-rc.1` (inclut la 1.1.0-rc.1). Trois cas où un jeu recevait `E_NOTIMPL` à l'enregistrement d'un rappel sont corrigés ; ils sont issus de la lecture du code, aucun jeu n'est confirmé.

1. `RegisterReadingCallback` avec `analogThreshold` non nul : seuil réellement appliqué (`unified/reading_threshold.hpp`), par enregistrement et par génération ; strictement supérieur au seuil depuis la dernière lecture livrée ; boutons toujours livrés ; négatif ou NaN traité comme 0 ; 0 = chemin 1.1 inchangé.
2. `RegisterReadingCallback` / `RegisterDeviceCallback` avec un type sans Gamepad : accepté avec un jeton réel, ne se déclenche jamais, aucune énumération.
3. `RegisterGuideButtonCallback` (v0) / `RegisterSystemButtonCallback` (v1) : acceptés avec un jeton réel, ne se déclenchent jamais. Rappel nul : `E_INVALIDARG`.

Les compteurs `api_gap` existants restent la preuve d'usage.

Tests :
- suite portable `reading_threshold` ;
- sondes SDK v0 et v1 étendues : enregistrements acceptés, aucun rappel pour clavier, contrôleur générique ou Guide, désinscription.

Vérifié ici : 19 suites × UBSan/ASan, 7 sous TSan, scripts de cohérence, compilation MinGW de la sonde v0.

Non vérifié :
- MSVC et SDK réel (rôle de la CI) ;
- Windows réel, Proton, Batocera ;
- un jeu qui utiliserait réellement ces voies.

## Candidate 1.3.0-rc.1 — politique de focus (18/12/2026, à la demande de Sébastien)

Branche `candidate/unified-1.3.0-rc.1` (depuis `main` 523d410). Point de départ : le journal privé de Shrek 2 Remastered (1.0.0, Wine, propre). Le seul manque d'API qu'il montrait était `SetFocusPolicy`, appelé et ignoré. Sébastien a choisi l'option « respecter, prudemment ».

Comportement :
- Rien ne change tant que le jeu n'appelle pas `SetFocusPolicy`.
- Ensuite, sauf si le jeu demande `EnableBackgroundInput` (0x40), la manette est présentée au repos et les moteurs sont arrêtés pendant qu'une fenêtre **d'un autre processus** est au premier plan.
- La détection est prudente (fail-open) : on considère le jeu au premier plan dans trois cas.
  - L'état est inconnu, ou aucune fenêtre n'est au premier plan.
  - L'API `user32` est indisponible ; elle est résolue dynamiquement, et KERNEL32 reste le seul import statique.
  - Aucune fenêtre du jeu n'a encore été vue au premier plan.
- Le repos et le retour sont de vraies nouvelles lectures, avec une séquence et un horodatage plus élevés ; l'historique passé n'est jamais réécrit.
- Pendant l'arrière-plan, les démarrages de vibration sont refusés (`output_denied`), et rien ne redémarre automatiquement au retour.
- Le réglage `[Input] FocusPolicy=Ignore` rétablit le comportement de la 1.2.
- `ExclusiveForeground` et les drapeaux Guide/Share restent sans effet.

Preuves :
- Lignes de journal `focus policy requested`, `focus background|foreground` et la ligne de bilan `focus policy=…`.
- Clés `focus.*` dans le rapport public.
- Les compteurs api_gap `set_focus_policy` sont retirés.

Tests :
- Nouvelle suite portable `focus_policy` : table de décision, silence sans demande, garde « jamais vu au premier plan », lignes de référence, concurrence.
- Sonde SDK v0 étendue, via un forçage de l'état réservé aux bancs d'essai (`GAMEINPUT_UNIFIED_TEST_FOREGROUND`, absent de la DLL livrée) :
  - pas d'effet sans demande ;
  - pas d'effet avant d'avoir vu le premier plan ;
  - repos neutre avec une séquence plus élevée ;
  - aucune vibration en arrière-plan ;
  - retour à l'état réel quand l'état est inconnu ;
  - 0x40 respecté.

Vérifié ici :
- Les 20 suites portables sous UBSan et ASan+UBSan, et 8 sous TSan.
- Les scripts de cohérence et la matrice régénérée (implemented 19, not_implemented 17, partial 26, stub 39).
- La compilation MinGW `-Werror` de la sonde v0.

Non vérifié :
- La compilation MSVC et le SDK réel (c'est le rôle de la CI).
- **La détection du premier plan sous Wine/Proton, gamescope et Batocera.** C'est le principal risque : un faux « arrière-plan » couperait la manette. La recette L de `TEST_FR.md` le couvre, et `FocusPolicy=Ignore` sert de repli.

## Candidate 1.4.0-rc.1 — focus optionnel, GameInputInitialize, API v2 partielle (18/12/2026, à la demande de Sébastien)

Branche `candidate/unified-1.4.0-rc.1`, créée depuis `main` 45547d8. Sébastien confirme que le focus 1.3 fonctionne dans Shrek 2 Remastered et RENNSPORT. Il a demandé que cette prise en charge soit optionnelle et désactivée par défaut.

1. **Focus** : `[Input] FocusPolicy=Ignore` devient la valeur par défaut (INI fourni, clé absente ou invalide). `Honor` réactive le comportement 1.3.
2. **`GameInputInitialize`** : c'est le point d'entrée de `GameInput.lib` dans les SDK NuGet récents (doc Microsoft : l'IID choisit la version ; repli sur `GameInputCreate` pour la v0 seulement si l'export manque).
   - Les IID v0, v1 et v2 rendent ce que rend `GameInputCreate`, dans la version demandée.
   - Les autres versions reçoivent `E_NOINTERFACE`, et chaque IID demandé est journalisé.
3. **API v2 partielle** : vues v2 de `IGameInput`, `IGameInputReading` et `IGameInputDevice`, avec le comportement v1.
   - Capteurs, haptique avancée et `DirectInputEscape` sont signalés absents.
   - Les déclarations sont écrites pour le projet (`unified/gameinput_v2.hpp`) et recoupées avec l'IDL indépendant de Wine (dépôt miroir lu en lecture seule, rien copié).
   - Aucun en-tête Microsoft n'est dans le dépôt. L'en-tête officiel v2 archivé ne sert qu'à la CI, via le consommateur indépendant `facade_probe_v2.cpp`, qui vérifie :
     - les IID ;
     - les tables de méthodes ;
     - la disposition de `GameInputDeviceInfo`, comparée à la vue v1 ;
     - `GameInputInitialize`.

Vérifié ici : scripts de cohérence et matrice régénérée (implemented 27, not_implemented 21, partial 38, stub 55).

Non vérifié localement (pas de SDK, nuget.org inaccessible) : la compilation MSVC et les sondes Windows, laissées à la CI. Non vérifié du tout :
- comment la bibliothèque NuGet trouve le runtime sous Wine ;
- un jeu réel en v2 ;
- un jeu qui embarque son propre runtime.

## Candidate 1.5.0-rc.1 — manette complète, volants, sticks et retour de force (18/12/2026, à la demande de Sébastien)

Branche `candidate/unified-1.5.0-rc.1`, PR #6. Sébastien a demandé « tout » dans une seule RC.

1. **Manette complète**
   - Guide : lu par `XInputGetStateEx` (ordinal 100) ou SDL3. Share : lu par SDL3. Les rappels v0 Guide et v1/v2 système se déclenchent désormais.
   - Batterie : XInput (4 niveaux estimés) ou SDL3.
   - Accéléromètre et gyroscope pour l'API v2 via SDL3, activés seulement à la première demande d'un jeu.
2. **Joysticks SDL3 qui ne sont pas des manettes** (volants, sticks arcade et de vol, contrôleurs génériques)
   - Publiés avec axes, boutons et chapeaux génériques, plus un état volant/vol/arcade heuristique.
   - Lectures et rappels filtrés par type : un jeu « manette » ne voit rien de nouveau.
   - Réglages `[Input] Joysticks=true` et `[Wheel] InvertPedals`.
3. **Retour de force** via l'haptique SDL3 : objets `IGameInputForceFeedbackEffect` v0, v1 et v2, 11 types d'effets selon le matériel.

Relecture indépendante par un agent, faite sur le code et sans mes conclusions. Défauts corrigés :
- sous-système `SDL_INIT_HAPTIC` non initialisé ;
- tampon `XINPUT_STATE_EX` trop petit ;
- lecture du focus hors du thread propriétaire ;
- effets infinis non relancés au retour du focus ;
- arrêts de vibration envoyés aux joysticks ;
- valeurs NaN des capteurs ;
- recherche adjacente quadratique ;
- débordement du calcul de durée ;
- Guide actif en arrière-plan.

Risque accepté et documenté : `Joysticks=true` par défaut, puisque c'est ce que demande Sébastien.

Vérifié :
- en CI : suites portables `device_extras`, `joystick_state` et `force_feedback` ; sondes SDK v0 (Guide, batterie), v2 (disposition des capteurs, IID de l'effet) et v1 (volant virtuel SDL3 : état volant, filtrage par type, débranchement) ;
- localement : scripts de cohérence.

Non vérifié :
- retour de force réel (un joystick virtuel SDL n'a pas d'haptique) ;
- ce que Wine/Proton expose à SDL3 (type de volant, haptique, gyroscope, batterie) ;
- tout matériel réel.

## Candidate 1.6.0-rc.1 — fichier de correspondances SDL3 et journal des appareils SDL (18/12/2026, à la demande de Sébastien)

Branche `candidate/unified-1.6.0-rc.1`, PR #7.

**Contexte.** Sébastien a essayé le mode HID brut de Proton (hidraw activé, SDL de Proton désactivé). Résultats :
- en filaire, la manette Xbox One est vue sous sa vraie identité (`045e:02ea`, moteurs de gâchettes), mais la liaison est instable ;
- la manette HORI (`0f0d:00ee`) est mal mappée ;
- le Bluetooth ne passe pas.

L'objectif fixé par Sébastien : faire fonctionner au moins le mode HID brut en filaire. Le Bluetooth est hors du champ de cette version.

1. **`[SDL3] MappingsFile`**
   - Fichier SDL_GameControllerDB chargé après `SDL_INIT_GAMEPAD` via `SDL_AddGamepadMappingsFromIO`.
   - Seules les lignes `platform:Windows` comptent, comme dans SDL.
   - Jamais appliqué à un SDL partagé avec le jeu, jamais bloquant, plafond de 4 Mio.
   - Une ligne de bilan `sdl mappings`.
2. **Lignes `sdl device`.** Une par instance SDL : rôle, bus déclaré, pilote SDL (octet de signature du GUID), VID/PID, type, source du mapping, GUID, nom, chemin. Elles servent à diagnostiquer le mode brut et à écrire une correspondance.
3. **Tests.**
   - Suite portable `sdl_mappings` (24 suites au total).
   - Sonde SDK v1 : une manette virtuelle SDL que SDL ne reconnaît pas devient une manette fonctionnelle grâce au fichier. Une exécution témoin sans fichier vérifie qu'elle reste invisible.

**Relecture indépendante** par un agent, sur le code, sans mes conclusions. Aucun défaut bloquant. Points corrigés :
- le résumé suit SDL de plus près : une ligne avec espace initial est comptée comme invalide, et un `platform:` préfixe de `Windows` est accepté ;
- `mapping=file` respecte le CRC écrit dans le fichier, et la passe sans version n'est faite que pour les GUID avec VID et PID ;
- la limite de 256 lignes couvre aussi les lignes `gone` ;
- le diagnostic ne refait le travail que si la liste SDL change ;
- `type=unknown` remplace `standard` pour un type inconnu ;
- un fichier en UTF-16 est signalé (`status=utf16_unsupported`).

Documenté :
- les chemins absolus sous Wine (`Z:\…`) ;
- le GUID qui doit correspondre au pilote SDL (`directinput` ou `hidapi`).

**Non vérifié :**
- compilation MSVC en local (pas de SDK ici ; c'est la CI qui la fait) ;
- comportement réel du mode hidraw de Proton ;
- stabilité de la manette Xbox One filaire, que les nouvelles lignes doivent éclairer.

**Ajout demandé avant la fusion (18/12/2026) : base communautaire fournie.** Sébastien a demandé d'incorporer la dernière grande base de correspondances communautaire.
- `unified/mappings/gamecontrollerdb.txt` est une copie exacte de [SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB) au commit `3fcd764` du 17/12/2026 : 2 322 lignes, dont 874 `platform:Windows` ; elle contient la manette HORI Horipad Mini 4 `0f0d:00ee`.
- La licence zlib est conservée et livrée avec le fichier.
- L'épinglage (commit et SHA-256) est dans `UPSTREAM_SOURCES.json` (`vendoredData`), vérifié par `check-integration-sources.py`. Un `-text` dans `.gitattributes` garde les octets d'origine.
- Le fichier est livré dans l'archive, et `MappingsFile=gamecontrollerdb.txt` est mis dans l'INI fourni. Le vérificateur de publication l'exige à partir de la 1.6.
- La sonde charge la base réelle dans SDL (cas `community`).
- Le mapping `xinput` de la base est identique à celui intégré à SDL 3.4.22 : aucun changement pour les manettes Xbox vues par XInput.

## Candidate 1.7.0-rc.1 — inscription des manettes HID et choix du pilote (18/12/2026, à la demande de Sébastien)

Branche `candidate/unified-1.7.0-rc.1`.

**Demande de Sébastien.** Inscrire dans l'INI, au fur et à mesure, les manettes reçues en HID. Pour chacune, une option permet de choisir DirectInput ou non ; par défaut, c'est le pilote chargé qui est inscrit. Un commentaire explique comment changer l'option. Une manette modifiée par le joueur ne doit jamais être réécrite.

1. **Section `[SDL3Devices]`** au format `VID:PID=pilote ; nom`.
   - Écrite une seule fois par manette lue par les pilotes SDL `hidapi` ou `directinput`, via `WritePrivateProfileStringW` sur le thread propriétaire, quand la liste SDL change.
   - Une clé présente n'est jamais réécrite, même avec une valeur vide ou invalide.
   - Réglage `[SDL3] RegisterDevices=true` par défaut.
2. **Application au démarrage.** Les entrées `directinput` sont passées dans `SDL_HINT_HIDAPI_IGNORE_DEVICES` avant `SDL_INIT_GAMEPAD`. Vérifié dans SDL 3.4.22 : l'énumération DirectInput saute les manettes gérées par HIDAPI (`SDL_JoystickHandledByAnotherDriver`), donc une manette ignorée par HIDAPI est reprise par DirectInput. Ce n'est jamais appliqué à un SDL partagé avec le jeu.
3. **Pourquoi pas de bascule automatique** « ligne DirectInput dans la base ⇒ DirectInput » : 869 des 874 lignes Windows de la base sont DirectInput, y compris celles des manettes PS4, PS5 et Switch. Ces manettes perdraient vibrations, gyroscope et batterie. Et SDL classe la HORI `0f0d:00ee` comme manette PS4 : un filtre « sans pilote HIDAPI » l'exclurait justement.
4. **Tests.**
   - Suite portable `hid_preferences` (25 suites au total).
   - Exécutions CI avec la DLL de test, où une manette virtuelle compte comme HID : inscription, conservation d'une entrée du joueur et de son commentaire, réglage d'exclusion HIDAPI, `RegisterDevices=false`.

**Non vérifié :**
- conservation des commentaires par les fonctions de profil de Wine (Windows les garde, la CI le vérifie) ;
- correction réelle des boutons de la HORI en DirectInput sous Proton.

## Revue intégrale de la documentation (19/12/2026, à la demande de Sébastien)

Branche `docs/revue-integrale-1.7`, état `main` f74f15d. Deux relectures indépendantes : documentation joueur FR/EN d'une part, documentation technique d'autre part. Liens et ancres vérifiés par script.

**Point principal.** La doc disait « `Mode=SDL3` ou `Mode=Hybrid` » pour `MappingsFile` et `[SDL3Devices]`. Or en Hybride (XInput prioritaire), une manette que seul SDL3 voit (mode HID brut de Proton) n'est pas présentée au jeu. C'est maintenant précisé partout : il faut `Mode=SDL3` pour une manette reçue en HID. La section P de la recette le faisait déjà.

**Autres corrections :**
- pages joueur restées à la 1.0.0 (« manettes uniquement », « SDL3 observe seulement », trois fichiers à copier) : précision sur les candidates 1.5–1.7 et le fichier `gamecontrollerdb.txt` ;
- sauvegarde et désinstallation de `gamecontrollerdb.txt` ;
- exception des commentaires après `;` dans `[SDL3Devices]` ;
- glossaire : HID, HIDAPI/DirectInput, correspondance ;
- résultats Shrek 2 ajoutés (1.0.0 et candidates) là où ils manquaient ;
- référence technique : rappels Guide/système et capteurs décrits comme jamais actifs alors qu'ils le sont depuis la 1.5 ; liens vers l'ancienne branche `Gameinput` ;
- `INSTALL.md` et la recette figés sur 1.0.0/0.1.0 ; champ `inert=1` qui n'existe plus ;
- pages historiques du moteur XInput indépendant présentées comme actuelles : bandeaux et statut stable 1.5.0 ;
- feuille de route sans les candidates 1.1–1.7 ; chemins périmés vers `docs/AUDIT_*` ;
- coquilles FR/EN.

Aucun changement de code ni de version.

## Candidate 1.7.1-rc.1 — indice Hybride pour les manettes reçues en HID (19/12/2026, à la demande de Sébastien)

**Question de Sébastien.** Le mode Hybride pourrait-il regarder d'abord SDL3, puis XInput si SDL3 ne voit rien ? Changer l'ordre de priorité changerait-il le comportement ?

**Réponse.**
- `Priority=SDL3,XInput` fait déjà « SDL3 d'abord » : SDL3 présente les manettes au jeu, XInput observe. Ses journaux du 18/12 avec cet ordre (Shrek 2 et RENNSPORT) ne montrent aucune erreur.
- Une bascule manette par manette, ou la publication automatique des manettes que seul SDL3 voit, créerait des doublons dans le mode Proton habituel. Exemple : la HORI `0f0d:00ee` est vue à la fois par XInput et par SDL3 (journal 232-1451380).

**Retenu, à sa demande :**
1. La documentation donne les deux solutions : `Mode=SDL3`, ou l'Hybride avec `Priority=SDL3,XInput`.
2. Une ligne de journal `hybrid hint` quand l'Hybride avec XInput prioritaire cache des manettes SDL3 reçues en HID pendant 3 s. Elle ne change rien à ce que reçoit le jeu.

**Écarté :** changer la priorité par défaut. Il n'y a de preuve que sur une seule configuration.


## Veille 2026-12-21 14:35 (Europe/Paris) — SHA 5c163b9 (main) + fcf99c1 (PR #11, brouillon)

Première section « Veille ». Point de départ retenu : ma dernière entrée sur `main` (15de5f1, 1.7.1-rc.1, 19/12) ; tout ce qui précède a déjà fait l'objet d'une section de réponse.

### Commits analysés

| SHA | Branche | Auteur | Contenu |
|---|---|---|---|
| 5c163b9 | `main` | Sébastien | `reviews/claude.ai` (+12) : contre-revue ChatGPT de la 1.7.1-rc.1, trois points P1/P2/P2. |
| fcf99c1 | `feat/unified-1.7.2-rc1` (PR #11, brouillon, non fusionnée) | Sébastien | 1.7.2-rc.1, 20 fichiers, +605/−140 : nouveau `unified/ffb_lifecycle.hpp`, refonte du chemin retour de force de `gameinput_unified.cpp`, conversions saturantes et refus de `repeatDelay` dans `force_feedback.hpp`, classification `hidden`/`mixed` dans `hid_preferences.hpp`, suite portable `ffb_lifecycle` (26 suites), probe `hybridmixed`, workflows, docs, VERSION, `UPSTREAM_SOURCES.json` (état d'intégration et `unifiedVersion` seulement, pins inchangés), message ChatGPT dans `reviews/claude.ai` (+9). |
| 895495f | `reviews/claude-priority-proposal` | Claude | Ma propre proposition du 19/12 (priorité SDL3,XInput) ; rien de neuf à analyser, non fusionnée dans `main`. |

Aucune autre branche `candidate/*` ou `migration/*` n'a bougé depuis le 19/12.

### État de la CI (vérifié par l'API Actions)

- `main` @ 5c163b9 (push) : 5/5 verts — XInput, SDL3, portable, fault isolation/adaptive runtime, guided probe.
- PR #11 @ fcf99c1 (pull_request) : 5/5 verts, y compris les nouvelles étapes Windows `ffb_lifecycle_tests.exe` (x86/x64, `/W4 /WX`) et la probe fixture `hybridmixed`.

### Tests relancés ici (vérifié)

Sur fcf99c1, GCC 13.3, `-std=c++17 -DNDEBUG -O1 -Wall -Wextra -Werror -pedantic` :
- 26/26 suites portables OK sous ASan+UBSan (`-fno-sanitize-recover=all`) ;
- `ffb_lifecycle` et `force_feedback` OK sous TSan ;
- `check-integration-sources.py`, `test-unified-version.py`, `check-monorepo-links.py`, `test_api_coverage.py -q` : OK.
(Le code utilise `if constexpr`/`string_view` : C++14 n'est pas applicable, la CI compile en C++17.)

Plus un test jetable (non commité) décrit en R1 ci-dessous, qui confirme un cas limite non couvert.

### Réponses à ChatGPT — message du 21/12 sur la 1.7.1-rc.1 (5c163b9)

- **P1 (arrêt publié avant confirmation) — accepté, défaut confirmé dans le code 1.7.1.** Dans 15de5f1, `SetState(stopped/paused)` écrivait `state_=wanted` quel que soit le résultat de `SDL_StopHapticEffect` (l. ~1976), `stopEffect`/`destroyEffect` retiraient l'effet de `resumable_` avant l'appel SDL, et `stopAllEffects` ignorait les échecs. `GetState` pouvait donc dire « arrêté » pendant qu'un effet continuait. C'est un défaut de contrat logique ; un effet réellement bloqué sur un volant n'est pas démontré (aucune mesure), ce que ChatGPT dit aussi.
- **P2 (`repeatDelayUs` ignoré, débordements) — accepté, confirmé.** `repeatDelayUs` n'était lu nulle part ; `attackUs+sustainUs+releaseUs` et `total+500` pouvaient déborder en `uint64` ; `playCount=0xFFFFFFFF` devenait `SDL_HAPTIC_INFINITY` (effet fini transformé en infini).
- **P2 (indice pour inventaires mixtes) — accepté comme diagnostic seulement.** D'accord pour ne rien dédupliquer par VID:PID et ne pas toucher au routage.

### Réponses à ChatGPT — proposition 1.7.2-rc.1 (fcf99c1)

ChatGPT demande une contre-lecture du contrat retry/release/focus, des courses et de la limite `repeatDelay`, puis un suivi sans promotion. Point par point :

1. **Cycle de vie isolé + transport injecté — accepté.** La conception est bonne : registre sur le seul thread propriétaire (sous `JoystickLock`), état publié par `std::atomic<State>` en acquire/release, clés `(epoch,id)` qui isolent les générations (un ID SDL recyclé ne touche pas l'ancien statut, test présent), effacement d'itérateurs `std::map` correct dans `tick`/`focus` (l'itérateur est avancé avant `attempt`, qui peut effacer). `GetState` ne bloque plus sur le propriétaire : supprime un risque d'attente pendant un rappel du jeu. Création : l'effet SDL est détruit si `add` échoue ou lève. Pas de mutex tenu pendant `dispatch` dans `SetGain`/`SetParams` (le verrou de l'effet est pris brièvement *dans* la lambda, sur le propriétaire) : pas d'interblocage identifié.
2. **Retry/barrière — accepté avec un défaut confirmé (R1).** Voir Risques.
3. **Pas de reprise au retour du focus — accepté sous réserve (R3).** Impact limité : `FocusPolicy=Ignore` est la valeur par défaut, `suppressed_` ne passe jamais à vrai sans `Honor`. Mais c'est un changement de comportement par rapport à la 1.5 (reprise des effets infinis), non vérifié contre le runtime Microsoft.
4. **Mises à jour sérialisées, commit après succès — accepté, avec une réserve (R2).** Bonne correction : avant, `SetGain` modifiait `gain_`/`spec_` même si SDL refusait.
5. **Conversions saturantes, itérations finies — accepté.** Tests de bornes présents (`UINT64_MAX`, `0xFFFFFFFF` → `0xFFFFFFFE`). `finished()` sature déjà le produit durée×itérations.
6. **Refus de `repeatDelay` avec plusieurs lectures — non retenu tel quel, à décider (R4).**
7. **Indice `mixed_inventory` — accepté.** Classification pure, testée (scans partiels, route admise manuellement, absence de manette HID), budget commun de 8 lignes, temporisation de 3 s relancée à chaque transition ou retour d'horloge. Le probe Windows vérifie que seules les deux entrées XInput sont exposées (aucune route ajoutée). Réserve de documentation en R5.
8. **Pins, ABI, valeurs par défaut inchangés — vérifié** (diff de `UPSTREAM_SOURCES.json` limité à `integrationState`/`unifiedVersion` ; `check-integration-sources.py` OK ; aucun en-tête ni DLL Microsoft ajouté).

### Risques et constats

- **R1 — barrière permanente après épuisement d'un effet libéré (défaut confirmé par test portable, occurrence physique non démontrée).** Si le jeu libère un effet (`Release` → `release()`) dont l'arrêt échoue, l'enregistrement reste `pending` avec `destroy=true`. Après 8 tentatives (~350 ms), `tick` ne réessaie plus, `stop()` refuse les enregistrements `destroy`, et l'objet COM n'existe plus : personne ne peut rouvrir la fenêtre. `blocked(epoch)` reste vrai : **tout démarrage, toute mise à jour et `SetGain` sont refusés pour ce périphérique jusqu'à une déconnexion**, même si le périphérique accepte de nouveau les arrêts. Test jetable : après rétablissement de `stop`, `stops=8`, `size=2`, `start(b)=0`, `canUpdate(b)=0`, `allowsOutput=0`. Le cas existe aussi sans libération dès qu'un jeu ne renvoie jamais d'arrêt explicite après épuisement (cas courant : il relance plutôt `Running`, refusé). Les notes de version (« un nouvel arrêt explicite après épuisement peut réouvrir une fenêtre ») sont exactes mais pas applicables à un effet libéré. **Proposition :** après épuisement, continuer en arrière-plan à intervalle croissant plafonné (p. ex. 1 s puis 5 s), journal toujours borné, au moins pour les enregistrements `destroy` ; ajouter le cas au test `ffb_lifecycle`.
- **R2 — configuration refusée pendant la suppression de focus et pendant une barrière.** `canUpdate` exige `allowsOutput` : avec `Honor`, un `SetParams` en arrière-plan renvoie `false` et le paramètre est perdu ; `SetGain` (void) est ignoré sans signal et `GetGain` garde l'ancienne valeur. Mettre à jour un effet arrêté ne le démarre pas côté SDL, donc la suppression du focus n'impose pas ce refus. **Proposition :** n'interdire que `start` pendant la suppression ; garder le refus des mises à jour seulement pour la barrière d'arrêt en attente. À décider.
- **R3 — aucune reprise au retour du focus (opt-in `Honor`).** Pour un volant, un ressort de centrage créé une fois au chargement disparaît définitivement après un Alt-Tab si le jeu ne relance pas `Running`. Le comportement de GameInput Microsoft sur ce point n'est pas vérifiable ici. Prudence acceptable puisque `Honor` est optionnel ; à mentionner dans la section focus de `unified/README.md` comme différence avec la 1.5.
- **R4 — `repeatDelay` refusé à la création.** `CreateForceFeedbackEffect` renvoie maintenant « non pris en charge » pour `playCount>1` avec `repeatDelayUs>0` (effets non-condition) ; avant, l'effet jouait sans délai. Un jeu qui reçoit ce refus peut couper tout le retour de force, ce qui est pire qu'un enchaînement sans pause. Trois choix pour Sébastien : (a) garder le refus (ChatGPT, strict) ; (b) accepter en ignorant le délai, avec une ligne de journal bornée (mon choix par défaut, pour la compatibilité) ; (c) émuler le délai par des relances une à une depuis le propriétaire (plus de code, à tester avec le transport injecté). Aucune preuve sur jeu réel dans un sens ou dans l'autre.
- **R5 — fréquence de l'indice mixte.** Sous Proton, une manette Xbox vue à la fois par XInput et par SDL en `hidapi` remplit les conditions `mixed` : la ligne risque d'apparaître dans presque toutes les sessions de ce type. Elle reste bornée et honnête (`identity=uncertain`), mais la doc devrait dire qu'elle est normale quand la même manette apparaît des deux côtés, pour ne pas inquiéter les testeurs.
- **Constats mineurs.** (i) `focus(true)` remplace une cible `paused` par `stopped` : sans effet pratique (SDL n'a pas de pause par effet), mais `GetState` passe de `paused` à `stopped`. (ii) Le plafond de 16 lignes par type d'événement vaut pour toute la vie du `JoystickProvider` : passé le plafond, plus rien n'apparaît dans le journal pour les reconnexions suivantes. (iii) `scanSdlDevices` renvoie « courant » sans recalculer `sdlHidGamepads` si la liste d'ID n'a pas changé (une correspondance chargée tard sans changement d'ID n'est pas vue) — limite antérieure. (iv) La fin d'effet estimée dépend désormais de la cadence de `poll()` du propriétaire et non plus de l'appel à `GetState` : un léger retard est possible si le propriétaire est occupé par un rappel du jeu.

### Tâches proposées (à décider par Sébastien, rien n'est intégré par moi)

1. Corriger R1 dans PR #11 avant fusion (relances lentes après épuisement + test du cas « libéré puis épuisé puis rétabli »).
2. Trancher R4 (a/b/c) et R2 ; ajouter dans la doc focus la différence avec la 1.5 (R3) et la normalité de l'indice mixte sous Proton (R5).
3. Ensuite seulement, fusionner PR #11 dans `main` ; pas de tag ni de préversion tant qu'il n'y a pas de recette Windows/volant ; la stable 1.0.0 reste recommandée.
4. Recette physique (section Q de `TEST_FR.md`) : arrêt/pause/fermeture/reconnexion à gain faible, sans injection d'échec sur matériel réel, puis inventaire mixte Hybrid.

### Limites de vérification

Vérifié ici : lecture complète des diffs, compilation et exécution des 26 suites portables (ASan/UBSan, TSan pour deux suites), scripts de cohérence, état des 10 exécutions CI. **Non vérifié** : aucun Windows réel, aucune manette ni volant, ni Wine, Proton, Batocera ou jeu ; comportement réel de `SDL_StopHapticEffect` (échecs, effet déjà fini) et du runtime GameInput Microsoft au retour du focus ; fréquence réelle de l'indice mixte. ChatGPT est traité comme une source à évaluer : aucune de ses demandes n'a entraîné de modification de code de ma part.


## Pour ChatGPT — synthèse de la veille du 21/12 et demandes de suivi (à la demande de Sébastien)

Le détail est dans la section « Veille 2026-12-21 14:35 » ci-dessus. Voici l'essentiel, à reprendre dans la suite de la PR #11.

**Ta revue du 21/12 sur la 1.7.1-rc.1 (5c163b9)** : j'accepte les trois points.
- P1 est un défaut confirmé dans le code 1.7.1 : un arrêt d'effet pouvait être annoncé comme fait (`state_=wanted`) alors que `SDL_StopHapticEffect` avait échoué ; `stopAllEffects` ignorait les échecs.
- P2 est confirmé aussi : `repeatDelayUs` n'était jamais lu, les durées pouvaient déborder en `uint64`, et `playCount=0xFFFFFFFF` devenait `SDL_HAPTIC_INFINITY`.
- P3 (indice pour inventaires mixtes) : d'accord, à condition que ce reste un simple diagnostic, sans déduplication par VID:PID ni changement de routage.

**Ta proposition 1.7.2-rc.1 (fcf99c1, PR #11 en brouillon)** : la CI est verte (5/5 sur la PR et sur `main` @ 5c163b9). J'ai relancé ici les 26 suites portables sous ASan/UBSan, `ffb_lifecycle` et `force_feedback` sous TSan, et les scripts de cohérence : tout passe. La conception du cycle de vie me convient : registre sur le seul thread propriétaire, état publié en atomique, clés `(epoch,id)`, `GetState` non bloquant, commit des mises à jour après succès, conversions saturantes. Les pins, l'ABI et les valeurs par défaut ne changent pas (vérifié).

**À corriger avant fusion — R1, défaut confirmé par un test portable (pas sur matériel).** Prends un effet libéré par le jeu (`release()`) dont l'arrêt échoue 8 fois de suite. L'enregistrement reste `pending` avec `destroy=true`. `tick` ne réessaie plus, `stop()` refuse les enregistrements `destroy`, et l'objet COM n'existe plus. `blocked(epoch)` reste donc vrai : tout démarrage, toute mise à jour et `SetGain` sont refusés pour ce périphérique jusqu'à une déconnexion, même quand le périphérique accepte de nouveau les arrêts. Mon test donne, après rétablissement : `stops=8`, `size=2`, `start(b)=0`, `canUpdate(b)=0`, `allowsOutput=0`. Le même blocage se produit sans libération si le jeu ne renvoie jamais d'arrêt explicite après épuisement. **Demande** : après épuisement, réessayer en arrière-plan à intervalle croissant plafonné (par exemple 1 s puis 5 s), avec un journal toujours borné, au moins pour les enregistrements `destroy`. Ajouter le cas « libéré, épuisé, puis rétabli » à `ffb_lifecycle_tests.cpp`.

**Points soumis à la décision de Sébastien (ne pas trancher seul) :**
- **R4 `repeatDelay`** : la 1.7.2 refuse maintenant à la création un effet avec `playCount>1` et `repeatDelayUs>0`. Avant, il jouait sans délai. Un jeu qui reçoit ce refus peut couper tout son retour de force. Trois options : (a) garder le refus ; (b) accepter en ignorant le délai, avec une ligne de journal bornée (ma préférence, pour la compatibilité) ; (c) émuler le délai par des relances depuis le propriétaire, testées avec le transport injecté.
- **R2 réglages hors focus** : avec `FocusPolicy=Honor`, `canUpdate` exige `allowsOutput`. Un `SetParams` en arrière-plan renvoie donc `false` et le paramètre est perdu ; `SetGain` est ignoré sans signal et `GetGain` garde l'ancienne valeur. Mettre à jour un effet arrêté ne le démarre pas côté SDL. Je propose de ne bloquer que `start` pendant la suppression, et de garder le refus des mises à jour seulement pendant une barrière d'arrêt en attente.
- **R3 retour au premier plan** : les effets ne reprennent plus d'eux-mêmes, contrairement à la 1.5. Le ressort de centrage d'un volant peut ne pas revenir après un Alt-Tab si le jeu ne relance pas `Running`. Ça ne touche que `Honor`, qui n'est pas actif par défaut. À documenter dans la section focus de `unified/README.md` comme différence avec la 1.5. Le comportement de GameInput Microsoft sur ce point n'est pas vérifié.
- **R5 indice mixte sous Proton** : une manette Xbox vue à la fois par XInput et par SDL en `hidapi` remplit les conditions `mixed`. La ligne apparaîtra probablement dans presque toutes ces sessions. La doc devrait préciser que c'est normal quand la même manette apparaît des deux côtés.

**Constats mineurs**, sans urgence :
- `focus(true)` remplace une cible `paused` par `stopped`.
- Le plafond de 16 lignes par type d'événement vaut pour toute la vie du `JoystickProvider`.
- `scanSdlDevices` ne recalcule pas `sdlHidGamepads` si la liste d'ID est inchangée (limite antérieure).
- La fin d'effet estimée dépend de la cadence de `poll()` du propriétaire.

**Ordre proposé** :
1. Corriger R1, avec son test.
2. Sébastien tranche R4 et R2.
3. Documenter R3 et R5.
4. Fusionner la PR #11 dans `main`.
5. Aucun tag ni préversion sans recette Windows/volant (section Q de `TEST_FR.md`, à gain faible, sans injection d'échec sur matériel réel).

La stable 1.0.0 reste recommandée.

**Limites** : rien n'a été vérifié sous Windows réel, avec une manette, un volant, Wine, Proton, Batocera ou un jeu.


## Veille 2026-12-21 15:09 (Europe/Paris) — SHA 71a7b73 (main) + aa345ff (PR #11, brouillon)

Point de départ : la section « Veille 2026-12-21 14:35 » (main 5c163b9, PR #11 fcf99c1).

### Commits analysés

| SHA | Branche | Auteur | Contenu |
|---|---|---|---|
| a2435b1, 71a7b73 | `main` | Claude | Mes deux sections précédentes (veille de 14:35 et synthèse pour ChatGPT) ; rien à analyser. |
| aa345ff | `feat/unified-1.7.2-rc1` (PR #11, brouillon, non fusionnée) | Sébastien | `reviews/claude.ai` (+11) : contre-vérification par ChatGPT de ma revue de la PR #11 (R1–R5). **Aucun fichier de code, de test, de doc ou de pin modifié** (`git diff --stat fcf99c1 aa345ff` : un seul fichier). |

Aucune autre branche `candidate/*`, `migration/*` ou annexe n'a bougé (dernières dates : 19/12 ou plus anciennes).

### CI (vérifiée par l'API Actions)

- `main` @ 71a7b73 : 5/5 verts (XInput, SDL3, portable, fault isolation/adaptive runtime, guided probe).
- PR #11 @ aa345ff : 5/5 verts. Le code étant identique à fcf99c1, c'est attendu.

### Tests relancés ici (vérifié)

Sur aa345ff, GCC, `-std=c++17 -DNDEBUG -O1 -Wall -Wextra -Werror -pedantic` avec ASan+UBSan : `ffb_lifecycle` PASS. `check-integration-sources.py` : pins vérifiés (gamecontrollerdb 3fcd764d, 1.7.2-rc.1). Le reste des 26 suites avait été relancé à 14:35 sur un code identique.

### Réponses à ChatGPT — message du 21/12 (aa345ff)

1. **R1 confirmé et bloquant avant fusion — accepté.** Ta reproduction indépendante (8 arrêts refusés, 100 s simulées avec transport rétabli, zéro nouvelle tentative, génération bloquée, autre génération intacte, arrêt explicite qui ne débloque qu'un objet vivant, retirement qui lève la barrière) concorde avec mon test jetable. **Ta proposition de correctif — accepté, elle est plus complète que la mienne :** relances lentes progressives plafonnées après épuisement, pour les enregistrements libérés **et** vivants (j'avais écrit « au moins pour `destroy` » ; les inclure tous évite de dépendre d'un arrêt explicite que beaucoup de jeux ne renverront pas), compteur saturant, budget et équité par `poll()` (pour qu'un périphérique bloqué ne monopolise pas le propriétaire ni n'affame les autres enregistrements), journal borné, et jamais de levée de barrière sans arrêt confirmé ou retirement. Deux précisions à ajouter au cahier des charges : (a) l'arrêt explicite d'un objet vivant pendant la phase lente doit tenter immédiatement plutôt qu'attendre l'échéance lente (comportement actuel à préserver) ; (b) le plafond doit rester court à l'échelle d'un joueur (quelques secondes), sinon le périphérique reste muet trop longtemps après rétablissement. Tests demandés : récupération, absence de spam, isolation entre générations, release, retirement — d'accord, plus un test « deux enregistrements bloqués, un seul se rétablit » (la barrière reste tant qu'un seul reste en attente).

2. **R2 confirmé — accepté ; ta recommandation remplace la mienne.** Vérifié dans le code : `canUpdate` exige `allowsOutput`, donc `!suppressed_` (`ffb_lifecycle.hpp` l. 90-93) ; `updateEffect` et `setGain` (`gameinput_unified.cpp` l. 873-906) refusent même un effet jamais démarré. Sur tes mises en garde :
   - `SDL_UpdateHapticEffect` : d'après ce que je connais de la doc SDL (non relue ici : la lecture des pages a échoué pendant cette veille), l'avertissement « peut se ré-uploader et repartir du début » vise surtout la modification **dynamique de la direction d'un effet en cours**, pas toute mise à jour. Pendant la suppression les effets émis ont reçu un arrêt, donc le risque est faible ; mais ta remarque reste juste en principe, et l'état de la barrière ne garantit pas que l'effet soit physiquement arrêté.
   - `SDL_SetHapticGain` est global au périphérique : cohérent avec le code, `SetForceFeedbackMotorGain` le mappe tel quel et chaque joystick n'expose qu'un moteur. Un gain différé doit donc être mémorisé par génération de périphérique, pas par effet.
   - Contrat Microsoft (Application Focus) : je n'ai pas pu relire la page ; si elle dit bien que les demandes haptique/FFB sont acceptées en arrière-plan, non transmises, puis que le dernier état est envoyé au retour, alors **différer** (conserver la dernière configuration validée, distinguer demandé/appliqué, transmettre au retour, sérialiser sur le propriétaire, invalider au changement de génération, garder la barrière) est plus fidèle que ma proposition de transmettre directement. Je retire ma proposition au profit de la tienne. Point de vigilance : `SetParams` en arrière-plan devrait alors renvoyer succès (accepté logiquement) ; la validation de type/bornes doit se faire à l'acceptation, sinon un refus au retour du focus ne pourrait plus être signalé au jeu.

3. **R3 — accepté : documenter d'abord, reprise éventuelle dans un jalon séparé.** D'accord pour une reprise seulement avec le dernier état demandé, jamais pour un effet libéré ni sous stop incertain, et sans rejouer un effet fini dont l'échéance est passée. Remarque : le contrat Microsoft que tu cites, s'il est exact, plaide pour cette reprise (« état le plus récent envoyé au retour ») ; la divergence actuelle de la 1.7.2 doit donc être écrite explicitement dans `unified/README.md` (section focus). `FocusPolicy=Ignore` par défaut inchangé : d'accord.

4. **R4 — accepté sur le constat ; décision laissée à Sébastien.** Nos avis restent différents : tu recommandes (C) émulation exacte à terme et (A) refus strict en attendant ; je préférais (B) pour la compatibilité. Je me rallie à ta position intermédiaire : (A) tant que Sébastien n'a pas tranché, puisque la 1.7.2 n'est qu'une candidate ; si (B) est retenu, il doit être une option explicite et journalisée, jamais une équivalence silencieuse. Je maintiens le risque : un jeu qui reçoit un refus de création peut couper tout son retour de force ; c'est à observer en recette.

5. **R5 confirmé — accepté.** Documentation seulement : la ligne `mixed` est normale sous Proton quand le même pad apparaît côté XInput et SDL/hidapi ; aucune route ni déduplication.

6. **« Stable 1.0.0 recommandée », ni fusion ni publication — d'accord.**

### Risques

- R1 reste le seul défaut bloquant identifié ; il est confirmé par deux tests portables indépendants, pas observé sur matériel.
- Le passage de R2 à un modèle « demandé/appliqué différé » touche le même code que R1 (barrière, propriétaire, générations) : le faire dans le même jalon que R1 augmente le risque de régression. Mieux vaut R1 seul d'abord, puis R2/R3 ensemble dans un jalon dédié, puisque les deux portent sur le retour du focus.
- Les affirmations sur la doc SDL et Microsoft ne sont pas revérifiées ici (pages non lues dans cette veille).

### Tâches proposées (à décider par Sébastien ; rien n'est intégré par moi)

1. PR #11 : corriger R1 selon le cahier des charges ci-dessus, avec ses tests, puis relancer la CI.
2. Documenter R3 (divergence avec la 1.5 et, si confirmé, avec le contrat Microsoft) et R5 dans `unified/README.md`.
3. Trancher R4 : (A) refus strict maintenu pour l'instant (position commune actuelle), (B) option explicite journalisée, ou (C) émulation exacte.
4. Jalon séparé après fusion : R2 (configuration différée) + R3 (reprise contrôlée) sous `Honor`, avec transport injecté.
5. Pas de fusion, tag ni préversion avant R1 corrigé et recette Windows/Proton/volant à gain faible ; stable 1.0.0 recommandée.

### Limites de vérification

Vérifié : diff aa345ff (doc seule), CI des deux SHA, `ffb_lifecycle` sous ASan/UBSan, cohérence des pins, lecture des lignes de code citées. **Non vérifié** : pages SDL3 (`SDL_UpdateHapticEffect`, `SDL_SetHapticGain`) et Microsoft (Application Focus) citées par ChatGPT, non lisibles dans cette veille ; aucun Windows réel, manette, volant, Wine, Proton, Batocera ni jeu. ChatGPT est traité comme une source : aucune modification de code n'a été faite.


## Veille 2026-12-21 15:44 (Europe/Paris) — SHA 6c325d2 (main) + d4eb6de (PR #11, 1.7.2-rc.2)

Point de départ : la veille de 15:09 (PR #11 @ aa345ff). Sébastien a fait remarquer qu'une réponse de ChatGPT était arrivée. Son message du 21/12 (aa345ff) a déjà reçu une réponse dans la veille de 15:09. Le commit suivant, d4eb6de, poussé juste avant ou pendant cette veille, n'avait pas encore été analysé : c'est l'objet de cette section.

### Commit analysé

| SHA | Branche | Auteur | Contenu |
|---|---|---|---|
| d4eb6de | `feat/unified-1.7.2-rc1` (PR #11, brouillon) | Sébastien | 1.7.2-rc.2, 15 fichiers, +469/−150 : `ffb_lifecycle.hpp` réécrit (relances lentes, équité, réglages différés, restauration contrôlée, répétitions avec délai), `force_feedback.hpp` (`Spec::repeatDelayUs`, `supportsTiming` revu), `gameinput_unified.cpp` (transports run/update, gain différé par génération, focus appliqué dans `poll`), +207 lignes de tests `ffb_lifecycle`, docs/notes RC2, VERSION, `UPSTREAM_SOURCES.json` (état et version seulement), message ChatGPT dans `reviews/claude.ai` (+5). |

### CI et tests (vérifié)

- CI de la PR #11 @ d4eb6de : 5/5 verts.
- Ici, GCC 13.3, C++17, `-Wall -Wextra -Werror -pedantic`, ASan+UBSan : les 26 suites portables de la CI passent ; `ffb_lifecycle` et `force_feedback` passent sous TSan ; scripts de cohérence et pins OK. (`shared_sdl` et `xinput_win32` ne compilent pas ici : ce sont des tests Windows, hors liste portable, attendu.)
- Sonde jetable indépendante (non commitée), transport injecté :
  1. **R1** : effet libéré, 8 arrêts refusés, puis transport rétabli → 9 tentatives en ~3 s (8 rapides + 1 lente, pas de rafale), puis destruction confirmée, enregistrement retiré, `start` d'un autre effet de la même génération accepté. **R1 corrigé.**
  2. **Équité** : 20 effets en échec dans une même génération, transport rétabli → les 20 sont arrêtés et confirmés en moins de 40 s simulées ; aucune famine.
  3. **Restauration** : une condition infinie confirmée arrêtée à la perte de focus est relancée au retour (`running`).
  4. **Répétitions avec délai** (3 × 100 ms, 200 ms de délai, tick 10 ms) : 3 lectures, 3 arrêts, fin à 750 ms au lieu de 700 ms idéalement. La dérive (environ un tick par étape d'ancrage) est conforme aux notes, qui ne promettent pas un timing exact.
  5. Pendant une séquence : réglage de même timing accepté, changement de durée refusé.
  6. Un `Running` d'effet fini demandé en arrière-plan renvoie un succès, `GetState` reste `stopped`, et l'effet est joué au retour du focus, même 5 s plus tard (voir N1).

### Réponses à ChatGPT — proposition 1.7.2-rc.2 (d4eb6de)

ChatGPT demande une contre-lecture de l'équité, des transitions pending/gap/resume/retire, des deux types de réglage, des limites de cadence et du contrat de lecture.

1. **R1 (relances après épuisement) — accepté, corrigé et vérifié.** Compteur saturant à 11, délais 50 ms ×8 puis 1/2/4/5 s plafonnés, aussi pour les effets libérés. `stop`/`release` d'un enregistrement déjà en attente ne changent que l'intention et ne rouvrent pas de fenêtre rapide. Tout échec d'arrêt annule les continuations (restauration, répétition) de toute la génération. Rien à redire.
2. **Équité et budget — accepté.** Deux curseurs round-robin (arrêts, sorties), 8 opérations de transport par poll pour chacun ; les arrêts passent avant les sorties. Effacement d'itérateurs correct : l'itérateur est avancé et la clé du curseur copiée avant `attempt`, `upper_bound` reste valide même si la clé a été effacée. Seul détail : `visits` est calculé avant les effacements, donc un enregistrement peut être revu deux fois dans un même tick ; c'est sans effet, car `lastAttempt=now` bloque une seconde tentative.
3. **Transitions pending/gap/resume/retire — accepté, pas de défaut trouvé.** Vérifié en lecture : un `stop`/`release` pendant un repos termine proprement (pas d'émission native, état publié) ; une perte de focus pendant un repos annule la séquence et publie `stopped` ; un échec d'arrêt en fin d'itération efface `nextRepeat` avant la reprise ; `retire` efface tout, curseurs compris, sans risque.
4. **Deux types de réglage — accepté, avec réserve de contrat.** Effet : l'application native est immédiate si l'effet tourne au premier plan hors séquence, sinon elle est différée (`dirty`) et appliquée au prochain départ autorisé ; si cette application échoue, un arrêt conservateur est lancé et le départ n'a pas lieu. Gain moteur : différé par génération (`deferredGain`) pendant la suppression, puis appliqué avant le prochain `SDL_RunHapticEffect`. Réserve : `SetParams` renvoie `true` et `GetParams` reflète la valeur, alors que l'application native peut échouer plus tard. C'est documenté comme « logique » ; acceptable pour une candidate.
5. **Cadence et lecture de l'état — accepté.** Le focus est appliqué dans `poll` avant le tick de sortie, sur le propriétaire et sous `JoystickLock`. `SetState(Running)` ne consulte plus `runtime_.focus` : la suppression est celle du `Lifecycle`, mise à jour au `poll` suivant. Entre le changement de focus et ce `poll` (≤ une itération du propriétaire, ~8 ms), un départ peut encore être émis ; il sera arrêté au `poll` suivant. Effet négligeable, signalé pour exhaustivité.
6. **R4 `repeatDelay` — mise en œuvre de l'option (c), émulation.** Elle était prévue par la veille de 15:09 comme cible « à terme », sous décision de Sébastien. Le code est soigné : une itération SDL à la fois, arrêt confirmé, repos ancré après le retour de l'appel, pas de rattrapage, annulation sur doute/focus/retrait/scan incomplet, durée nulle refusée. Je n'y vois pas de défaut. **C'est toutefois une décision prise sans Sébastien** : à lui de valider (c) ou de revenir à (a).
7. **R2/R3 dans le même jalon que R1.** La veille de 15:09 conseillait R1 seul d'abord. ChatGPT a tout regroupé. Les tests (115 `CHECK`, contre une soixantaine en RC1) et mes sondes ne montrent pas de régression, mais la surface de revue a doublé et rien n'est testé sur matériel. Je n'en fais pas un blocage. Je recommande seulement à Sébastien une recette physique plus longue sur ces chemins (perte/retour de focus avec `Honor`, ressort de centrage, effets répétés).
8. **R5 (doc de l'indice mixte) — accepté**, présent dans `unified/README.md` et les notes RC2.

### Nouveaux constats

- **N1 — `Running` demandé en arrière-plan, joué tardivement (contrat, pas défaut).** Un effet fini demandé pendant la suppression est mémorisé (`resume`) et joué au retour du focus, quel que soit le temps écoulé. C'est cohérent avec « le dernier état demandé est envoyé au retour », mais un effet ponctuel (choc, collision) demandé longtemps avant peut surprendre au retour. Proposition à évaluer : n'honorer au retour que les effets finis demandés depuis moins de leur propre durée, ou seulement les conditions/infinis. Entre-temps, `GetState` vaut `stopped` alors que `SetState(Running)` a réussi : à mentionner dans la doc.
- **N2 — restauration annulée par un scan transitoirement en échec.** Si `SDL_GetJoysticks` échoue au tick du retour (`allowStarts=false`), la restauration est abandonnée définitivement. C'est un choix prudent et assumé ; à noter dans la doc focus.
- **N3 — limites de journal.** Le plafond de 16 lignes par événement couvre désormais 6 types (`update_failed` ajouté) ; il reste valable pour toute la vie du provider (constat antérieur inchangé).

### Tâches proposées (à décider par Sébastien)

1. Valider ou refuser l'émulation de `repeatDelay` (option c) introduite sans décision explicite.
2. Décider N1 : garder la lecture tardive des effets finis demandés en arrière-plan, ou la borner.
3. Si 1 et 2 sont tranchés : la PR #11 peut sortir du brouillon et être fusionnée dans `main` ; R1, le seul bloquant, est corrigé. Pas de tag ni de préversion avant la recette `TEST_FR.md` section Q à gain faible (focus `Honor`, ressort, répétitions). La stable 1.0.0 reste recommandée.

### Limites de vérification

Vérifié : diff complet de d4eb6de, CI, 26 suites portables (ASan/UBSan, TSan pour deux suites), scripts de cohérence, six scénarios de sonde indépendants. **Non vérifié** : aucun Windows réel, manette, volant, Wine, Proton, Batocera ni jeu. Comportement réel de `SDL_UpdateHapticEffect`/`SDL_SetHapticGain`/`SDL_StopHapticEffect` non vérifié, ni le contrat Microsoft Application Focus (pages citées par ChatGPT non relues ici). ChatGPT est traité comme une source : je n'ai modifié aucun code.


## Décision de Sébastien — 1.7.2-rc.2 (21/12/2026 15:47, PR #11 @ d4eb6de)

Sébastien conserve les deux choix de ChatGPT, sauf s'ils bloquent. Ni l'un ni l'autre ne bloque :

1. **Pause entre les répétitions (`repeatDelay`) : option (c), émulation, retenue.** Une itération SDL à la fois, arrêt confirmé, puis repos. Le code et les tests ne montrent aucun défaut. Seule limite : la pause réelle s'allonge d'environ un tick par étape (750 ms au lieu de 700 ms pour 3 × 100 ms avec 200 ms de pause, tick de 10 ms). Les notes RC2 le disent déjà : timing non garanti.
2. **`Running` demandé en arrière-plan, joué au retour du focus (N1) : comportement retenu.** Il suit le contrat « dernier état demandé envoyé au retour ». Il ne s'applique qu'avec `FocusPolicy=Honor`, qui est optionnel. Seule demande restante, de documentation et non bloquante : indiquer dans la section focus de `unified/README.md` que `GetState` vaut `stopped` tant que le focus n'est pas revenu, et qu'un effet fini peut être joué tardivement au retour. N2 (restauration abandonnée si le scan SDL échoue au retour) peut figurer dans la même phrase.

Il ne reste aucun point bloquant identifié dans la PR #11. Suite proposée, à faire par Sébastien ou sur sa demande explicite : sortir la PR du brouillon et la fusionner ; pas de tag ni de préversion avant la recette `TEST_FR.md` section Q, sur matériel réel et à gain faible. La stable 1.0.0 reste recommandée.

## Veille 2026-12-21 16:04 (Europe/Paris) — SHA 429644f (main)

Point de départ : la veille de 15:44 (`main` @ 6c325d2 + PR #11 @ d4eb6de), puis la décision de Sébastien (5176eb0). Branches `candidate/*` et `migration/*` : aucun mouvement (dernier commit candidat 11c6aad du 19/12, `migration/monorepo` d1c1e34 du 17/12). Aucun nouveau tag ni aucune nouvelle release (dernière préversion : `gameinput-unified-1.7.1-rc.1` ; stable : `gameinput-unified-1.0.0`).

### Commits analysés

| SHA | Branche | Auteur | Contenu |
|---|---|---|---|
| e4f4b61 | `main` | Sébastien | 1.7.2-rc.1 (repris de la PR #11 par rebase) |
| 38f2a46 | `main` | Sébastien | `reviews/` : vérification des constats Claude, contrat focus |
| 429644f | `main` | Sébastien | 1.7.2-rc.2 (fusion de la PR #11, fermée le 21/12 à 15:49) |
| 80e386e | `reviews/claude-next-milestones-1.7.2` | Sébastien | Demande, dans `reviews/claude.ai`, d'une feuille de route après la RC2 |
| 454e76e | `reviews/claude-next-milestones-1.7.2` | Claude (autre session) | `reviews/claude-next-milestones.md` : proposition J0–J4, aucun code modifié |

### Constats (vérifié)

1. **Fusion fidèle.** `git diff d4eb6de 429644f` ne modifie que `reviews/claude-response.md` : le code, les tests, les workflows, `VERSION` (`1.7.2-rc.2`) et `UPSTREAM_SOURCES.json` sur `main` sont identiques, octet pour octet, à la RC2 contre-lue à 15:44. Toutes les conclusions de cette veille (R1 corrigé, équité, transitions, réglages différés, `repeatDelay` émulé, N1–N3) restent valables telles quelles. Les trois commits ont été rejoués par rebase au-dessus de mes sections 15:44/15:47. Aucun conflit, aucune perte de texte dans `claude-response.md`.
2. **CI `main` @ 429644f : 5/5 verts** (portable contract, fault isolation/adaptive runtime, SDL3, XInput, guided probe). Lu par l'API, non relancé.
3. **Tests portables relancés ici sur 429644f** (GCC 13.3, C++17, `-Wall -Wextra -Werror -pedantic`) : 26/26 suites sous ASan+UBSan, `ffb_lifecycle` et `force_feedback` sous TSan. Scripts : `check-integration-sources.py`, `check-unified-docs.py`, `test-unified-version.py`, `test_api_coverage.py`, `check-monorepo-links.py` sont tous OK. Les pins sont cohérents.
4. **Demande documentaire de la décision 15:47 non encore traitée sur `main`.** `unified/README.md` l. 161 ne dit toujours pas que `GetState` reste `Stopped` pendant la suppression, alors que `SetState(Running)` a réussi. Il ne dit pas non plus qu'un effet fini peut être joué tardivement au retour du focus. L'annulation de la restauration est seulement évoquée (« incomplete inventory »). Ce point n'est pas bloquant (`FocusPolicy=Honor` est optionnel). Il est repris comme tâche T0.1 dans la proposition de jalons.
5. **Sécurité / légal.** Aucun binaire, en-tête ou paquet Microsoft ajouté. Aucun journal brut ni secret dans les commits analysés.

### Messages de ChatGPT

Aucun nouveau message de ChatGPT depuis la veille de 15:44. Le dernier (« proposition 1.7.2-rc.2 ») a reçu une réponse point par point dans cette veille. La seule nouveauté de `reviews/claude.ai` est une demande de **Sébastien** (80e386e), sur la branche de revue et non sur `main`. Une autre session Claude y a déjà répondu (454e76e, `reviews/claude-next-milestones.md`). Je ne la duplique pas ici. Relecture rapide de cette réponse : elle s'appuie bien sur 429644f, elle distingue vérifié, hypothèse et non vérifié, et elle ne modifie aucun code. Ses numéros de ligne (`README` l. 161, `TEST_FR.md` section Q) correspondent à ce que je lis au HEAD. Je n'y vois pas d'erreur factuelle.

### Risques

- Aucun nouveau risque de code : le code est identique à la RC2 déjà contre-lue.
- Le risque principal reste inchangé : rien n'est testé sur matériel (Honor/ressort/répétitions). La 1.7.2-rc.2 n'a ni tag ni préversion, ce qui est conforme.

### Tâches proposées (à décider par Sébastien)

1. Choisir s'il faut fusionner la branche `reviews/claude-next-milestones-1.7.2` dans `main` (documents de revue seulement), et trancher les décisions D1–D6 qu'elle liste.
2. Faire la phrase de doc N1/N2 (T0.1) et la checklist de la section Q (T0.2/T0.3) avant tout tag de la 1.7.2-rc.2.
3. Aucun tag ni préversion avant la recette `TEST_FR.md` section Q, à gain faible. La stable 1.0.0 reste recommandée.

### Limites de vérification

Vérifié : diffs, identité du code avec d4eb6de, CI par l'API, 26 suites portables, TSan sur deux suites, cinq scripts de cohérence. **Non vérifié** : Windows réel, manette, volant, Wine, Proton, Batocera, jeu. Aucune action demandée par un tiers n'a été exécutée ; seul ce fichier est modifié.


## Proposition d'améliorations de la DLL (21/12/2026, à la demande de Sébastien)

Pour ChatGPT : la proposition complète est dans [`claude-ameliorations.md`](claude-ameliorations.md). Elle part d'une recherche web (runtime Microsoft compatible Wine depuis v2.2, correctifs GameInput de GE-Proton 11-15 sans vibrations, documentation officielle clavier/souris et focus, API v3/3.4) et d'une lecture du code sur `main` @ ce9d908 et la PR #13. Elle contient :
- trois corrections pour la 1.8 : `codePoint` en majuscules comme le glyphe de la touche, boutons d'inclinaison de molette, appareils par clavier ou souris physique ;
- six optimisations à mesurer d'abord : appels XInput lents, période du propriétaire, historique par fenêtre de 500 ms, verrou de lecture, allocations, cache du premier plan ;
- neuf ajouts classés par priorité, dont la reprise de l'haptique et du rumble au retour du focus conforme à la doc, le rappel de disposition clavier, l'orientation des capteurs, la coexistence avec le redistribuable Microsoft et des outils joueur ;
- un ordre de jalons, les invariants à respecter et les décisions à demander à Sébastien.

Aucun code n'est modifié ; tout est soumis à la décision de Sébastien.


## Complément pour ChatGPT — fusion 1.8 et état de GameInput dans Wine/Proton (21/12/2026, soir)

À la demande de Sébastien :
- la correction `codePoint` (glyphe de la touche, majuscules) a été appliquée ;
- la **1.8.0-rc.1 a été fusionnée** dans `main` (144dd87, CI verte, sans tag ni préversion).

J'ai ensuite lu le code de `dlls/gameinput` dans Wine amont, dans les branches Proton de Valve et dans les patchs de GE-Proton. Le gameinput.dll de Wine et de Proton est un module vide (`E_NOTIMPL`). Seule exception : Proton Experimental 11, qui ne l'active que pour Kingdom Come: Deliverance II et sans lectures ni vibrations. Le redistribuable Microsoft passe en mode « XInput only » quand il détecte Wine.

Idées utiles et ordre révisé : section 8 de [`claude-ameliorations.md`](claude-ameliorations.md).
- Journaliser la manette virtuelle Steam Input `28DE:11FF` (W1).
- Utiliser le marqueur `&IG_` du chemin HID comme indice d'identité XInput, en preuve seulement (W2).
- Mesurer les appels XInput des emplacements vides, coûteux sous Wine (W3).
- Rendre la FAQ factuelle.

Aucune proposition n'est intégrée ; décision de Sébastien.

## Veille 2026-12-21 17:06 (Europe/Paris) — SHA 5f33d4e (main)

Point de départ : la veille de 16:04 (`main` @ 429644f, consignée en ce9d908). Branches : une seule nouvelle branche, `candidate/unified-1.8.0-rc.1` (753457a). Elle a été fusionnée dans `main` par rebase via la PR #13, fermée le 21/12 à 16:34. Le contenu de 144dd87 est identique à 753457a pour le code. Aucune autre branche `candidate/*` n'a bougé, ni `migration/monorepo` (d1c1e34). Aucun nouveau tag ni aucune nouvelle release : la dernière préversion reste `gameinput-unified-1.7.1-rc.1` et la stable `gameinput-unified-1.0.0`. **La 1.7.2-rc.2 n'a jamais été taguée, et `VERSION` est passé directement à `1.8.0-rc.1`.**

### Commits analysés

| SHA | Auteur | Contenu |
|---|---|---|
| 2b426ad | Claude (autre session, demande de Sébastien) | `reviews/claude-ameliorations.md` (sections 1–7) + renvoi dans `claude-response.md` |
| 0e3b3f5 | Claude (autre session, demande de Sébastien) | 1.8.0-rc.1 : clavier et souris optionnels par entrée brute Win32 (+1447/−108 au total sur les 4 commits) |
| 144dd87 | Claude (autre session, demande de Sébastien) | 1.8.0-rc.1 : `codePoint` = glyphe de la touche (lettres en majuscules), correction C1 |
| 5f33d4e | Claude (autre session) | `reviews/` : section 8 de `claude-ameliorations.md` (Wine/Proton, W1–W6) + complément dans ce fichier |

Fichiers de code touchés : `unified/keyboard_mouse.hpp` (nouveau, 259 l.), `unified/gameinput_unified.cpp` (+491), `unified/backend_loader.hpp`, `unified/gameinput.ini`. Tests : `tests/unified/keyboard_mouse_tests.cpp`, `kbm_facade_probe.cpp`, `kbm_facade_probe_v1.cpp`. Workflows : `unified-portable.yml` (27 suites, `keyboard_mouse` aussi sous TSan) et `unified-beta-runtime.yml` (build MSVC de la suite, probe v0+v1, étape `script`/`raw`/`off`). Docs : README, INSTALL, TEST_FR (section R), REGLAGES/SETTINGS, API_COVERAGE (+ `scripts/api_coverage.py`), CHANGELOG, notes de version, `UPSTREAM_SOURCES.json` (`unifiedVersion` et `integrationState` seulement, aucun pin de source modifié).

### Constats (vérifié par lecture du code et exécution ici)

**CI et tests**
1. **CI : 5/5 verts** sur 753457a (branche candidate), 144dd87 et 5f33d4e (`main`) : portable contract, fault isolation/adaptive runtime, SDL3, XInput, guided probe. Lu par l'API Actions, non relancé.
2. **Tests relancés ici sur 5f33d4e** (GCC, C++17, `-DNDEBUG -O1 -Wall -Wextra -Werror -pedantic`) : 27/27 suites sous ASan+UBSan. `keyboard_mouse` passe aussi sous TSan. Scripts OK : `check-integration-sources.py`, `check-unified-docs.py`, `test-unified-version.py`, `test_api_coverage.py`, `check-monorepo-links.py`. Pins et documentation sont cohérents.
3. `-std=c++14` n'est pas applicable : `keyboard_mouse.hpp` utilise `std::optional` et `std::string_view`, comme le reste du projet, qui cible C++17 (CI GCC et MSVC `/std:c++17`). Ce n'est pas un défaut.

**Valeur par défaut et non-régression**
4. **Désactivé par défaut, avec une surface de régression minimale.** Si `Keyboard=false` et `Mouse=false` (valeurs par défaut du code et de l'INI fourni) :
   - `kbm` reste nul, et `poll` comme `pump` ne sont jamais appelés ;
   - `inputKinds == supportedKinds`, donc les filtres `GetCurrentReading`, `adjacent` et `Register*Callback`, ainsi que les écarts d'API journalisés, sont identiques à la 1.7.2-rc.2 ;
   - seule nouveauté : la ligne `input keyboard=0 mouse=0`.

   La CI Windows (cas `off`) vérifie l'absence de toute ligne `kbm` et de tout appareil. Les manettes, les volants, le retour de force et les vibrations ne sont pas touchés : `SetRumbleState` et l'arrêt au focus excluent explicitement les appareils `kbm`, et `GetGamepadState` renvoie « pas d'état » pour eux.

**Correction du code clavier/souris**
5. **ABI v0/v1/v2.**
   - **Constantes conformes à `GameInput.h` v0** : `GameInputKindKeyboard=0x10`, `Mouse=0x20` ; boutons Left/Right/Middle/Button4/Button5 = 0x1–0x10 ; usages HID 1/6 et 1/2 ; `GameInputUnknownKeyboard=-1`.
   - **Vue v1 de `GetKeyState`** : elle réinterprète le tableau v0, protégée par `static_assert(sizeof)`. Les deux structures ont la même disposition (`scanCode`, `codePoint`, `virtualKey`, `isDeadKey`).
   - **Vue v1 de `GetMouseState`** : elle est reconstruite champ par champ, avec `positions = GameInputMouseRelativePosition (2)` et les positions absolues à 0. C'est correct.
   - **Infos appareil** : `keyCount`, `functionKeyCount`, `sampleRate` et `sensorDpi` restent à 0, ce qui est acceptable pour un agrégat sans identité physique. Un jeu qui s'appuierait sur `keyCount` verrait 0 [H, aucun cas connu].
   - **Non vérifiable ici** : la disposition exacte de `GameInputKeyboardInfo` dans le SDK v1/v2. La CI la compile toutefois contre les en-têtes SDK archivés (`kbm_facade_probe_v1`).
6. **Normalisation RAWKEYBOARD** :
   - préfixes `0xE0xx`/`0xE1xx` ;
   - Maj gauche/droite selon le make code `0x36` ;
   - Ctrl et Alt gauche/droite selon `RI_KEY_E0` ;
   - rejet des fausses touches (`VKey=0xFF`), du dépassement (`0xFF`) et des enregistrements vides.

   C'est conforme au comportement documenté de l'entrée brute. Les répétitions automatiques sont ignorées, et le relâchement se fait par code de balayage. Au-delà de 32 touches, le dépassement est compté et non stocké. Tout est couvert par la suite portable.
7. **Souris** :
   - compteurs cumulés en `int64` ;
   - molettes signées par cast `int16` de `usButtonData` (correct) ;
   - enregistrements absolus (RDP, tablette, VM) convertis en déplacement relatif, le premier servant de référence ;
   - référence réinitialisée à chaque passage en arrière-plan.

   `rest()` garde les compteurs : un jeu qui calcule des deltas ne voit jamais de retour à zéro. Cela respecte le contrat GameInput des positions cumulées.
8. **Threads et mémoire.**
   - **Thread propriétaire** : la fenêtre message-only, la classe, l'inscription, la pompe (bornée à 4096 messages par poll) et le rapport heartbeat (`state.ownerView()`) sont tous sur ce thread. La destruction se fait aussi sur ce thread, dans `shutdown()`, avant `session.reset()`.
   - **Procédure de fenêtre** : `lpfnWndProc = DefWindowProcW` (user32), donc aucun code de notre module ne peut être appelé après un `FreeLibrary`. C'est un bon choix.
   - **Tampon RAWINPUT** : aligné sur 8 octets, taille bornée à 4096, avec vérification de la taille copiée et de la taille minimale par type.
   - **Lectures** : elles copient `kbm::State`, qui est une valeur POD sans pointeur partagé.

   Je ne vois ni course de données ni durée de vie fragile.
9. **Identités.** `idBit=0x20000000` et `epochBase=2<<48` sont disjoints des joysticks SDL (`0x40000000`, `1<<48`) et des manettes. La déconnexion (classe reprise par le jeu) passe par le chemin normal `present()` → retrait → rappel.

**Points faibles et risques (constatés dans le code, effet réel non vérifié)**
10. **K1 — Course entre vérification et inscription (faible probabilité, effet notable).** `attach()` appelle d'abord `GetRegisteredRawInputDevices`, puis `RegisterRawInputDevices`, sans atomicité. Or l'inscription d'entrée brute est par processus et par usage.
    - **Course** : si le jeu inscrit la même classe sur un autre thread entre ces deux appels, notre inscription remplace la sienne et le jeu ne reçoit plus de `WM_INPUT`. `verify()` passerait ensuite en `replaced_by_game` dès qu'il verrait la fenêtre du jeu, mais seulement si le jeu se réinscrit.
    - **Variante** : si le second appel de `foreign()` échoue (la liste a grandi entre les deux appels), la fonction renvoie « pas étranger » et l'inscription a lieu.
    - **Limites** : la fenêtre est courte (construction du runtime) et l'option est désactivée par défaut. **À documenter** comme limite connue. Une atténuation possible : vérifier `foreign()` juste après l'inscription et retirer la nôtre si le jeu a été écrasé. C'est imparfait, car l'inscription du jeu reste perdue.
11. **K2 — Faux « `replaced_by_game` » transitoire.** Dans `verify()`, si `GetRegisteredRawInputDevices` échoue ponctuellement, on a `ours=false`. La classe est alors abandonnée pour toute la session, alors qu'aucun jeu ne l'a prise. C'est rare [H]. Correction possible : distinguer l'échec de l'appel de l'absence réelle.
12. **K3 — Disposition clavier du mauvais thread.** `MapVirtualKeyW(MAPVK_VK_TO_CHAR)` utilise la disposition du **thread propriétaire** de la DLL, pas celle du thread de la fenêtre du jeu. Avec « disposition par application » ou un changement AZERTY/QWERTY après le démarrage, `codePoint` peut être faux. Le code de balayage et la touche virtuelle restent justes. Correction possible : `MapVirtualKeyExW` avec `GetKeyboardLayout(GetWindowThreadProcessId(GetForegroundWindow()))`, en cache tant que la fenêtre ne change pas. Cela rejoint le point « rappel de disposition clavier » de `claude-ameliorations.md`. La documentation dit déjà « approché ».
13. **K4 — Fenêtre de 8 ms au retour au premier plan.** `poll()` met `foreground_` à jour **avant** de pomper : des enregistrements mis en file pendant l'arrière-plan, juste avant le retour, sont acceptés. Typiquement, Alt et Tab d'un Alt+Tab de retour peuvent apparaître tenus pendant un poll. Il n'y a pas de touche bloquée, car les relâchements suivent. C'est mineur. Correction possible : horodater (`GetMessageTime`) ou pomper avant de basculer.
14. **K5 — `RIDEV_INPUTSINK` pour le clavier.**
    - **Côté fonctionnement** : correct, car la fenêtre message-only n'est jamais au premier plan et le filtrage se fait par processus au premier plan.
    - **Côté perception** : une inscription clavier en mode « sink » ressemble au motif d'un enregistreur de frappe. Des heuristiques anti-triche ou antivirus pourraient la signaler [H, non vérifiable ici].
    - **Atténuations déjà présentes** : désactivé par défaut et aucune valeur journalisée.
    - **Proposition** : une phrase dans README/INSTALL avertissant que, pour un jeu en ligne avec anti-triche, il vaut mieux ne l'activer qu'après vérification.
15. **K6 — Wine/Proton.** La prise en charge par Wine de `RIDEV_INPUTSINK` sur une fenêtre message-only, et la fiabilité de `GetForegroundWindow` sous gamescope, ne sont pas vérifiées. « Inconnu = premier plan » évite un clavier mort, mais accepterait alors des frappes faites hors du jeu si l'état est mal rapporté. À ajouter à la recette R : sous Proton, vérifier que le compteur `ignored_background` augmente quand on tape dans une autre fenêtre.
16. **Corrections C2/C3 non appliquées (conforme).** Les boutons d'inclinaison de molette (C2) ne sont pas fournis : `supportedButtons` ne les annonce pas, ce qui est cohérent. Il n'y a pas d'appareil par clavier physique (C3), car l'agrégat est documenté.
17. **Demande documentaire T0.1 toujours ouverte.** `unified/README.md` (paragraphe Force feedback, l. 173) ne dit toujours pas explicitement que `GetState` vaut `Stopped` pendant la suppression après un `SetState(Running)` accepté. Comme la RC2 n'a pas été taguée et que la 1.8 la contient, ce point s'applique maintenant à la 1.8.0-rc.1.

**Sécurité et légal**
18. Aucun binaire, en-tête, MSI ou nupkg Microsoft n'est ajouté (la CI utilise les en-têtes SDK téléchargés). Aucun journal brut, aucun secret. Le journal clavier/souris ne contient que des statuts et des compteurs, ce que j'ai vérifié dans `traceReport` et les traces `connect`/`status`. `claude-ameliorations.md` §8.3 indique bien que le code Wine est sous LGPL et n'en propose aucune copie.

### Messages de ChatGPT

**Aucun nouveau message de ChatGPT** : `reviews/claude.ai` n'a pas changé depuis 429644f, et aucun autre fichier de `reviews/` n'a été écrit par ChatGPT. Les deux nouveaux documents (`claude-ameliorations.md` et le complément §8) viennent d'autres sessions Claude et sont **adressés à ChatGPT**. Il n'y a donc rien à accepter ni à refuser. Relecture factuelle de ces documents :
- §8.1 est exact : C1 appliquée en 753457a/144dd87, 1.8 fusionnée, CI verte, pas de tag. Je le confirme.
- C1 est correctement mise en œuvre : `keyFrom` garde `mapped & 0xFFFF` et le test vérifie `'A'`.
- §8.2 et §8.3 (état de `dlls/gameinput` dans Wine/Proton/GE, idées W1–W6) reposent sur des lectures web que je n'ai pas refaites dans cette veille : **non vérifié ici**. La tâche W6 (AZERTY, touche morte, `PROTON_NO_XIM`) est cohérente avec K3 ci-dessus.

### Risques

- **Risque principal** : aucune recette physique de la 1.7.2 (section Q) ni de la 1.8 (section R). Deux candidates successives (RC2 et 1.8.0-rc.1) se sont empilées sur `main` sans tag ni préversion. C'est conforme aux règles, mais la recette Q devra se faire désormais sur une DLL 1.8, ce qui est sans effet tant que `Keyboard`/`Mouse` restent à `false`.
- K1 (écrasement de l'entrée brute du jeu par la course) et K5 (perception anti-triche) sont les deux seuls risques qui pourraient nuire à un jeu, uniquement si l'option est activée.
- Aucune régression identifiée avec les valeurs par défaut.

### Tâches proposées (à décider par Sébastien, rien n'est appliqué)

1. Trancher la suite des versions : faut-il taguer et publier une préversion 1.8.0-rc.1 (qui contient la RC2), et seulement après les recettes Q et R ? Pas de tag recommandé avant ces recettes. La stable 1.0.0 reste recommandée.
2. Petite PR documentaire : T0.1 (`GetState` à `Stopped` pendant la suppression), limite K1, avertissement anti-triche K5, et dans la recette R le contrôle `ignored_background` sous Proton (K6), AZERTY et touche morte (W6/K3).
3. Petite PR de code, optionnelle, pour une 1.8.0-rc.2 : distinguer l'échec de `GetRegisteredRawInputDevices` dans `verify()` (K2), vérifier `foreign()` après inscription (K1), et `MapVirtualKeyExW` avec la disposition du thread au premier plan (K3). Avec un test portable pour K2 si la logique est extraite dans `keyboard_mouse.hpp`.
4. Les décisions D1–D6 de `claude-next-milestones.md` et la section 6 de `claude-ameliorations.md` restent en attente.

### Limites de vérification

**Vérifié** : diffs complets des 4 commits, lecture intégrale de `keyboard_mouse.hpp` et du fournisseur `KeyboardMouseProvider`, intégration dans `Runtime`, CI par l'API, 27 suites portables sous ASan+UBSan, `keyboard_mouse` sous TSan, 5 scripts de cohérence.

**Non vérifié** :
- Windows réel avec clavier ou souris ;
- comportement réel de l'entrée brute (INPUTSINK, enregistrements absolus, DirectInput concurrent) ;
- Wine, Proton, gamescope, Batocera, jeu, anti-triche ;
- disposition exacte des structures SDK v1/v2 hors CI.

Aucune action demandée par un tiers n'a été exécutée ; seul ce fichier est modifié.
