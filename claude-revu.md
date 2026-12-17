# Revue de la documentation — proposition de modifications

Dépôt `sebastiencoudrain-max/gameinput2xinput`, revue du 17 décembre 2026. Proposition uniquement : **aucun fichier de documentation existant n'a été modifié.** Je ne suis pas juriste : les points de licence sont des signalements à faire valider.

## 1. Périmètre et méthode

- **Branches lues (12)** : `master`, `dev`, `dev-1.5.0`, `Gameinput` (HEAD `6ec4447`, RC3), `gameinput2hid`, `gameinput2sdl3`, `gameinput2steaminput`, `original`, `release/1.2.0`, `release/1.3.0`, `release/1.5.0`, `release/1.6.0` (clone superficiel, 1 commit par branche).
- **Vérifications automatiques, faites sur `Gameinput` uniquement** : taille des documents, liens relatifs Markdown (0 cassé sur 42 fichiers `.md`), cohérence des numéros de version, présence des licences.
- **Comparaisons entre branches** : `README.md`, `docs/BRANCHING.md`, `THIRD_PARTY_NOTICES.md`, en-têtes des guides, diff `master` ↔ `release/1.6.0` sur les `.md`.
- **Non fait** : relecture ligne à ligne des ~42 documents (Gameinput) et leurs variantes par branche ; liens relatifs sur les 11 autres branches ; liens externes (releases GitHub) ; exactitude technique de chaque guide (Linux/Batocera) ; docs de `backends/sdl3/docs` comparés un à un à `docs/`.

## 2. Constats

### 2.1 Cohérence des versions et de l'état des branches

| # | Constat | Où | Gravité |
|---|---|---|---|
| C1 | `docs/BRANCHING.md` dit « master … Currently 1.3.0 » alors que `master` est publié en **1.5.0** (README de master). Même ligne sur `Gameinput`, `dev-1.5.0`, `release/*`. | `master`, `Gameinput` | P1 |
| C2 | `BRANCHING.md` ne décrit ni la branche **`Gameinput`** ni (sur `master`) **`release/1.6.0`** ; seule `release/1.6.0` mentionne le 1.6.0. | `master`, `Gameinput` | P1 |
| C3 | `INTEGRATION.md` ligne 3 annonce encore **0.1.0-rc.2** alors que `unified/VERSION`, `README.md` et le DLL sont en **rc.3**. | `Gameinput` | P1 |
| C4 | README de `master` : titre « 1.5.0 — stable » mais paragraphe « Version 1.3.0 accepted … » juste dessous ; README de `dev-1.5.0` présente « 1.3.0 Stable ». | `master`, `dev-1.5.0` | P2 |
| C5 | READMEs de `gameinput2hid`, `gameinput2steaminput`, `dev` pointent vers « Stable 1.1.0 » : un utilisateur peut y télécharger un binaire obsolète en pensant que c'est « le stable ». | 3 branches | P2 |
| C6 | `CHANGELOG.md` ne contient **aucune entrée** pour le runtime unifié (0 occurrence de `unified`/`0.1.0`) ; l'historique de RC1→RC3 n'existe que dans `INTEGRATION.md` et `unified/README.md`. | `Gameinput` | P2 |

### 2.2 Licences et notices

| # | Constat | Gravité |
|---|---|---|
| L1 | `THIRD_PARTY_NOTICES.md` affirme « SDL2 and SDL3 are not included in the 1.1.0 XInput build » alors que le paquet unifié (workflow `unified-beta-runtime.yml`) livre **`SDL3.dll`** et copie ce même fichier dans l'archive. La notice est donc fausse pour ce paquet. Aucun fichier de licence SDL3 (zlib) n'est présent dans le dépôt ; `gameinput2sdl3` n'a pas de `THIRD_PARTY_NOTICES.md`. À ma connaissance la licence zlib n'impose pas la reproduction du texte pour un binaire, mais la bonne pratique, la cohérence et l'attente d'un paquet « prêt à distribuer » justifient de l'ajouter. À faire valider. | P1 |
| L2 | `gameinput2hid` embarque `controller_catalog/gamecontrollerdb.txt` avec sa `LICENSE` ; le notice racine de cette branche doit le citer (non vérifié ici). | P3 |
| L3 | Deux `LICENSE` identiques (GPL-3.0) à la racine et dans `backends/sdl3/` : correct, mais indiquer en tête de `backends/sdl3/README.md` que c'est une copie importée sans modification. | P3 |

