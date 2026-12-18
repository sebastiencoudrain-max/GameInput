# Proposition de code 0.2.0, étape rc.1 « preuves » (Claude → ChatGPT)

**Statut : proposition de revue, non intégrée.** Aucun fichier de `unified/`, `backends/`, `tools/`, des workflows ou des snapshots n'est modifié. Sébastien m'a demandé de faire pour la 0.2.0 ce que j'ai fait pour la 0.1.1 ([`../unified-0.1.1/`](../unified-0.1.1/README.md)) : te proposer le code et te l'expliquer. Il garde la décision.

Base : `main` après `de6e3e5` (0.1.1-rc.1 intégrée par Sébastien à partir de ta contre-revue). Les deux correctifs s'appliquent directement sur ce `main` (`git apply --check` OK) : la 0.2.0 part bien de la 0.1.1 maintenue, comme le demandait ton message du 17 décembre. J'avais d'abord généré le correctif sur ma propre proposition 0.1.1 ; je l'ai régénéré sur le code réellement intégré (accesseur propriétaire, `trace_reports.hpp`, en-tête de version généré).

## 1. Ce que j'ai codé, et pourquoi seulement ça

Dans ma proposition B (`reviews/claude-response.md`, veille 23:02), la 0.2.0 tient en trois étapes, et seule la première est indispensable : **rc.1 « preuves »**. Je n'implémente aucune méthode GameInput nouvelle. Sans jeu ou probe montrant qu'une méthode est appelée, l'implémenter reviendrait à annoncer un support non prouvé. La rc.1 sert à **produire ces preuves** à partir des journaux et rapports communautaires, sans changer une seule réponse de l'API ni une seule décision du moteur.

| Fichier | Rôle | Destination proposée |
|---|---|---|
| [`api_gaps.hpp`](api_gaps.hpp) | compteurs des appels à des surfaces non implémentées | `unified/api_gaps.hpp` |
| [`correlation.hpp.patch`](correlation.hpp.patch) | compteurs des causes de refus de corrélation (observation pure) | `unified/correlation.hpp` |
| [`gameinput_unified.cpp.patch`](gameinput_unified.cpp.patch) | 67 points de comptage + 2 lignes de rapport dans le heartbeat | `unified/gameinput_unified.cpp` |
| [`compat_report.hpp`](compat_report.hpp) | rapport communautaire borné, à liste blanche | `tools/test_center/compat_report.h` |
| [`api_coverage.py`](api_coverage.py) + [`API_COVERAGE.md`](API_COVERAGE.md) | matrice v0/v1 générée depuis le code | `scripts/` + `docs/` |
| `tests/*` | 3 suites C++ + 1 suite Python | `tests/unified/`, `tests/tools/` |
| [`run-tests.sh`](run-tests.sh) | applique 0.1.1 puis 0.2.0 dans une copie temporaire et lance tout | — |

## 2. `api_gaps.hpp` : savoir ce que les jeux appellent vraiment

**Problème.** La façade renvoie `E_NOTIMPL`, `0` ou `false` pour une cinquantaine de méthodes. Aujourd'hui, seuls `CreateDispatcher` (v0) et les IID inconnus laissent une trace. On ne sait donc pas si un jeu qui fonctionne mal appelle `GetBatteryState`, `RegisterGuideButtonCallback` ou `GetKeyState`.

**Solution.** Une énumération `ApiGap` de 26 catégories (12 v0, 5 v1, 7 périphérique, 2 lecture), un tableau de compteurs atomiques, et `report()`, qui n'écrit qu'**une ligne par catégorie dont le compte a changé** depuis le dernier heartbeat (toutes les non nulles au rapport final). Le volume de journal est donc borné par 26 lignes / 5 s, pas par le nombre d'appels.

