# Proposition de refonte complète de la documentation

**Statut :** proposition de Claude (18/12/2026), à décider par Sébastien. Elle est alignée sur **GameInput unifié 1.0.0** (`ae69be0`), publiée pendant la rédaction. **Aucun fichier existant n'est modifié** par cette proposition. Tout est dans `reviews/proposals/docs-refonte/`.

| Fichier | Contenu |
|---|---|
| [AUDIT.md](AUDIT.md) | Revue complète de la documentation actuelle : méthode, constats, gravité, points forts |
| **Ce fichier** | Principes, arborescence cible, correspondance ancien → nouveau, décisions, plan de migration |
| [site/](site/README.md) | **Les nouvelles pages rédigées**, rangées comme elles le seraient dans le dépôt (`site/README.md` → `README.md`, `site/docs/…` → `docs/…`) |
| [site/paquet/LISEZ-MOI.txt](site/paquet/LISEZ-MOI.txt) | Fichier de démarrage proposé pour l'archive de release |

## 1. Diagnostic en une phrase

La documentation actuelle est rigoureuse et honnête, mais écrite pour des développeurs. **Un joueur ne trouve ni quoi télécharger, ni comment l'installer sur son système avec la version recommandée, ni comment vérifier que ça marche, ni où signaler son résultat** (les Issues sont désactivées). Détails : [AUDIT.md](AUDIT.md).

## 2. Principes de la refonte