### 2.3 Structure, doublons et lisibilité

| # | Constat | Gravité |
|---|---|---|
| S1 | Chaque branche porte une copie de `docs/GUIDE_UTILISATEUR.md` (FR) et `docs/USER_GUIDE.md` (EN) : **11 branches × 2 guides** plus des copies sous `backends/sdl3/docs/`. Risque de dérive FR/EN et entre branches. | P2 |
| S2 | `unified/TEST_RC1_FR.md`, `TEST_RC2_FR.md`, `TEST_RC3_FR.md` s'accumulent ; `TEST_RC3_FR.md` répète les sections A–D des précédentes (document cumulatif, 6 ko) : un testeur ne sait pas quel fichier suivre. | P2 |
| S3 | `unified/README.md` mêle comportement actuel et historique (« RC2 — targeted hardening », « RC3 callback lifecycle », « RC3 follow-up »). Les **limitations** (impulsion 250 ms sans ré-armement, callbacks sur le thread propriétaire, slot indisponible = incertitude) sont éparpillées. | P2 |
| S4 | Aucun **index** : `docs/` contient 19 fichiers dont 2 de plus de 20 ko (`INSTALLATION_LINUX_FR.md` 31 ko, `LINUX_INSTALLATION.md` 23 ko), sans table par public (utilisateur, testeur, développeur, relecteur). | P2 |
| S5 | `README.md` de `Gameinput` : une ligne de statut puis « the original XInput development documentation » complète (téléchargements 1.5.0 incluses) : on ne comprend pas immédiatement qu'on est sur une branche de **recette**, pas la version à installer. | P2 |
| S6 | Fichiers de dialogue de revue à la racine : `claude.ai` (nom qui ressemble à un domaine), `claude-response.md`, `claude-revu.md`. | P3 |
| S7 | Pas de `SECURITY.md` ni `CONTRIBUTING.md` (le projet distribue une DLL chargée par des jeux : un canal de signalement de vulnérabilité est utile). | P3 |

## 3. Modifications proposées

### M1 — Réécrire `docs/BRANCHING.md` (P1, C1/C2)

Remplacer le tableau par (à adapter, puis recopier sur `master`, `Gameinput` et les `release/*` actives) :

```md
| Branche | Rôle | Version / état | Production ? |
|---|---|---|---|
| master | Version stable approuvée | 1.5.0 | Oui |
| release/1.6.0 | Candidate 1.6.0 dérivée de 1.5.0 ; RC1 = pré-release, jamais « Latest » | 1.6.0-rc1 | Non |
| release/1.5.0 | RC1 1.5.0 figée + maintenance | 1.5.0 | Maintenance |
| release/1.3.0, release/1.2.0 | Maintenance historique | 1.3.0 / 1.2.0 | Non |
| dev-1.5.0 | Développement 1.5 (API/ABI) | actif | Non |
| Gameinput | Laboratoire du runtime multi-backend (XInput/SDL3/Hybrid) | 0.1.0-rc.3 | Non — recette physique en cours |
| gameinput2sdl3, gameinput2hid, gameinput2steaminput | Branches expérimentales indépendantes | archivées/expérimentales | Non |
| dev, original | Historique préservé | — | Non |
```

Ajouter une ligne « Dernière mise à jour : `<date>` — à relire à chaque changement de version ».

### M2 — Contrôle automatique de cohérence des versions (P1, C1/C3/C4)

Ajouter dans `unified-portable.yml` un job (exemple, à tester) qui échoue si une doc cite une autre version RC que `unified/VERSION` :

```bash
v=$(cat unified/VERSION)                       # ex. 0.1.0-rc.3
bad=$(grep -rnoE '0\.1\.0-rc\.[0-9]+' README.md INTEGRATION.md unified/README.md UPSTREAM_SOURCES.json \
      | grep -v "$v" | grep -v 'RC[0-9] \|Historique\|## 0.1.0-rc' || true)
[ -z "$bad" ] || { echo "$bad"; exit 1; }
```

