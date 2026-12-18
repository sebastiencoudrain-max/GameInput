# Revue complète de la documentation — état au 18/12/2026 (main @ ae69be0, GameInput unifié 1.0.0)

Auteur : Claude, à la demande de Sébastien. Document de revue : aucun fichier existant n'a été modifié.

**Public de référence retenu pour cette revue :** un joueur sous Linux, frustré qu'un jeu Windows ignore sa manette. Il n'est ni développeur ni utilisateur avancé, ne connaît ni « DLL » ni « override », et ne veut pas ouvrir de terminal. Il arrive sur la page GitHub depuis un fil Reddit, ProtonDB ou un ami, souvent **sur téléphone ou sur Steam Deck**.

## 1. Méthode

- Inventaire automatique des **153 fichiers Markdown** suivis par git, hors `reviews/` : titre, langue dominante, nombre de mots, longueur moyenne des phrases, liens relatifs cassés, liens vers l'ancien dépôt `gameinput2xinput`, doublons exacts (empreinte SHA-1).
- **Lecture intégrale** des documents qu'un joueur rencontre : `README.md`, `docs/README.md`, `unified/README.md`, `unified/TEST_FR.md`, `unified/gameinput.ini`, `unified/RELEASE_NOTES_0.1.0.md`, `docs/installation/INSTALLATION_LINUX_FR.md`, début de `docs/installation/GUIDE_UTILISATEUR.md`, `docs/compatibility/COMMUNITY_COMPATIBILITY.md`, `COMMUNITY_REPORT_TEMPLATE.md`, `reports/README.md`, `.github/ISSUE_TEMPLATE/compatibility-report.yml`, `SECURITY.md`, `CONTRIBUTING.md`, `tools/guided_probe/GUIDED_PROBE_FR.md`. Lecture partielle des documents de développement et de recherche.
- **Inspection de ce que reçoit réellement un joueur :** page de la release `gameinput-unified-0.1.0` et contenu de l'archive x64 (téléchargée via l'API GitHub).
- **Confrontation au code** (`unified/backend_loader.hpp`, `gameinput_unified.cpp`, `trace.hpp`, `selection.hpp`) pour tout ce que la nouvelle documentation affirme : emplacement de l'INI, du journal et de `SDL3.dll`, valeurs par défaut, messages du journal, comportement si `SDL3.dll` manque ou n'est pas la bonne version.
- **Paramètres du dépôt** via l'API : Issues, Discussions, signalement privé de vulnérabilités.
- **Sources externes** sur l'état de GameInput dans Wine : listes de diffusion WineHQ.

## 1 bis. Mise à jour : publication de la 1.0.0 pendant la revue

La revue a commencé sur `4d8d83b` (0.1.1-rc.1). La release **`gameinput-unified-1.0.0` (stable, « Latest »)** a été publiée le 18/12/2026 à 07:30 UTC (`fb084ec`, `ae69be0`). La revue et les pages proposées ont été **réalignées sur la 1.0.0**. Ce que la 1.0.0 change pour la documentation :

