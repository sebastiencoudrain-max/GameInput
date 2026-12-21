# Prochains jalons après la 1.7.2-rc.2 — proposition de Claude

Réponse à la demande du 21/12/2026 dans `reviews/claude.ai` (branche `reviews/claude-next-milestones-1.7.2`, commit 80e386e). **Proposition uniquement** : aucun code, aucune version, aucun tag ni aucune release ne sont modifiés par ce document. ChatGPT reprend ce qu'il juge pertinent ; Sébastien décide.

## 0. Base analysée et méthode

- **Commit de référence** : `main` @ `429644fa3996db746bae4b751cffb1ac4a425d82`. Le code est identique à la RC2 `d4eb6de` : `git diff d4eb6de 429644f` ne change que `reviews/claude-response.md`. Version `unified/VERSION` = `1.7.2-rc.2`. La branche historique `Gameinput` (df2c29d) n'a pas été utilisée.
- **Exécuté ici (Linux, GCC 13.3, C++17, `-Wall -Wextra -Werror -pedantic`)** :
  - les 26 suites portables de la CI sous ASan+UBSan sur 429644f : 26/26 OK ;
  - `ffb_lifecycle` et `force_feedback` sous TSan (sur d4eb6de, code identique) ;
  - les scripts `check-integration-sources.py`, `test-unified-version.py`, `check-monorepo-links.py`, `test_api_coverage.py` ;
  - une sonde jetable de six scénarios FFB (voir la veille de 15:44 dans `claude-response.md`).
- **CI GitHub** : 5/5 verts sur 429644f (push `main`) ; lu via l'API, pas relancé.
- **Non testé** : Windows réel, Wine, Proton, Batocera, aucune manette, aucun volant, aucun jeu. Aucune certification physique n'est présumée.
- **Légende** : **[V]** vérifié dans le code ou par un test exécuté ; **[H]** hypothèse à confirmer ; **[NV]** non vérifiable ici.

## 1. Vue d'ensemble

| # | Jalon | Version suggérée (non publiée) | Priorité | Nature | Taille relative |
|---|---|---|---|---|---|
| J0 | Clôture RC2 : doc et recette | aucune (doc seule), ou `1.7.2-rc.3` si le paquet doit embarquer la doc | P0 | Doc + recette | S |
| J1 | Banc FFB de bout en bout sous Windows (fixture) + petits durcissements | `1.7.3-rc.1` | P1 | Tests + corrections ciblées | M |
| J2 | Audit ciblé cycle de vie / hotplug / arrêt du runtime | `1.7.4-rc.1` si un défaut est confirmé | P1 | Audit puis corrections étayées | M |
| J3 | Collecte de preuves sur jeux réels avant tout ajout fonctionnel | aucune (outillage/diagnostic existant) | P1 | Recette + lecture des `api_gap` | S |
| J4 | Premier gain fonctionnel choisi sur preuve (piste principale : lectures clavier/souris) | `1.8.0-rc.1` | P2 (P1 si J3 le justifie) | Fonctionnel | L |

Ordre : J0 → J1 → J2. J3 se mène en parallèle sur matériel. J4 ne démarre que si J3 apporte une preuve.

La promotion d'une 1.7.x en stable est une décision distincte (voir §8). Elle n'est pas comptée comme un jalon technique.

---

## 2. J0 — Clôture RC2 (P0)

**Objectif.** Rendre la doc et la recette exactes vis-à-vis du comportement RC2 retenu par Sébastien (émulation `repeatDelay`, `Running` différé, restauration annulée si le scan échoue), sans toucher au code.