1. **Deux mondes séparés.** Le joueur ne doit jamais tomber par erreur dans la documentation technique, et le développeur ne perd rien : `unified/README.md`, `unified/INSTALL.md`, `TEST_FR.md`, `INTEGRATION.md`, les recherches et les revues sont **conservés intégralement**, simplement déplacés dans une section « technique ».
2. **Un seul chemin recommandé.** Une version (unifiée 1.0.0, la 0.1.0 restant proposée comme repli), un bouton de téléchargement par architecture, un guide par système. Les autres versions sont repliées en bas de l'accueil.
3. **Aucun terminal dans le parcours principal.** Tout se fait avec le gestionnaire de fichiers et les menus de Steam, Batocera ou du lanceur. Le terminal est réservé à des encadrés « avancé » repliés.
4. **Vérification sans outil :** « un fichier `gameinput-unified-….log` apparaît dans le dossier du jeu » est le signal universel que **le jeu a chargé notre DLL** (vérifié dans le code). Ce n'est pas une preuve que la manette fonctionne, et les pages le disent.
5. **Dépannage par symptôme**, pas par composant. Chaque symptôme indique la ligne du journal à chercher, ce qu'elle signifie et quoi faire.
6. **Honnêteté conservée, mais lisible.** Le périmètre validé (RENNSPORT / Batocera 44 / Proton) est dit en une phrase, en haut, sans jargon. « Non testé » est affiché sur chaque guide concerné.
7. **Français d'abord, anglais ensuite.** Pages en français complet. Une traduction anglaise intégrale (`docs/en/`) est faite **une fois le français validé**, pour ne pas maintenir deux versions pendant la relecture. En attendant, un résumé anglais replié figure sur l'accueil.
8. **Phrases courtes, un verbe d'action par étape**, tableaux pour les choix, aucun sigle sans explication ([lexique](site/docs/GLOSSAIRE.md)).
9. **Les numéros de version n'apparaissent qu'à deux endroits** (accueil et page de téléchargement de l'installation), pour limiter la maintenance à chaque release.

## 3. Parcours visés

```mermaid
flowchart TD
    A["Joueur : « ma manette ne marche pas<br/>dans ce jeu sous Linux »"] --> B["README.md<br/>problème → solution → télécharger"]
    B --> C{"Comprendre d'abord ?"}
    C -->|oui| D["COMMENT_CA_MARCHE.md"]
    C -->|non| E["installer/README.md<br/>choisir son système"]
    D --> E
    E --> F["PREPARER.md<br/>x64/x86, dossier, sauvegarde, copie"]
    F --> G["STEAM_LINUX / BATOCERA /<br/>AUTRES_LANCEURS / WINDOWS"]
    G --> H{"Fichier .log apparu<br/>et manette OK ?"}
    H -->|oui| I["SIGNALER_UN_RESULTAT.md"]
    H -->|non| J["DEPANNAGE.md"]
    J --> I
    J --> K["DESINSTALLER.md"]
```

## 4. Arborescence cible

```text
README.md                        ← NOUVEAU (site/README.md) : accueil joueur, FR + résumé EN
docs/
├── README.md                    ← NOUVEAU : index par public (jouer / aider / technique)
├── COMMENT_CA_MARCHE.md         ← NOUVEAU : explication pour néophytes, schémas
├── installer/
│   ├── README.md                ← NOUVEAU : choisir son système, quelle version
│   ├── PREPARER.md              ← NOUVEAU : commun à tous (x64/x86, dossier, sauvegarde, copie)
│   ├── STEAM_LINUX.md           ← NOUVEAU : SteamOS/Deck, Bazzite, CachyOS, Nobara, ChimeraOS, Mint/Ubuntu…
│   ├── BATOCERA.md              ← NOUVEAU (reprend la procédure validée sur RENNSPORT)
│   ├── AUTRES_LANCEURS.md       ← NOUVEAU : Heroic, Lutris, Bottles, Wine
│   ├── WINDOWS.md               ← NOUVEAU
│   └── DESINSTALLER.md          ← NOUVEAU
├── REGLAGES.md                  ← NOUVEAU : gameinput.ini pour joueurs (3 réglages utiles)
├── DEPANNAGE.md                 ← NOUVEAU : par symptôme, lecture simple du journal
├── FAQ.md                       ← NOUVEAU
├── GLOSSAIRE.md                 ← NOUVEAU
├── SIGNALER_UN_RESULTAT.md      ← NOUVEAU (remplace COMMUNITY_COMPATIBILITY.md pour le public)
├── tests/                       ← testeurs avancés
│   ├── RECETTE.md               ← DÉPLACÉ : unified/TEST_FR.md (inchangé)
│   └── SONDE_GUIDEE.md          ← DÉPLACÉ : tools/guided_probe/GUIDED_PROBE_FR.md (ou lien)
├── reference/                   ← développeurs
│   ├── RUNTIME.md               ← DÉPLACÉ : unified/README.md (contenu technique inchangé)
│   ├── CONFIGURATION.md         ← EXTRAIT de unified/README.md (sections Configuration, Held, Correlation, Manual)
│   └── JOURNAUX.md              ← EXTRAIT de unified/README.md (Diagnostics, Long-session diagnostics)
├── compatibility/               ← conservé : registre historique XInput, outils CLI/Test Center
├── development/                 ← conservé
├── en/                          ← À FAIRE : traduction intégrale après validation du français
└── archives/                    ← historique, avec un README expliquant que ce n'est plus à jour
    ├── README.md
    ├── installation-xinput-1.3/ ← DÉPLACÉ : docs/installation/* (guides 1.3.0)
    ├── recettes-unifie/         ← DÉPLACÉ : unified/TEST_RC1..3_FR.md
    ├── xinput-1.5/              ← DÉPLACÉ : RELEASE_NOTES.md, RELEASE_NOTES_RC1.md, VALIDATION.md (racine)
    └── research/                ← DÉPLACÉ : docs/research/*, docs/configuration/*
unified/README.md                ← COURT : « Code du runtime ; documentation → docs/ » (+ en-tête de version pour la CI)
```

`backends/`, `reviews/`, `tools/`, `tests/` : inchangés. Seul `backends/README.md` gagne un avertissement : « les guides des sous-dossiers sont des instantanés historiques ; certains (sdl3/hid/steaminput `docs/USER_GUIDE.md`) sont des copies du guide XInput et ne décrivent pas leur moteur ».

## 5. Correspondance ancien → nouveau

| Document actuel | Devenir | Justification |
|---|---|---|
| `README.md` | **Réécrit** (site/README.md) | Accueil centré sur le joueur ; les infos dépôt passent dans un bloc replié |
| `docs/README.md` | **Réécrit** | Index par public |
| `unified/README.md` | **Déplacé** → `docs/reference/RUNTIME.md` (+ extraits CONFIGURATION/JOURNAUX) ; remplacé par une page courte | Contenu technique précieux, conservé tel quel |
| `unified/INSTALL.md` (1.0.0) | **Conservé** dans l'archive comme guide anglais court ; son contenu est repris et détaillé dans `docs/installer/*` ; à terme, guide anglais aligné sur `docs/en/installer/` | Déjà copié dans le paquet par le workflow |
| `unified/TEST_FR.md` | **Déplacé** → `docs/tests/RECETTE.md`, contenu inchangé | Protocole expert ; les liens existants sont mis à jour |
| `unified/TEST_RC1..3_FR.md` | **Archivés** | Historique |
| `unified/RELEASE_NOTES_*.md` | Conservés | Utilisés par le paquet (workflow) |
| `docs/installation/*` (4 guides 1.3.0) | **Archivés**, avec un bandeau « ancienne version » | Remplacés par `docs/installer/*` ; leur contenu de qualité a été repris |
| `docs/compatibility/COMMUNITY_COMPATIBILITY.md` | Partie publique → `SIGNALER_UN_RESULTAT.md` ; partie « flux mainteneur » conservée en l'état | Séparer le public du processus interne |
| `docs/compatibility/COMMUNITY_REPORT_TEMPLATE.md` | Conservé (alternative PR) | — |
| `docs/compatibility/COMPATIBILITY.md`, `GAMEINPUT_TEST*.md`, `RC1_TEST_CHECKLIST_FR.md` | Conservés / archivés (RC1) | XInput historique |
| `docs/research/*`, `docs/configuration/*`, `docs/development/HOTPLUG_*` | Archivés ou conservés sous `development/` | Doublons exacts des instantanés |
| `RELEASE_NOTES.md`, `RELEASE_NOTES_RC1.md`, `VALIDATION.md` (racine) | **Archivés** | Concernent XInput 1.5.0-dev/RC1 |
| `CONTRIBUTING.md` | **Corrigé** (« douze suites », lien vers SIGNALER_UN_RESULTAT) | Obsolète |
| `SECURITY.md` | **Corrigé** selon décision D2 | Aucun canal privé fonctionnel |
| `tools/guided_probe*/…` | Conservés ; lien depuis `docs/tests/` | — |

## 6. Décisions à prendre par Sébastien

| # | Décision | Ma recommandation | Pourquoi |
|---|---|---|---|
| **D1** | **Ouvrir un canal de retours accessible aux joueurs** | Activer les **Issues** (le formulaire `compatibility-report.yml` existe déjà) ; éventuellement les **Discussions** pour l'entraide | Sans cela, `SIGNALER_UN_RESULTAT.md` (et le dépôt actuel) renvoient vers une page d'erreur |
| **D2** | Canal de sécurité | Activer le **signalement privé de vulnérabilités** (onglet Security) | Projet qui distribue une DLL chargée dans des jeux |
| **D3** | En-tête de version de `README.md` | Modifier `check-unified-docs.py` : l'accueil affiche la **version recommandée** (stable), la version en développement reste exigée dans `docs/reference/RUNTIME.md` et `docs/tests/RECETTE.md`. Par exemple, une clé `recommendedVersion` dans `UPSTREAM_SOURCES.json` | Aujourd'hui la CI oblige l'accueil à afficher la candidate en premier |
| **D4** | Langue | **Français d'abord**, anglais intégral ensuite dans `docs/en/` | Mainteneur et communauté francophones ; traduire une version validée coûte moins cher |
| **D5** | Recommandation par défaut | **Unifiée 1.0.0** pour tous (c'est la release « Latest » choisie par Sébastien), la **0.1.0** comme repli validé, XInput 1.5.0 comme dernier recours | Évite le choix entre 5 versions, tout en restant honnête : la 1.0.0 n'a pas encore de validation matérielle. **À confirmer** : si Sébastien préfère recommander la 0.1.0 jusqu'à un premier test matériel de la 1.0.0, il suffit de changer les liens de l'accueil et de `PREPARER.md` |
| **D6** | **Paquet de release** (changement de workflow, pas de code runtime) | Ajouter `LISEZ-MOI.txt` à la racine de l'archive ; ranger les 3 fichiers à copier dans un dossier `A-COPIER-DANS-LE-DOSSIER-DU-JEU/` et le reste dans `documentation/`, `outils/` (`unified-log-report.exe`) et `verification/` | Aujourd'hui 29 fichiers à plat, sans indication pour un joueur. Attention : à faire sur une **future** release seulement, sans republier la 1.0.0 ni la 0.1.0. Vérifier aussi `verify-unified-release.py`, qui contrôle le contenu du paquet |
| **D7** | Texte des pages de release | Remplacer le paragraphe d'installation par 3 lignes et un lien vers `docs/installer/` | Première page vue par beaucoup de joueurs |
| **D8** | Captures d'écran | Ajouter des captures (Steam : options de lancement ; Batocera : `autorun.cmd` ; Heroic/Lutris) dans `docs/images/`, prises par Sébastien ou des testeurs | Je ne peux pas en produire de fidèles ici ; c'est le meilleur gain de compréhension restant |
| **D9** | Liens vers l'ancien dépôt | Remplacer les 77 liens `gameinput2xinput` des documents actifs par `GameInput` | Redirection GitHub fragile ; ne pas toucher aux instantanés ni aux revues |

## 7. Points à valider sur le terrain avant publication

Ces points viennent de la documentation existante ou de connaissances générales. Je n'ai **pas pu** les vérifier ici, et les pages externes n'étaient pas accessibles pendant la session :

1. **Batocera** : nom du partage `\\BATOCERA\share`, touche **F1** (gestionnaire de fichiers), format des lignes `DIR=` / `CMD=` / `ENV=` d'`autorun.cmd`, comportement avec un éditeur Windows (fins de ligne CRLF), cas `.wsquashfs` et absence d'`autorun.cmd`, emplacement des journaux `system/logs/es_launch_*.log`. Sébastien peut le vérifier directement sur sa borne.
2. **Steam Deck** : libellés français exacts (« Passer au bureau », « Retour au mode jeu »).
3. **Heroic / Lutris / Bottles** : chemins de menus (ils changent selon les versions) ; existence de l'écran « DLL Overrides » dans Bottles.
4. **Override nécessaire ou non** selon la version de Proton : Wine contient un `gameinput.dll` intégré (bouchon) depuis le 22/08/2025. Sur les Proton plus anciens, l'override est peut-être inutile, mais il reste sans danger.
5. **Windows** : un jeu donné charge-t-il le `gameinput.dll` de son dossier ou celui de Windows ? Cela dépend de la façon dont il charge GameInput. La page Windows le dit et s'appuie sur la présence du journal.
6. **Steam Input** : interaction réelle avec les modes XInput / SDL3 / Hybride (doublons, absence de manette).

## 8. Plan de migration proposé (après accord)

Chaque étape est un commit séparé, relu, avec CI verte :

1. **Décisions D1 à D3** (paramètres du dépôt et `check-unified-docs.py`), sans changement de documentation.
2. **Ajout des nouvelles pages** `docs/…` (copie de `site/docs/`), sans rien supprimer. `check-monorepo-links.py` doit passer, ce qui implique de créer en même temps les pages déplacées.
3. **Déplacements** (`git mv`, pour garder l'historique) : `unified/README.md` → `docs/reference/RUNTIME.md`, `unified/TEST_FR.md` → `docs/tests/RECETTE.md`, archives. Mise à jour des liens entrants, y compris dans les workflows qui copient `unified/README.md` et `unified/TEST_FR.md` dans le paquet (`unified-beta-runtime.yml`, étape *Copy-Item*), dans `CURRENT_DOCS` de `check-unified-docs.py` et dans les textes de release.
4. **Nouvel accueil** `README.md`.
5. **Traduction anglaise** `docs/en/` (même structure).
6. **Paquet (D6)** à la prochaine release : `LISEZ-MOI.txt` et rangement de l'archive.
7. **Captures d'écran (D8)** au fil des retours.

Contrôle qualité de chaque page avant fusion :

- [ ] relue par une personne **non développeuse**, qui a réussi l'installation en la suivant ;
- [ ] tous les liens fonctionnent (`check-monorepo-links.py`, plus les ancres) ;
- [ ] chaque affirmation technique est vérifiée dans le code ou sur une source citée ;
- [ ] « non testé » est indiqué partout où c'est le cas ;
- [ ] aucune instruction ne demande d'écrire dans un dossier système, de désactiver une protection ou de contourner un anti-triche.

## 9. Ce que la proposition ne fait pas

- Elle ne modifie aucun code, workflow, paquet, tag ou release, ni aucun document existant.
- Elle n'affirme aucune compatibilité nouvelle : le seul résultat cité reste RENNSPORT / Batocera 44 / Proton (RC5, logique identique à la 0.1.0).
- Les pages `docs/tests/RECETTE.md`, `docs/reference/*`, `docs/archives/README.md` et `docs/en/` vers lesquelles pointe l'index proposé correspondent à des **déplacements de documents existants**, ou à des tâches futures pour `en/`. Elles ne sont donc pas rédigées dans `site/`.