- ✅ **Progrès réels** : `README.md` contient maintenant une section « Installation with Wine / Proton — important » avec la ligne `WINEDLLOVERRIDES="gameinput=n,b" %command%`, et un nouveau `unified/INSTALL.md`, copié dans l'archive, couvre Steam, Wine, Batocera/UMU, Windows, la vérification par le journal et le retour arrière. C'est une bonne base technique, reprise dans la proposition.
- ❌ Mais `INSTALL.md` reste en **anglais technique** (« native/builtin », « factory ran », « loader policy »), sans parcours par système ni dépannage par symptôme.
- L'archive passe à **29 fichiers** (dont `INSTALL.md`, `API_COVERAGE.md`, `STRESS_TESTS.txt`, `unified-log-report.exe`), toujours sans fichier de démarrage pour un joueur.
- `gameinput.ini` gagne `[Logging] MaxFileMiB=64` (16–1024) et `HeartbeatMs=5000` (1000–60000).
- Nouvelle ligne de journal `runtime_info … arch=x64|x86 wine=0|1 build=…` : un excellent indicateur pour un joueur (64/32 bits, sous Wine ou non).
- Nouvel outil hors ligne `unified-log-report.exe` pour produire un résumé partageable.
- **Validation matérielle** : la release le dit clairement, la 1.0.0 n'a pas encore été testée sur matériel. La seule acceptation physique reste celle de la 0.1.0 (logique RC5) sur RENNSPORT / Batocera 44.
- Le journal de la **0.1.0** affiche « GameInput unified 0.1.0-rc.5 » (chaîne codée en dur au tag `be22f52`, corrigée depuis par l'en-tête de version généré). À signaler aux testeurs, pour que les rapports ne soient pas mal étiquetés.

## 2. Synthèse

La documentation actuelle est **rigoureuse, honnête et précise**, mais **écrite par et pour des développeurs et des testeurs**. Pour le public visé, elle échoue sur l'essentiel : **elle ne dit pas clairement quoi télécharger, ni comment l'installer sur son système, avec la version recommandée.**

| Critère (point de vue du joueur) | État | Gravité |
|---|---|---|
| Comprendre en 30 s ce que fait le projet et si c'est pour moi | ❌ Page d'accueil technique, en anglais, sans phrase « problème → solution » | **Bloquant** |
| Savoir quoi télécharger | ❌ 5 versions proposées dès l'accueil ; l'ancienne XInput 1.5.0 est listée **en premier** ; la candidate est annoncée dans le titre | **Bloquant** |
| Instructions d'installation pas à pas **pour la version recommandée** | 🟡 Depuis la 1.0.0 : section Wine/Proton dans `README.md` et `unified/INSTALL.md` (anglais technique). Les guides par distribution ne concernent toujours que l'ancienne XInput **1.3.0** | Majeur |
| Installer sans terminal | ❌ Le seul guide pas à pas (1.3.0) repose sur des scripts Bash de 20 à 40 lignes | Majeur |
| Vérifier que ça marche | ❌ Jamais expliqué simplement. Le fichier journal, qui est le meilleur indicateur, n'est présenté que comme un outil de diagnostic | Majeur |
| Dépanner | ❌ Pas de page de dépannage par symptôme pour la version unifiée | Majeur |
| Désinstaller la version unifiée | ❌ Absent (la procédure existante vise la 1.3.0 : un seul fichier, script Bash) | Majeur |
| Remonter un résultat | ❌ **Formulaire inaccessible : les Issues sont désactivées sur le dépôt.** La seule alternative est un fork suivi d'une pull request | **Bloquant** |
| Signaler une faille de sécurité | ❌ Le signalement privé GitHub est désactivé et aucun autre canal n'est indiqué | Majeur (pour un projet qui distribue une DLL) |
| Honnêteté sur le périmètre validé | ✅ Excellente, mais noyée dans des paragraphes denses | — |
| Consignes de sécurité (jamais dans system32, sauvegarde, pas de contournement anti-triche) | ✅ Bonnes, à conserver | — |
| Protection de la vie privée dans les rapports | ✅ Bonne, à conserver | — |

## 3. Constats détaillés

### 3.1 Page d'accueil (`README.md`)

1. **Aucune phrase ne décrit le problème du joueur.** La première phrase utile est « The unified game-local DLL implements a partial GameInput v0/v1 compatibility layer… ». Un joueur ne reconnaît pas sa situation (« ma manette ne marche pas dans ce jeu sous Linux »).
2. **Le titre annonce la candidate** (« GameInput unified 0.1.1-rc.1 — maintenance candidate; stable 0.1.0 remains Latest ») : le premier numéro lu est celui à **ne pas** utiliser. Cause : `scripts/check-unified-docs.py` exige que l'en-tête de `README.md` porte la valeur de `unified/VERSION`, c'est-à-dire la version en cours de développement (voir §4, décision D3).
3. **Le tableau « Which build should I use? » propose 5 versions.** La première ligne est l'ancienne `GameInput2XInput stable 1.5.0` ; la recommandée est en 4ᵉ position ; une ligne renvoie à des « CI artifacts ».
4. Le tableau « Documentation » renvoie le joueur vers `unified/README.md` (2 528 mots, technique) et vers `TEST_FR.md` (protocole de recette pour testeur expert).
5. Anglais dominant, alors que le mainteneur et une grande partie de la communauté visée sont francophones. Le bilinguisme se fait par fragments (« / Quelle version choisir ? »), ce qui alourdit la lecture dans les deux langues.

### 3.2 Guide du runtime (`unified/README.md`)

1. **Excellent document de référence technique, inutilisable par un joueur.** Vocabulaire : lease, owner thread, epoch, correlation, fail-closed barrier, quiet-current, admitted invocation… Phrases de 16 mots en moyenne, mais très denses (jusqu'à 60 mots).
2. **L'installation tient en 3 phrases** et suppose connus : l'architecture de l'EXE, l'emplacement du « game EXE », la notion d'override Wine/Proton.
3. **Aucune explication de `Mode=Hybrid`** pour un non-spécialiste, alors que c'est le réglage livré.
4. La section « Long-session diagnostics » mentionne la conservation de tous les journaux, sans conséquence pratique pour l'utilisateur : 64 Mio par lancement, jamais supprimés.
5. Deux liens pointent vers des copies sur **l'ancien dépôt et l'ancienne branche** (`gameinput2xinput/blob/Gameinput/unified/research/HELD_RUMBLE.md` et `…/CHANGELOG.md`), alors que les fichiers existent localement dans `main`. Ils fonctionnent grâce à la redirection GitHub, mais renvoient vers une version figée.

### 3.3 Guides d'installation (`docs/installation/*`)

1. `INSTALLATION_LINUX_FR.md` (4 522 mots) et `LINUX_INSTALLATION.md` décrivent l'**ancienne XInput 1.3.0** : URL de téléchargement 1.3.0, **un seul fichier** à copier, INI `gameinput2xinput.ini` aux clés différentes (`MultiPad`, `Hotplug`…). Un joueur de la version unifiée qui les suit **oublie `SDL3.dll` et `gameinput.ini`**, et le mode Hybride livré échoue alors (constat confirmé dans le code : sans `SDL3.dll`, `Hybrid` ne démarre pas, et `Fallback` est ignoré en Hybride).
2. **Matière première de grande qualité, à réutiliser** : couverture de 7 systèmes, sources citées (FAQ Steam, docs Bazzite, wiki CachyOS, Nobara, ChimeraOS, Heroic, Batocera), règles de fusion des options de lancement, procédure Batocera (`autorun.cmd`, ligne `ENV=`), règles de sauvegarde. La refonte proposée reprend ces contenus.
3. Le parcours « débutant » impose un terminal, `bash`, des blocs de 20 à 40 lignes à coller et des invites `read -r -p`. Sur Steam Deck en mode bureau, c'est une barrière forte.
4. `GUIDE_UTILISATEUR.md` / `USER_GUIDE.md` : recommandent encore « 1.3.0 stable » et « 1.5.0-RC1 » (obsolètes depuis la 1.5.0 stable et l'unifiée 0.1.0).

### 3.4 Ce que le joueur reçoit (release et archive)

1. **Page de la release 0.1.0** : texte en anglais, technique. L'installation tient en une phrase et renvoie vers `unified/README.md`.
2. **L'archive contient 25 fichiers (0.1.0), puis 29 (1.0.0), dont 3 seulement sont à copier.** Fichiers de tests (`HYBRID_TESTS.txt`, `SELECTION_TESTS.txt`…), dumps `EXPORTS.txt` et `DEPENDENCIES.txt`, `README.md` (technique), `TEST_FR.md`. **Aucun « lisez-moi » de démarrage** (la 1.0.0 ajoute `INSTALL.md`, en anglais technique). Le joueur ne sait pas quoi copier.
3. Point positif vérifié : la DLL ne dépend que de `KERNEL32.dll` (et de `SDL3.dll` en chargement différé). **Aucun runtime Visual C++ à installer**, une information rassurante à donner.

### 3.5 Remontée de résultats et sécurité

1. **Les Issues sont désactivées** (`has_issues=false`). Pourtant `COMMUNITY_COMPATIBILITY.md`, le modèle de rapport et `CONTRIBUTING.md` renvoient vers le formulaire `compatibility-report.yml`. Le lien mène à une erreur. L'alternative « fork + pull request » est hors de portée du public visé.
2. **Signalement privé de vulnérabilités désactivé** (`private-vulnerability-reporting: false`). `SECURITY.md` dit « si activé… sinon contacter le mainteneur par un canal privé existant », mais n'en donne aucun.
3. Le formulaire et le modèle sont **bien conçus** (champs pertinents, rappel de confidentialité). Seul l'accès manque.

### 3.6 Documents obsolètes, doublons et incohérences

| Fichier(s) | Constat |
|---|---|
| `RELEASE_NOTES.md`, `RELEASE_NOTES_RC1.md` (racine) | Concernent « GameInput2XInput 1.5.0-dev / RC1 ». Trompeurs à la racine d'un dépôt dont le produit principal est l'unifiée |
| `VALIDATION.md` (racine) | Validation de la 1.5.0-RC1 XInput, liens vers l'ancien dépôt |
| `CONTRIBUTING.md` | Parle des « nine portable suites » ; il y en a **douze** depuis la 0.1.1-rc.1 |
| `backends/{sdl3,hid,steaminput}/docs/USER_GUIDE.md` et `GUIDE_UTILISATEUR.md` | **Copies identiques** intitulées « GameInput2XInput », mentionnant `GAMEINPUT2XINPUT_STEAM_RUMBLE`, ce qui est faux pour SDL3. Instantanés épinglés : ne pas modifier, mais **signaler** dans `backends/README.md` |
| `backends/xinput/{stable,release-1.6.0,dev-1.5.0}/` | 3 copies quasi complètes de la documentation XInput (instantanés épinglés, normal), qui apparaissent dans la recherche GitHub et brouillent les résultats |
| `docs/research/*`, `docs/development/HOTPLUG_*`, `docs/configuration/CONFIGURATION_ROADMAP.md` | Doublons exacts des instantanés ; contenus historiques 1.2/1.3 présentés au même niveau que la documentation courante |
| `unified/TEST_RC1_FR.md` à `TEST_RC3_FR.md` | Recettes historiques conservées volontairement, au même niveau que la documentation courante |
| Liens vers `sebastiencoudrain-max/gameinput2xinput` | 77 liens dans les documents actifs (132 en comptant `backends/`). Fonctionnent par redirection, fragiles à terme |
| Liens relatifs | **Aucun lien relatif cassé** dans les documents actifs (contrôle `check-monorepo-links.py` confirmé) ✅ |

### 3.7 Informations essentielles absentes partout

- **Pourquoi** le jeu ignore la manette : Wine a ajouté en août 2025 un `gameinput.dll` intégré qui n'est qu'un bouchon (`GameInputCreate` renvoie `E_NOTIMPL`). C'est aussi ce qui explique **pourquoi l'override `n,b` est nécessaire**.
- **Comment vérifier que la DLL est chargée** sans terminal : le fichier `gameinput-unified-<PID>-<tick>.log` est créé dans le dossier de la DLL dès le premier `GameInputCreate`, journal activé par défaut même sans INI (vérifié : `backend_loader.hpp` l. 49, `gameinput_unified.cpp` l. 983-986).
- **Lecture simple du journal** : `backend selected=`, `connect id=`, `SDL local load failed`, `backend selection failed`, `invalid Backend/Hybrid configuration` (messages vérifiés dans le code).
- **Conflit possible avec un `SDL3.dll` déjà fourni par le jeu.** Notre DLL exige SDL 3.4.22 chargé depuis son propre dossier, sinon `ERROR_REVISION_MISMATCH` ou `ERROR_BUSY` (vérifié l. 903-906 et `loadSdl`). Écraser le `SDL3.dll` du jeu peut casser le jeu. Solution : `Mode=XInput`, qui ne requiert pas SDL3. **Aucun document ne le mentionne.**
- **Commentaires INI sur la même ligne** : `GetPrivateProfileStringW` ne les retire pas, donc `Mode=XInput ; test` devient invalide et `GameInputCreate` échoue. Piège classique pour un utilisateur qui annote son fichier.
- **Croissance des journaux** : jusqu'à 64 Mio par lancement, jamais supprimés. Conséquence pratique à expliquer (Steam Deck à 64 Go…).
- **Ce qui n'est pas pris en charge**, en clair : volants, pédaliers, joysticks, clavier, souris.
- **Ce que fait vraiment le mode Hybride livré** : avec `Correlation=Observe` et `ManualOwnership=false`, seul l'inventaire du fournisseur primaire (XInput) est publié au jeu, et SDL3 ne fait qu'observer (`hybrid_backend.hpp` l. 35-37). Conséquences pratiques à expliquer : une manette invisible pour XInput ne sera visible qu'avec `Mode=SDL3`, et un doublon ne vient pas de SDL3 (plutôt de Steam Input). Ma première version de la page néophyte se trompait sur ce point ; la relecture indépendante l'a corrigée.
- **Anti-triche** : la consigne existe (« ne pas contourner »), mais pas la question du joueur (« puis-je être banni ? »).
- Les **variables `GAMEINPUT_BACKEND` / `GAMEINPUT_LOGGING`** permettent d'essayer un mode depuis Steam sans éditer de fichier. Très utile au dépannage, présenté seulement dans un paragraphe technique.

## 4. Points forts à préserver

- Honnêteté systématique : la CI n'est pas une recette, le périmètre validé est explicite, un test non effectué n'est pas un échec.
- Règles de sécurité : copie locale au jeu uniquement, jamais dans un dossier système, sauvegarde avant remplacement, pas de contournement d'anti-triche ou d'intégrité.
- Respect de la vie privée : pas de journaux bruts publics, pas de chemins personnels, de numéros de série ni d'identifiants.
- Sources primaires citées pour chaque distribution.
- Traçabilité : recettes historiques conservées, revues publiques.

## 5. Limites de cette revue

- Aucune vérification sur machine réelle : aucune installation sous Steam Deck, Bazzite, Batocera, Lutris, Heroic, Bottles ou Windows n'a pu être faite ici. Les noms de menus des lanceurs viennent de la documentation existante du dépôt (sources citées dans `INSTALLATION_LINUX_FR.md`). Les pages externes de Valve, Heroic, Lutris, Bazzite, CachyOS et Batocera **n'ont pas pu être relues** pendant cette session (accès refusé ou délai dépassé).
- L'état de GameInput dans Wine repose sur les commits du 22/08/2025 (Rémi Bernon, « gameinput: Introduce new DLL. ») et les fils MR8338/MR8733. Je n'ai pas vérifié les évolutions ultérieures, ni la version de Proton qui inclut ce module.
- Documents de recherche (`backends/hid/HID_RESEARCH.md`, audits 1.2/1.3) : survolés, non relus en détail. Ils ne concernent pas le public visé.