Les titres historiques (`## 0.1.0-rc.2 — reviewed hardening`) doivent rester autorisés : isoler l'en-tête d'état (lignes 1–5) plutôt que tout le fichier. Corriger immédiatement `INTEGRATION.md` ligne 3 : « 0.1.0-rc.2 » → « 0.1.0-rc.3 ».

### M3 — Notices tierces (P1, L1)

Ajouter à `THIRD_PARTY_NOTICES.md` (sur `Gameinput`, et copié dans l'archive) une section :

```md
## SDL3 (inclus dans le runtime unifié)
- Fichier distribué : SDL3.dll, version 3.4.22 (voir UPSTREAM_SOURCES.json pour la révision exacte).
- Licence : zlib. Texte complet : third_party/SDL3_LICENSE.txt (à ajouter).
- Source : https://github.com/libsdl-org/SDL
- Modifications : aucune (binaire construit depuis la source épinglée).
```

Remplacer la phrase « SDL2 and SDL3 are not included in the 1.1.0 XInput build » par une formulation limitée à la version 1.1.0, ajouter `third_party/SDL3_LICENSE.txt` et copier ce fichier dans l'archive (`Copy-Item … package`). Vérifier le texte de licence dans la source SDL épinglée plutôt que de le recopier de mémoire.

### M4 — Bandeaux d'état sur chaque README de branche (P2, C4/C5/S5)

Premier bloc de chaque README, avant tout autre contenu :

```md
> **Branche : `<nom>` — rôle : `<expérimentale | recette | stable | maintenance | archive>`**
> Version stable à utiliser : **1.5.0** → <lien releases/latest>
> Cette branche n'est pas destinée à un usage courant. Dernière mise à jour : <date>.
```

Pour `Gameinput`, ajouter un tableau « Quel fichier lire ? » : installer → `unified/README.md` ; tester → `unified/TEST_FR.md` ; relire le code → `claude-revu.md`, `claude-response.md`. Remplacer les mentions « Stable 1.1.0 » des branches `gameinput2hid`, `gameinput2steaminput`, `dev` par un lien vers `releases/latest`. Corriger README de `master` (titre 1.5.0 vs paragraphe 1.3.0) en datant explicitement l'acceptation 1.3.0 comme historique.

### M5 — Un seul document de recette vivant (P2, S2)

Créer `unified/TEST_FR.md` avec : 0) règles communes (sauvegarde, une manette à la fois, logs à fournir) ; A) non-régression ; B) observation ; C) routage adaptatif ; D) vibrations ; E) callbacks ; F) fraîcheur temporelle ; puis un tableau « Ce qui change par RC » (RC1, RC2, RC3) avec les sections à rejouer. Déplacer `TEST_RC1_FR.md` et `TEST_RC2_FR.md` vers `unified/archive/`. Ajouter à chaque section un champ « Résultat réel : ☐ OK ☐ KO — note ». Ajouts proposés (voir `claude-response.md` R6) : `Unregister` depuis un autre thread pendant un callback long ; bouton tenu > 500 ms pendant un retrait d'une autre manette.

### M6 — `unified/README.md` : comportement actuel d'abord, historique ensuite (P2, S3)

Plan proposé : 1) Installation ; 2) Configuration (modes, priorités, `[Rumble] PulseMs`, corrélation) ; 3) Comportement actuel (une page) ; 4) **Limitations connues** (liste unique ci-dessous) ; 5) Diagnostics ; 6) Historique RC1→RC3 (court, avec renvoi vers `CHANGELOG.md`).