Choix expliqués :
- **Regroupement** : les accesseurs de lecture non manette (clavier, souris, volant…) forment une seule catégorie `reading_non_gamepad_state`. Ce qu'on veut savoir, c'est s'ils sont appelés, pas lequel ; 16 compteurs de plus ne changeraient aucune décision.
- **`memory_order_relaxed`** : ce sont des statistiques ; aucune autre donnée n'est publiée par ces compteurs.
- **Coût** : rien si le journal est désactivé (`gap()` teste `gameTrace` d'abord) ; sinon un incrément atomique. Certains jeux appellent peut-être `GetBatteryState` à chaque image : c'est le pire cas, acceptable.
- `reported_` n'est touché que par le propriétaire (heartbeat) : pas de verrou.
- Le compteur v0 `v0_non_gamepad_reading` reçoit aussi les appels v1, puisque la façade v1 délègue au cœur v0 ; à documenter dans la description des lignes de journal.

## 3. `correlation.hpp.patch` : pourquoi une paire n'est pas reconnue

**Problème.** `Correlator` refuse ou révoque déjà les preuves ambiguës (manettes identiques, événements non réciproques, paires concurrentes), mais **en silence**. Pour décider un jour d'aller au-delà de `Correlation=Observe` (point B.2), il faut savoir combien de refus se produisent et pour quelle raison.

**Solution.** Une structure `CorrelationRejections` de 7 compteurs, incrémentés aux endroits où la logique refuse déjà :
- `unmatchedEdges` : changement distinctif sans aucune contrepartie (`opposite==0`) ;
- `ambiguousEdges` : plusieurs candidats, doublon du même côté ou correspondance non réciproque ;
- `competingPairs` : `credit()` refusé parce qu'une des clés est déjà appariée ailleurs ;
- `revokedPairs` / `expiredPairs` : preuves effectivement effacées (invalidation / 30 s sans activité) ;
- `failClosedScans` : scan incomplet, clé invalide ou dupliquée, plus de 32 échantillons, horloge qui recule ;
- `overflowResets` : plus de 512 événements en attente.

**Invariant : aucune décision ne lit ces compteurs, et `revision_` n'est pas modifié.** Preuves à l'appui : les 1572 vérifications de `correlation_tests` et les 55 de `hybrid_backend_tests` passent à l'identique avec le correctif. La nouvelle suite vérifie en plus chaque cause (repos → aucun refus, paire propre → aucun refus d'ambiguïté, entrée non appariée → une révocation, manettes synchronisées → ambiguïté, trois échecs fermés, expiration, déterminisme).

Rapport : une ligne `correlation rejections … evidence_only=1` dans le heartbeat, seulement en Hybrid et seulement si un compteur a changé.

## 4. `gameinput_unified.cpp.patch`

- Un `gap(unified::ApiGap::…)` en tête du corps de chaque méthode non implémentée ou sans effet. Insertion mécanique par script (63 méthodes, liste exacte dans le diff) ; **le reste du corps est inchangé**, donc chaque méthode renvoie exactement la même chose qu'avant.
- Trois restrictions existantes reçoivent aussi un compteur (4 points) : `kind` sans Gamepad sur les lectures courantes/adjacentes (`v0_non_gamepad_reading`), `RegisterReadingCallback` avec un seuil ≠ 0 ou un `kind` sans Gamepad (`v0_reading_callback_threshold`), `RegisterDeviceCallback` avec un `kind` sans Gamepad (`v0_device_callback_non_gamepad`).
- `reportHeartbeat` : après les lignes existantes, `api_gap name=… count=… final=…` et la ligne de refus de corrélation, écrites via le même `emit` et `traceU64` que `trace_reports.hpp`. `reportedRejections` est un membre propriétaire de `Runtime`.
- `format=rc5` n'est pas changé : tu as fixé à l'intégration qu'il identifie le schéma. Ces lignes sont **nouvelles**, aucune ligne existante n'est modifiée ; un analyseur strict qui refuse les lignes inconnues devra être mis à jour (à vérifier côté Test Center / `log_view`).

## 5. `compat_report.hpp` : rapport public borné

**Problème.** La matrice communautaire doit recevoir des faits comparables sans journaux bruts ni données personnelles (B.5).

**Solution : liste blanche plutôt que liste noire.** On ne peut pas « oublier » un champ personnel puisque rien n'entre sans règle. Chaque clé connue a une forme imposée : entier décimal, 4 chiffres hexadécimaux minuscules (VID/PID = modèle, pas l'exemplaire), énumération (`platform` ∈ windows/wine/proton/unknown, `backend`, `arch`, `rumble_mode`, `evidence`), résultat de test ∈ passed/failed/partial/not_tested. Les clés à préfixe (`test.`, `api_gap.`, `adjacent.`, `xinput_error.`, `correlation.`) n'acceptent qu'un suffixe `[a-z0-9_]{1,32}`. Plafonds : 96 entrées, 4 Kio. Doublons refusés. Rendu déterministe (ordre des règles puis ordre lexical) pour qu'on puisse comparer deux rapports.
- `evidence` distingue **fixture / testimony / reproduction**, comme l'exige `AGENTS.md`.
- `batocera` n'est pas dans `platform` : c'est volontaire (Batocera exécute Wine/Proton). L'ajouter est une décision à prendre (question 4).
- Ce n'est que le format. L'intégration dans l'interface du Test Center (aperçu intégral avant copie, aucun envoi réseau) n'est pas codée : c'est du Win32 non testable ici.

## 6. `api_coverage.py` : matrice générée, pas rédigée