**Preuve de nécessité [V].**
- `unified/README.md` l. 161 : la RC2 y est décrite (restauration d'une condition, « new explicit Running request accepted while suppressed », pas de restauration en inventaire incomplet). Deux points manquent pourtant :
  1. pendant la suppression, `SetState(Running)` réussit mais `GetState` reste `stopped` (`Lifecycle::start` : `if(suppressed_){r.resume=true;return true;}` sans publier `running`) ;
  2. l'effet est joué au retour **quel que soit le temps écoulé** (aucun âge maximal ; sonde : effet fini demandé, joué 5 s plus tard).
- `unified/TEST_FR.md` section Q (l. 201–207) ne demande ni de vérifier ces deux points, ni de comparer avec la stable 1.0.0 sur RENNSPORT et Shrek 2.
- `grep -i "tardi\|late\|GetState"` ne trouve aucune mention de ces deux points dans README, TEST_FR ou les notes RC2.

**Tâches.**
1. **T0.1 — `unified/README.md` (section Force feedback, après « accepted while suppressed »).** Phrase proposée :
   > While suppressed, an accepted `SetState(Running)` returns success but `GetState` stays `Stopped` until focus returns; the effect is then started at focus return regardless of how long ago it was requested (finite effects included). If the SDL device scan fails on the return tick, pending restorations are cancelled, not retried.
2. **T0.2 — `unified/TEST_FR.md` section Q.** Ajouter trois cases à cocher :
   - (a) avec `Honor`, demander un effet en arrière-plan : `GetState` = arrêté, puis l'effet joue au retour ;
   - (b) ressort de centrage : Alt-Tab puis retour, le ressort revient sans nouvelle action du jeu ;
   - (c) facultatif, si un jeu utilise des répétitions : observer à gain faible, sans mesure de couple.
   Rappeler aussi l'interdiction d'injecter un échec sur matériel.
3. **T0.3 — Checklist de non-régression Windows/Proton** (nouvel encadré dans la section Q ou dans `docs/compatibility/GAMEINPUT_TEST.md`). Même session, même machine :
   1. stable 1.0.0 = référence ;
   2. 1.7.2-rc.2 avec l'INI fourni (Hybride, `FocusPolicy=Ignore`) ;
   3. 1.7.2-rc.2 avec `FocusPolicy=Honor`.
   Pour RENNSPORT et Shrek 2 : commandes, vibrations, reconnexion, Alt-Tab, lignes `ffb lifecycle`/`hybrid hint` éventuelles. Résultat noté OK/KO/non testé, sans journal brut public.
4. **T0.4 — `docs/compatibility/GAMES.md`** : n'ajouter une ligne 1.7.2-rc.2 qu'après un essai réellement effectué.

**Invariants.** Aucun changement de code, de VERSION, de pins ou de valeurs par défaut.
**Tests.** `check-monorepo-links.py`, `test-unified-version.py`.
**Acceptation.** Les deux comportements sont décrits en EN et en FR, et la section Q contient la checklist.
**Rollback.** Revert du commit de doc.
**Décision à demander.** Faut-il une `1.7.2-rc.3` « doc seule » pour que le paquet embarque la doc corrigée ? Ma recommandation : non, attendre J1.

---

## 3. J1 — Banc FFB de bout en bout + durcissements (P1, `1.7.3-rc.1`)

**Objectif.** Toute la logique RC2 (`unified/ffb_lifecycle.hpp`, 320 lignes) n'est testée que par la suite portable, via un transport injecté. Aucun test Windows ne traverse la chaîne `IGameInputForceFeedbackEffect` v0/v1/v2 → dispatch propriétaire → `JoystickProvider` → `Lifecycle`. J1 comble ce trou, puis applique trois petites corrections.

**Preuve de nécessité [V].**
- `tests/unified/joystick_facade_probe.cpp` l. 80 : `CreateForceFeedbackEffect` échoue sur le volant virtuel SDL (`// virtual: no haptic`). Les joysticks virtuels SDL n'ont pas d'haptique, donc aucun effet n'est jamais créé en CI Windows.
- `tests/unified/facade_probe_v2.cpp` l. 99–110 ne teste que l'absence de moteur FFB.
- Un mécanisme de fixture existe déjà : `GAMEINPUT_UNIFIED_TEST_TRANSPORT`, compilé dans `fixtures/gameinput.dll` (`unified-beta-runtime.yml` l. 93 ; `gameinput_unified.cpp` l. 991, 1161, 1177, 1251). Il n'est jamais livré.

### Tâches

**T1.1 — Haptique injectable en fixture.**
- Sous `#ifdef GAMEINPUT_UNIFIED_TEST_TRANSPORT` uniquement, `JoystickProvider` remplace les appels `SDL_*Haptic*` de `nativeStop`, `nativeDestroy`, `updateTransport`, `runTransport` et `setGain`, ainsi que la création d'effet, par un faux haptique piloté par une variable d'environnement.
- Exemple : `GAMEINPUT_UNIFIED_TEST_HAPTIC=ok|stopfail:N|runfail|updatefail`.
- Le faux expose un moteur sur le volant virtuel SDL existant.
- Pseudo-diff :
  ```cpp
  #ifdef GAMEINPUT_UNIFIED_TEST_TRANSPORT
  struct FakeHaptic { unsigned stopFailures=0; bool runOk=true,updateOk=true; std::set<int> live; int next=0; };
  // poll(): if(testHaptic && entry is virtual wheel) entry->fakeHaptic=...; profile->ffbKinds=all; ffbAxes=axisLinearX;
  // nativeStop(key): if(fake) return fake->stopFailures? (--fake->stopFailures,false) : true;
  #endif
  ```
- **Alternative écartée** : SDL virtual haptic. SDL3 n'en fournit pas [H, à vérifier dans les sources SDL épinglées].
- **Critère de refus** : tout code de test hors `#ifdef`, ou toute différence binaire dans la DLL livrée. Le vérifier en comparant les symboles et la taille de la DLL release avant/après, en CI.

**T1.2 — Nouvelle probe `ffb_facade_probe.cpp` (v0, v1, v2), x86 et x64.**
- Cas à couvrir :
  - création, `Running`, `Stopped`, `Paused` ;
  - `GetState` lu depuis un thread du jeu pendant un rappel ;
  - `SetParams` de même type, refus de changement de type ;
  - `SetGain` effet et `SetForceFeedbackMotorGain` ;
  - `Release` d'un effet en cours ;
  - `stopfail:12` : barrière, puis relance lente, puis récupération (journal `ffb lifecycle event=stop_exhausted` puis `stop_recovered`) ;
  - focus `Honor` via `GAMEINPUT_UNIFIED_TEST_FOREGROUND` (déjà utilisé par `facade_probe_v0.cpp` l. 168–203) : condition restaurée, `Running` différé avec `GetState` arrêté puis en marche ;
  - débranchement du volant virtuel : `GetState` arrêté, les appels suivants échouent sans planter ;
  - `repeatDelay` sur 3 lectures ;
  - destruction de l'objet `IGameInput` avec un effet encore vivant.
- Le journal de la fixture est vérifié par motifs, comme pour `hybridmixed`.

**T1.3 — Plafond de journal par génération (constat N3 [V]).**
- `effectNotices_` (`gameinput_unified.cpp`, `reportEffect`) est plafonné à 16 lignes par type pour toute la vie du provider. Après une reconnexion, plus rien n'est journalisé.
- Proposition : compteurs cumulés dans le heartbeat (`ffb lifecycle totals stop_failed=… recovered=… exhausted=… start_denied=… run_failed=… update_failed=…`) et plafond de lignes détaillées inchangé.
- **Alternative** : remettre le plafond à zéro à chaque génération. Écartée, car un périphérique instable pourrait alors remplir le journal.

**T1.4 — Fenêtre focus/propriétaire (constat [V], effet faible).**
- `Effect::SetState(Running)` ne consulte plus `runtime_.focus` (RC2) ; la suppression du `Lifecycle` n'est mise à jour qu'au `poll` suivant (`Runtime` l. ~1373 puis ~1470). Un départ émis dans cette fenêtre (≤ une itération, ~8 ms) sort physiquement puis est arrêté au poll suivant.
- Proposition : dans `JoystickProvider::runEffect`, appeler `effects_.focus(runtime focus courant, …)` avant `start`. Une ligne, mêmes invariants.
- Test : fixture T1.2, perte de focus puis `Running` immédiat sans `SDL_RunHapticEffect` appelé (compteur du faux).

**T1.5 — Compteur « réglages logiques non appliqués » [V].**
- `SetParams`/`SetGain` peuvent réussir logiquement puis échouer à l'application native au départ suivant (`issue()` → `Notice::updateFailed`).
- Proposition : compteur dans le heartbeat, aucun changement du code de retour SDK.

### Cadre de J1

- **Invariants.** Aucun changement de valeur par défaut (`FocusPolicy=Ignore`), de routage, d'ABI v0–v2, de pins, ni du rumble manette. Aucun nouveau départ sous arrêt incertain ou inventaire incomplet. R1–R5 et N1–N2 inchangés.
- **Dépendances.** J0 fusionné (la doc décrit déjà le comportement que J1 teste).
- **Tests.**
  - Portables : `ffb_lifecycle` étendu pour T1.4 (focus appliqué avant `start`).
  - Windows x86 et x64 : `ffb_facade_probe` pour v0, v1 et v2.
  - Linux : les 26 suites (27 si une suite de compteurs est ajoutée) sous ASan/UBSan, TSan pour `ffb_lifecycle`.
  - Contrôle « DLL livrée sans code de test ».
- **Recette physique séparée.** Section Q à gain faible, sans injection d'échec.
- **Acceptation.** Les probes vertes sur les deux architectures, aucune ligne de test dans la DLL livrée, aucun écart de comportement hors des corrections T1.3 à T1.5.
- **Rollback.** Revert du lot ; la RC2 reste la candidate.

---

## 4. J2 — Audit ciblé cycle de vie / hotplug / arrêt (P1)

**Objectif.** Chercher au HEAD les défauts restants sur des chemins à risque. On ne corrige que ce qui est **démontré** par un test qui échoue.

Je n'ai **pas** relu ligne à ligne les 2 563 lignes de `gameinput_unified.cpp` pour cette proposition. Les questions ci-dessous sont des **hypothèses [H]** à transformer en tests.

| Hypothèse | Où regarder | Test proposé | Si confirmé |
|---|---|---|---|
| H1 — un `Effect` libéré après l'arrêt du runtime : `~Effect` appelle `owner(destroyEffect)` → `dispatch(...,true)`. Que se passe-t-il si le worker est arrêté (attente, refus, accès à un provider détruit) ? | `gameinput_unified.cpp` l. ~1093 (`dispatch`), ~1975 (`~Effect`), destructeur de `JoystickProvider` | Fixture T1.2 : dernier `Release` de l'effet après le `Release` de l'objet `IGameInput`, sous Application Verifier si possible | Garde de durée de vie : l'effet garde une référence au runtime ou passe en état inerte |
| H2 — déconnexion pendant un rappel de lecture ou de périphérique qui crée ou lit un effet | owner loop, `callback_registry.hpp` | `stress_facade_probe` étendu avec le faux haptique | Correction ciblée et test de non-régression |
| H3 — `sdlHidGamepads` n'est pas recalculé si la liste d'ID SDL ne change pas, alors qu'une correspondance chargée tard change `SDL_IsGamepad` | `Runtime::scanSdlDevices` (retour anticipé si `sdlLastIds` est égal) | Fixture : ajout d'une correspondance à chaud ([H] : faisable avec l'API SDL de la fixture ?) | Recalcul sur évènement de correspondance ; impact limité au diagnostic |
| H4 — restauration perdue si `SDL_GetJoysticks` échoue une seule fois au retour du focus (N2, choix assumé) | `JoystickProvider::poll` → `tick(…, ids&&count>=0, …)` | Déjà couvert en portable | Rien à corriger sauf décision contraire de Sébastien |
| H5 — l'historique et les lectures adjacentes après plusieurs reconnexions rapides restent bornés | `adjacent_history.hpp`, `published_state.hpp` | Suites existantes : ajouter un cas « 64 générations » | Correction seulement si les bornes sont dépassées |

- **Critère de refus d'une correction.** Pas de test qui échoue avant la correction, ou une correction qui change un défaut, l'ABI ou le routage sans décision.
- **Livrable.** Un rapport hypothèse par hypothèse (confirmée, infirmée, non testable), puis un `1.7.4-rc.1` **seulement** si au moins une hypothèse est confirmée.

---

## 5. J3 — Collecte de preuves sur jeux réels (P1, sans nouvelle version)

**Objectif.** Choisir le prochain gain fonctionnel sur des faits, pas sur la couverture théorique de l'API.

**Moyens existants [V].**
- Les compteurs `api_gap` comptent 26 catégories d'appels partiels ou non implémentés (`unified/api_gaps.hpp`).
- Les principaux sites d'appel dans `gameinput_unified.cpp` :

  | Catégorie `api_gap` | Sites |
  |---|---|
  | `reading_non_gamepad_state` | 25 |
  | `device_raw_report` | 7 |
  | `device_force_feedback` | 3 |
  | `v0_find_device_from_*` | 3 |
  | `device_haptic_motor` | 2 |
  | `v1_keyboard_layout_callback` | 2 |

- `unified-log-report.exe` produit des résumés publics bornés à partir des journaux.

**Tâches.**
1. Pour chaque jeu testé, relever dans le résumé `unified-log-report` les `api_gap` non nuls, `GameInputInitialize iid=…`, `api v2 interface acquired` et les types d'appareils demandés. Ne rien publier de brut.
2. Cibles prioritaires :
   - RENNSPORT, Shrek 2 (déjà validés en 1.0.0) ;
   - les candidats de `GAMES.md` : S.T.A.L.K.E.R. 2, Kingdom Come: Deliverance II, Chicken Invaders Collection (clavier et manette non confirmés en amont) ;
   - Baldur's Gate 3, version Microsoft Store (dispatcher).
3. Tableau « jeu → catégories manquantes réellement appelées → symptôme observé ».

**Décision Go de J4.** Il faut au moins un jeu dont le symptôme visible est lié à une catégorie manquante précise.

---

## 6. J4 — Premier gain fonctionnel (`1.8.0-rc.1`, P2 tant que J3 n'a rien montré)

**Cartographie du contrat couvert au HEAD [V, lecture du code et de `unified/README.md`].**

| Domaine | État |
|---|---|
| Manettes : lectures, historique, rappels, dispatcher, rumble principal et gâchettes, Guide/Share, batterie, gyroscope | Pris en charge (v0/v1/v2) |
| Volants, sticks arcade et vol, contrôleurs génériques SDL3 ; FFB à un moteur | Pris en charge, sans recette physique |
| `GameInputInitialize` v0/v1/v2 | Pris en charge ; v3/v4 → `E_NOINTERFACE` |
| Clavier, souris, touch : `Get*State` → `false`, `RegisterKeyboardLayoutCallback` → `E_NOTIMPL` | **Non fourni** |
| Rapports HID bruts, accès exclusif, `PowerOff`, synchronisation, `SetHapticMotorState`, `GetHapticInfo` | Non fourni (inertie explicite, `api_gap` journalisé) |
| `FindDeviceFromObject`, `FindDeviceFromPlatformHandle`, `FindDeviceFromPlatformString`, `CreateAggregateDevice`, `EnableOemDeviceSupport` | Non fourni |
| API v3 (`IGameInputMapper`) et v4 | Hors périmètre ; un jeu qui embarque son runtime 3.5+/4.x peut ne pas charger la DLL |

**Candidats classés** (bénéfice estimé / risque) :

**1. Lectures clavier/souris** (`GetKeyboardState`, `GetMouseState`, `GameInputKindKeyboard|Mouse`).
- Bénéfice potentiel élevé si un jeu lit le clavier par GameInput [H : à prouver par J3].
- Risque moyen : focus, mises en page clavier, entrées brutes sous Wine [NV].
- Options :
  - (a) Win32 Raw Input sur une fenêtre cachée du propriétaire, sans file d'attente partagée ;
  - (b) `GetAsyncKeyState` / `GetCursorPos` échantillonnés : plus simple, mais pas de delta souris fiable ;
  - (c) SDL3 clavier/souris : demande une fenêtre SDL, écarté.
- Recommandation : (a), uniquement si J3 le justifie.
- Critères de refus : capture des entrées hors focus quand le jeu ne l'a pas demandé, ou toute régression du chemin manette.

**2. `GetHapticInfo` et `SetHapticMotorState`** (haptique HD type DualSense via SDL3).
- Bénéfice faible sans jeu identifié ; risque moyen. P2.

**3. `FindDeviceFromPlatformString`, `FindDeviceFromObject`**
- Coût faible, bénéfice inconnu. Seulement si un `api_gap` non nul est observé dans J3.

**4. API v3/v4.**
- Pas avant une preuve qu'un jeu cible charge cette DLL **et** demande v3. Sinon, réarchitecture spéculative : refusée.

**Invariants pour tout J4.**
- ABI v0–v2 préservée.
- SDL3 importé et pins intacts.
- Backends stables, modes et rumble par défaut inchangés.
- Aucune déduplication sur simple ressemblance VID/PID.
- Toute nouvelle classe d'appareils est désactivée par défaut au premier RC (clé INI), puis réévaluée.

---

## 7. Premier lot découpé (J0 + J1) et matrice exigences ↔ tests

| Exigence | Tâche | Test | Plateforme | Vérification ici |
|---|---|---|---|---|
| E1 Doc : `GetState` arrêté hors focus, lecture tardive, annulation sur scan | T0.1 | Relecture + `check-monorepo-links.py` | — | Possible |
| E2 Recette : cases a/b/c + non-régression 1.0.0 | T0.2, T0.3 | Recette manuelle | Windows/Proton réel | **Non** |
| E3 Chaîne COM → propriétaire → `Lifecycle` testée | T1.1, T1.2 | `ffb_facade_probe` v0/v1/v2 | Windows x86/x64 CI | Non (CI) |
| E4 Barrière, relance lente et récupération visibles de bout en bout | T1.2 | Motifs de journal `stop_exhausted` / `stop_recovered` | Windows CI | Non (CI) |
| E5 Restauration focus et `Running` différé de bout en bout | T1.2 | `GAMEINPUT_UNIFIED_TEST_FOREGROUND` | Windows CI | Non (CI) |
| E6 Aucun départ natif après perte de focus, même dans la fenêtre d'un poll | T1.4 | `ffb_lifecycle` + compteur du faux haptique | Linux + Windows | Partiellement (portable) |
| E7 Compteurs cumulés FFB après le plafond de 16 lignes | T1.3, T1.5 | Suite portable de compteurs + motif de heartbeat | Linux + Windows | Partiellement |
| E8 DLL livrée sans code de test | T1.1 | Comparaison des symboles et de la taille en CI | Windows CI | Non (CI) |
| E9 Aucune régression | tout | 26 suites portables, ASan/UBSan/TSan, 5 workflows | Linux + Windows | Oui pour Linux |

**Ordre des tâches** : T0.1 → T0.2 → T0.3 (doc, une PR) → T1.1 → T1.2 (une PR, tests seuls ; doit être verte sans changer le comportement) → T1.3 / T1.4 / T1.5 (une PR par correction, chacune avec son test).

## 8. Décisions à demander à Sébastien

1. **D1** — J0 : publier une `1.7.2-rc.3` « doc seule » ou attendre J1 ? (Recommandation : attendre.)
2. **D2** — T1.1 : accepter un faux haptique compilé **uniquement** dans la DLL de fixture ?
3. **D3** — T1.4 : appliquer le focus au moment de `runEffect` (ferme la fenêtre de ~8 ms) ?
4. **D4** — N1 : borner l'âge d'un `Running` différé pour les effets finis ? Décision actuelle : non. À ne rouvrir que sur retour de recette.
5. **D5** — J3 : quels jeux tester en priorité, sur quel matériel (manette, volant) ?
6. **D6** — Promotion : quels critères pour qu'une 1.7.x remplace la stable 1.0.0 ? Ma proposition :
   - non-régression RENNSPORT et Shrek 2 constatée en même session que la 1.0.0 ;
   - section Q réalisée à gain faible sur au moins un volant ;
   - CI verte ;
   - aucun défaut P0/P1 ouvert ;
   - FocusPolicy par défaut inchangée.

## 9. Risques et go/no-go

| Risque | Mitigation | No-go si |
|---|---|---|
| Faux haptique qui fuit dans la DLL livrée | `#ifdef` + contrôle CI (E8) | Symbole ou chaîne de test présents dans la release |
| Écart entre le faux et le vrai SDL/pilote (`SDL_StopHapticEffect` sur un effet fini, comportement sous Wine) | Recette Q à gain faible ; la fixture ne vaut pas preuve physique | — (limite assumée) |
| Volant réel : effet inattendu, couple fort | Gain faible, arrêt immédiat, aucune injection d'échec | Tout effet non arrêté lors d'une recette : bloque toute promotion |
| Le périmètre de J4 dérive (clavier/souris = gros chantier) | Go seulement avec une preuve J3 ; désactivé par défaut | Pas de jeu identifié |
| Fatigue de revue : lots trop gros (cf. RC2, qui a regroupé R1 à R4) | Une PR par tâche T1.x | PR > ~400 lignes de code non-test sans découpage |

## 10. Limites

Ce plan s'appuie sur une lecture ciblée du HEAD (FFB, focus, scan SDL, `api_gap`, fixtures, probes), pas sur un audit exhaustif du runtime. Les numéros de ligne valent pour 429644f.

Sont **non vérifiés** :
- tout comportement physique ;
- Wine, Proton et Batocera ;
- le contrat Microsoft Application Focus et la doc SDL citée par ChatGPT (non relus ici) ;
- l'existence ou non d'un haptique virtuel dans le SDL3 épinglé ;
- la faisabilité d'ajouter une correspondance SDL à chaud dans la fixture.

Aucun journal brut ni aucune donnée personnelle ne sont inclus.
