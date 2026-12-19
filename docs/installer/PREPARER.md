# Préparer l'installation (tous systèmes)

🇬🇧 [English version](../en/install/PREPARE.md)

Cette page est **commune à tous les systèmes**. Elle prend environ 5 minutes. Ne sautez pas l'étape 4 (sauvegarde) : c'est elle qui vous permet de revenir en arrière sans souci.

**Sommaire :** [1. Votre jeu est-il concerné ?](#concerne) · [2. 64 ou 32 bits ?](#architecture) · [3. Télécharger](#telecharger) · [4. Trouver le dossier du jeu et sauvegarder](#dossier) · [5. Copier les 3 fichiers](#copier)

---

> **Sur Steam Deck**, passez d'abord en **mode bureau** : voir [Steam Deck et SteamOS](STEAM_LINUX.md#steam-deck-et-steamos).

<a id="concerne"></a>
## 1. Votre jeu est-il concerné ?

Avant d'installer quoi que ce soit, lancez le jeu **sans rien modifier** et testez votre manette **en jeu** (pas seulement dans les menus).

- ✅ **La manette fonctionne déjà ?** Arrêtez-vous ici : vous n'avez pas besoin de notre fichier.
- ❓ **Le jeu démarre mais ignore totalement la manette**, alors qu'elle marche dans d'autres jeux ? GameInput est une cause possible, à vérifier : continuez si votre jeu utilise cette interface.
- ❌ **Le jeu ne démarre pas du tout ?** Notre fichier ne règle en général pas ce genre de problème. Vérifiez d'abord sur [ProtonDB](https://www.protondb.com/) ce que disent les autres joueurs.

> **Jeu en ligne avec anti-triche ?** Lisez d'abord la [question de la FAQ sur l'anti-triche](../FAQ.md#anti-triche).

<a id="architecture"></a>
## 2. Votre jeu est-il en 64 bits ou en 32 bits ?

Il existe deux versions de notre fichier : **x64** (64 bits) et **x86** (32 bits). Il faut prendre **celle du jeu**, pas celle de votre ordinateur.

**Dans la grande majorité des cas, c'est x64** : presque tous les jeux récents sont en 64 bits.

Indices rapides, en regardant le dossier du jeu :

| Ce que vous voyez | Version à prendre |
|---|---|
| Un dossier `Win64`, `x64` ou `Binaries/Win64` | **x64** |
| Un dossier `Win32` ou `x86` | **x86** |
| Rien de tout ça | Vérifiez l'architecture de l'exécutable (méthode ci-dessous). |

<details>
<summary>Méthode sûre (facultative, pour les curieux)</summary>

- **Sous Linux**, dans un terminal : `file "/chemin/vers/le/jeu.exe"`. Si la réponse contient `PE32+` et `x86-64`, c'est **x64**. Si elle contient `PE32` et `Intel 80386`, c'est **x86**.
- **Sous Windows**, jeu lancé : ouvrez le Gestionnaire des tâches (Ctrl+Maj+Échap), onglet Détails, et affichez la colonne Architecture ou Plateforme si elle est disponible. Vérifiez le processus du vrai jeu, pas du lanceur.

</details>

<a id="telecharger"></a>
## 3. Télécharger

Téléchargez **un seul** fichier, selon l'étape 2 :

- 64 bits : **[gameinput-unified-1.0.0-x64.zip](https://github.com/sebastiencoudrain-max/GameInput/releases/download/gameinput-unified-1.0.0/gameinput-unified-1.0.0-x64.zip)**
- 32 bits : **[gameinput-unified-1.0.0-x86.zip](https://github.com/sebastiencoudrain-max/GameInput/releases/download/gameinput-unified-1.0.0/gameinput-unified-1.0.0-x86.zip)**

(Page complète de la version : [GameInput unifié 1.0.0](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/gameinput-unified-1.0.0).)

**Décompressez** l'archive **dans un nouveau dossier** : l'archive n'a pas de dossier interne, et « Extraire ici » répandrait une trentaine de fichiers dans vos Téléchargements.

- **Steam Deck, KDE (Dolphin)** : clic droit sur le fichier → **Extraire → Extraire l'archive ici, détecter le sous-dossier automatiquement**.
- **GNOME, Cinnamon** : clic droit → **Extraire vers…**, puis choisissez ou créez un dossier.
- **Windows** : clic droit → **Extraire tout…**.

Vous obtenez une trentaine de fichiers. **Seuls 3 vous intéressent :**

- `gameinput.dll`
- `SDL3.dll`
- `gameinput.ini`

(Candidates 1.6 et suivantes : aussi `gamecontrollerdb.txt`.)

Les autres (licences, notes de version, résultats des tests automatiques, guide `INSTALL.md` en anglais, outil `unified-log-report.exe`) sont là pour information. Gardez-les dans le dossier téléchargé, **ne les copiez pas dans le jeu**.

<details>
<summary>Vérifier que le téléchargement est intact (facultatif)</summary>

La **page de la version** fournit un fichier `SHA256SUMS.txt`, qui contient l'« empreinte » de chaque archive (une sorte de code de contrôle). Une empreinte identique confirme que le fichier correspond au fichier de référence publié ; elle ne remplace pas une signature de provenance.

⚠️ L'archive contient elle aussi un fichier `SHA256SUMS.txt`, qui concerne les fichiers **à l'intérieur** de l'archive. Pour vérifier l'archive elle-même, utilisez celui de la **page de la version**.

- **Linux** (terminal, dans le dossier du téléchargement) : `sha256sum gameinput-unified-1.0.0-x64.zip`
- **Windows** (PowerShell) : `Get-FileHash .\gameinput-unified-1.0.0-x64.zip`

Comparez le résultat avec la ligne correspondante. Les majuscules et minuscules ne comptent pas (Windows affiche en majuscules). Un seul caractère différent : n'utilisez pas le fichier et retéléchargez-le.

</details>

<a id="dossier"></a>
## 4. Trouver le dossier du jeu, et faire une sauvegarde

### Trouver le dossier

- **Steam** (Linux ou Windows) : dans la Bibliothèque, **clic droit sur le jeu → Gérer → Parcourir les fichiers locaux**. Un gestionnaire de fichiers s'ouvre sur le dossier du jeu.
- **Batocera** : voir le [guide Batocera](BATOCERA.md#dossier).
- **Lutris / Heroic / Bottles** : voir [Autres lanceurs](AUTRES_LANCEURS.md).

### Trouver le *bon* sous-dossier : celui du vrai programme du jeu

Notre fichier doit être posé **à côté du programme (`.exe`) qui fait vraiment tourner le jeu**. Ce n'est pas toujours celui du dossier principal : beaucoup de jeux ont un petit lanceur à la racine et le vrai programme plus loin.

| Ce que vous voyez | Où copier |
|---|---|
| Un seul `.exe` à la racine | À côté de lui, à la racine |
| Un dossier `Binaries/Win64/` contenant un `.exe` souvent nommé `MonJeu-Win64-Shipping.exe` (jeux Unreal Engine, très fréquent) | **Dans `Binaries/Win64/`**, à côté de ce `.exe` |
| Un dossier `bin/`, `x64/` ou `Game/` contenant le `.exe` principal | Dans ce dossier |

Ignorez les fichiers d'installation, de désinstallation et de rapport d'erreur (`setup.exe`, `unins000.exe`, `CrashReporter.exe`, `UnityCrashHandler64.exe`…).

> Pas sûr du bon dossier ? Identifiez l'exécutable réellement lancé. Ne dispersez pas les DLL dans plusieurs répertoires. Un nouveau journal confirme un appel de notre DLL ; son absence n'est pas concluante. Voir [Dépannage](../DEPANNAGE.md#dll-chargee).

### Sauvegarder

Fermez complètement le jeu et son lanceur avant de déplacer ou copier des fichiers. Notez le contenu initial des réglages de lancement.

Regardez si l'un de ces fichiers **existe déjà** dans ce dossier : `gameinput.dll`, `gameinput.ini`, `SDL3.dll` (et, pour les candidates 1.6 et suivantes, `gamecontrollerdb.txt`).

- **Aucun n'existe ?** C'est le cas le plus courant. Rien à sauvegarder.
- **`gameinput.dll` ou `gameinput.ini` existe ?** **Ne l'écrasez pas.** Sauvegardez-le dans un dossier **en dehors du jeu** (par exemple `Documents/sauvegarde-gameinput/MonJeu/`).
- **`SDL3.dll` existe déjà ?** ⚠️ Il appartient sans doute au jeu lui-même : **ne le remplacez pas**, le jeu pourrait en avoir besoin. Dans ce cas, à l'étape 5, copiez **seulement** `gameinput.dll` et `gameinput.ini`, puis ouvrez `gameinput.ini` avec un éditeur de texte et remplacez `Mode=Hybrid` par `Mode=XInput` (ce mode n'a pas besoin de `SDL3.dll`). Voir [Réglages](../REGLAGES.md).
- **`gamecontrollerdb.txt` existe déjà ?** Il appartient au jeu : ne l'écrasez pas. Copiez le nôtre sous un autre nom (par exemple `gameinput-gamecontrollerdb.txt`) et indiquez ce nom dans `MappingsFile=` (voir [Réglages](../REGLAGES.md#correspondances)).

Fermez complètement le jeu (et son lanceur) avant la suite.

<a id="copier"></a>
## 5. Copier les 3 fichiers

Copiez `gameinput.dll`, `SDL3.dll` et `gameinput.ini` **ensemble** (à partir de la candidate 1.6.0-rc.1, aussi `gamecontrollerdb.txt`), dans le dossier trouvé à l'étape 4. Ne les renommez pas. **Exception :** si le jeu possède déjà `SDL3.dll`, laissez-le intact, copiez seulement notre DLL et notre INI et sélectionnez `Mode=XInput` comme indiqué ci-dessus. Notez quels fichiers vous avez copiés pour la désinstallation.

La DLL unifiée s'appelle déjà `gameinput.dll`. Seule la distribution indépendante historique contenant `gameinput2xinput.dll` nécessite de renommer ce fichier en `gameinput.dll` ; ne mélangez pas les distributions.

**Ne les copiez jamais** dans un dossier système (`system32`, `syswow64`, dossier de Proton ou de Wine) : ils doivent rester **propres à ce jeu**.

---

**Étape suivante :** retournez au guide de votre système pour la dernière étape (indiquer au jeu d'utiliser ces fichiers) :
[Steam sous Linux](STEAM_LINUX.md) · [Batocera](BATOCERA.md) · [Autres lanceurs](AUTRES_LANCEURS.md) · [Windows](WINDOWS.md)