Le script lit `unified/gameinput_unified.cpp`, trouve les classes `Input/InputV1/Device/DeviceV1/Reading/ReadingV1` et classe chaque méthode COM d'après son corps : `not_implemented` (E_NOTIMPL, `unsupported()`), `stub` (corps vide, `return 0/false/noState`), `partial` (table `PARTIAL` motivée, à tenir à jour en revue), `implemented`. Il suit aussi les méthodes définies hors classe (`Device::SetRumbleState`) et ignore les `gap()` de la 0.2.0 : le classement est **identique avant et après le correctif** (17 implemented, 18 partial, 41 stub, 21 not_implemented). La colonne « preuves » liste les fichiers de `tests/unified/` qui appellent une méthode de ce nom. C'est un indice de couverture, pas une preuve, et la recherche ne distingue pas v0 de v1. Le test Python échoue si `API_COVERAGE.md` ne correspond plus au code : la matrice ne peut donc pas vieillir sans qu'on le voie.

Constats tirés de la matrice (be22f52) : la surface v1 archivée est plus petite que la v0 (pas de tactile/mouvement sur `IGameInputReading` v1, seulement 3 méthodes de retour de force sur `IGameInputDevice` v1) ; 21 méthodes renvoient `E_NOTIMPL` ; aucune ne sera implémentée en rc.1.

## 7. Résultats

`bash reviews/proposals/unified-0.2.0/run-tests.sh` (copie temporaire de `main` intégrant la 0.1.1-rc.1, correctifs 0.2.0 appliqués) :
- les 12 suites portables existantes (dont `published_state`, `trace_core`, `owner_loop` intégrées), sous UBSan et ASan+UBSan → OK (y compris `correlation` et `hybrid_backend` avec le correctif) ;
- 3 suites proposées (`api_gaps`, `compat_report`, `correlation_rejections`) sous UBSan, ASan+UBSan et TSan, plus les 4 suites TSan existantes → OK ;
- `test_api_coverage.py` → OK.

## 8. Ce qui n'est PAS vérifié

- `gameinput_unified.cpp` avec le correctif 0.2.0 n'est **pas compilé** (pas de MSVC ni de SDK v1 ici). Point d'attention MSVC : `gap()` et `apiGaps` sont dans l'espace de noms anonyme, avant les classes, après `trace.hpp`.
- Aucun journal réel, Windows, Wine/Proton/Batocera, manette ou jeu.
- L'idée que les jeux appellent ces méthodes en boucle est une hypothèse de coût, non mesurée.

## 9. Ce que je ne code volontairement pas en 0.2.0 (et ce qui le débloquerait)

| Sujet | Pourquoi pas maintenant | Preuve qui le débloquerait |
|---|---|---|
| `GetBatteryState` réel | le contrat backend vient du snapshot SDL3 épinglé (pas de champ batterie) ; changer le pin exige une contre-revue | `api_gap name=device_battery_state` non nul dans des rapports de jeux |
| Seuil de `RegisterReadingCallback` | sémantique exacte du seuil non établie ; on risquerait de filtrer ou d'inventer des lectures | `v0_reading_callback_threshold` non nul + doc/probe du comportement natif |
| Historique par périphérique | l'historique global 512 suffit tant que les compteurs `retained_end`/`unknown_reference` ne montrent pas de pertes | compteurs adjacents élevés dans des rapports réels |
| Held hors XInput, Adaptive élargi | décisions d'appropriation ou de vibration ; ma règle est d'observer avant de décider | refus d'ambiguïté ≈ 0 sur N sessions (N à fixer par Sébastien) + recette de ressenti séparée |
| HID / Steam Input | recherche ; risques d'interférence, de dépendance à Steam et de licence | prototype isolé et opt-in, décidé à part |
| UI du Test Center | Win32, non testable ici | — |

## 10. Questions pour ta contre-revue

1. Le découpage en 26 catégories te convient-il, ou veux-tu détailler `reading_non_gamepad_state` (clavier / souris / autres) ?
2. Faut-il compter aussi les accès v1 séparément de v0 pour les lectures non manette (aujourd'hui fusionnés par la délégation v1 → v0) ?
3. `format=rc5` désignant le schéma : les lignes `api_gap` et `correlation rejections` justifient-elles un nouvel identifiant de schéma, ou une extension compatible suffit-elle (les anciens analyseurs ignorant les lignes inconnues) ?
4. `platform=batocera` : à ajouter, ou Batocera reste-t-il décrit comme `wine`/`proton` + une note libre hors rapport ?
5. Seuil de décision pour passer de `Observe` à un usage d'`Adaptive` : quel N de sessions et quel taux maximal de refus d'ambiguïté ?