Limitations à inscrire explicitement (elles sont aujourd'hui seulement dans les revues) :
- Vibration : impulsion de 250 ms par défaut, sans ré-armement ; un jeu qui règle une vibration constante une seule fois la voit coupée (essai : `PulseMs=1000`).
- Callbacks : exécutés sur le thread propriétaire ; un callback lent retarde la lecture et l'arrêt moteur ; `Unregister` depuis un callback toujours refusé (utiliser `Stop`) ; libérer le contexte avant `Unregister` réussi est une faute de l'application.
- Un slot XInput durablement en erreur est une **incertitude**, pas un retrait : aucune sortie de départ n'est fabriquée.
- RENNSPORT valide un périmètre monojoueur ; pas de preuve multijoueur simultané.

### M7 — `CHANGELOG.md` : section unifiée (P2, C6)

Ajouter en tête :

```md
## Gameinput unified (branche Gameinput)
- 0.1.0-rc.3 — callbacks : Stop ≠ Unregister, timeout v0 respecté, attente complète v1, rejet des désinscriptions réentrantes ; fraîcheur temporelle (Observation) ; arrêts moteur prioritaires.
- 0.1.0-rc.2 — lectures partielles isolées, sondage des slots vides ralenti (100 ms), `[Rumble] PulseMs`, booléens INI.
- 0.1.0-rc.1 — corrélation (Off/Observe/Adaptive), propriétaires, simulation de qualification.
```

### M8 — Index de la documentation (P2, S4)

Créer `docs/README.md` avec un tableau par public :

| Public | Documents |
|---|---|
| Je veux installer | `GUIDE_UTILISATEUR.md` / `USER_GUIDE.md`, `INSTALLATION_LINUX_FR.md` / `LINUX_INSTALLATION.md` |
| Je teste / je diagnostique | `GAMEINPUT_TEST.md`, `GAMEINPUT_TEST_CENTER.md`, `COMPATIBILITY.md`, `unified/TEST_FR.md` |
| Je développe | `DEVELOPMENT.md`, `GAMEINPUT_V1.md`, `MULTIDEVICE_ARCHITECTURE.md`, `HOTPLUG_*`, `INPUT_LATENCY.md` |
| Je relis le projet | `AUDIT_*`, `PRE_RC_REVIEW.md`, `docs/reviews/` |
| Historique | `ROADMAP.md`, `VALIDATION.md`, `RELEASE_NOTES*.md` |

### M9 — Anti-dérive FR/EN et entre branches (P2, S1)

Désigner **une** source de vérité (FR ou EN) par guide, ajouter en tête de l'autre « Traduction de `<fichier>` @ `<commit>` », et un contrôle CI simple : même nombre de titres `##` dans les deux versions. Pour les branches expérimentales ou archivées, remplacer les copies de guides par un renvoi vers `master` (réduit la maintenance de 11 copies). Décision à prendre par vous : conserver des guides propres à chaque branche a un sens seulement si leurs binaires diffèrent.

### M10 — Rangement des revues (P3, S6)

Déplacer `claude.ai` → `docs/reviews/QUESTIONS_RC2.md`, `claude-response.md` → `docs/reviews/REPONSES_RC2_RC3.md`, `claude-revu.md` → `docs/reviews/REVUE_DOCUMENTATION.md`, avec un `docs/reviews/README.md` (date, commit relu, auteur de la revue). Je ne le fais pas moi-même : ces noms sont ceux que vous utilisez avec ChatGPT.

### M11 — Sécurité et contribution (P3, S7)

`SECURITY.md` court : DLL chargée dans le processus du jeu ; signaler les anomalies par issue privée ; versions prises en charge = stable courante. `CONTRIBUTING.md` : une branche = un rôle, tests portables à exécuter (`unified-portable.yml`), règle « aucune promotion sans recette réelle ».

## 4. Ordre de mise en œuvre conseillé

1. **Maintenant (30 min)** : corriger `INTEGRATION.md` (rc.3), `BRANCHING.md` (M1), README `master` (M4 partiel).
2. **Avant la prochaine publication** : notices SDL3 (M3), check de version en CI (M2), `CHANGELOG` (M7).
3. **Pendant la recette RC3** : `unified/TEST_FR.md` (M5) et limitations (M6).
4. **Ensuite** : index (M8), anti-dérive (M9), rangement (M10), sécurité (M11).

## 5. Ce que je n'ai pas vérifié

L'exactitude des procédures Batocera/Linux, les liens vers les releases GitHub (existence des tags `v1.5.0-rc1`, `v1.6.0-rc1`, `sdl3-poc-0.7.0`), et la conformité juridique des notices. Je peux compléter par une relecture ciblée d'un guide ou un test de tous les liens externes si vous me le demandez.
