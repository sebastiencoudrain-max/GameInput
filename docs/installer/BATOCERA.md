# Installer sur Batocera

🇬🇧 [English version](../en/install/BATOCERA.md)

Batocera est **le seul système ayant fait l'objet d'une recette matérielle historique du runtime unifié** par le mainteneur : jeu RENNSPORT (à un seul joueur), Batocera 44 avec Proton, une puis deux manettes, avec la RC5 (logique conservée dans 0.1.0). **La recette 1.0.0 a également été confirmée par le mainteneur le 18/12/2026 sur RENNSPORT / Batocera 44 / Proton** ; les détails individuels et la version exacte du runner ne sont pas fournis. DreamWorks Shrek 2 Remastered y est aussi confirmé avec la 1.0.0 (vibrations et reconnexion comprises). Kingdom Come: Deliverance II y a été joué plusieurs heures sans problème avec la 1.7.1-rc.1, dont la stable 1.7.1 reprend le code, vibrations et reconnexion comprises (signalé le 01/01/2027). Le principe ci-dessous est celui de l'override par jeu ; les chemins, menus et la syntaxe d'`autorun.cmd` sont indicatifs et dépendent du runner et de la version de Batocera.

**Vous aurez besoin :** de votre machine Batocera allumée et connectée au réseau, et d'un **autre ordinateur** (Windows, Mac ou Linux) sur le même réseau, pour copier les fichiers confortablement. Aucun terminal n'est nécessaire.

**Sommaire :** [1. Accéder aux fichiers](#acces) · [2. Trouver le dossier du jeu](#dossier) · [3. Copier les fichiers](#copier) · [4. Modifier autorun.cmd](#autorun) · [5. Vérifier](#verifier) · [Revenir en arrière](#retour)

---

<a id="acces"></a>
## 1. Accéder aux fichiers de Batocera depuis un autre ordinateur

Batocera partage automatiquement son dossier de données sur le réseau.

- **Windows** : ouvrez l'Explorateur de fichiers et tapez dans la barre d'adresse : `\\BATOCERA\share`
- **macOS** : Finder → menu **Aller → Se connecter au serveur…** → `smb://batocera/share`
- **Linux** : dans le gestionnaire de fichiers, barre d'adresse (Ctrl+L) → `smb://batocera/share`

Si le nom `BATOCERA` ne répond pas, utilisez l'**adresse IP** de la machine Batocera (visible dans **Menu principal → Réglages réseau**), par exemple `\\192.168.1.130\share`.

Si Windows refuse l'accès au partage, c'est souvent parce que les versions récentes de Windows bloquent les partages réseau « invités » sans mot de passe. Dans ce cas, utilisez la clé USB et le gestionnaire de fichiers intégré (ci-dessous), ou consultez la documentation de Batocera.

> Pas d'autre ordinateur ? Batocera dispose d'un gestionnaire de fichiers intégré (touche **F1** avec un clavier branché, depuis la liste des systèmes). Il permet de copier des fichiers depuis une clé USB.

<a id="dossier"></a>
## 2. Trouver le dossier du jeu

Dans le partage, ouvrez `roms` → `windows`. Chaque jeu Windows y a son propre dossier, dont le nom finit généralement par **`.pc`** (par exemple `MonJeu.pc`).

Si ce dossier possède un fichier **`autorun.cmd`**, la procédure suivante concerne ce format. Sinon, utilisez le réglage d'environnement par jeu de votre runner existant : nom `WINEDLLOVERRIDES`, valeur `gameinput=n,b` (sans `%command%`). Ne créez pas un fichier de lancement au hasard.

> ⚠️ **Depuis un PC Windows, ne double-cliquez jamais sur `autorun.cmd`** : Windows essaierait de l'exécuter. Faites **clic droit → Ouvrir avec → Bloc-notes** (ou Modifier).

Ouvrez-le ainsi, sans le modifier pour l'instant. Il contient des lignes comme :

```text
DIR=drive_c/Games/MonJeu/Binaries/Win64
CMD=MonJeu-Win64-Shipping.exe
```

- `DIR=` indique **le sous-dossier** où se trouve le vrai programme du jeu.
- `CMD=` indique **le nom du programme**.

👉 Le dossier où copier nos fichiers est : `MonJeu.pc/` + ce qui suit `DIR=`. Dans l'exemple : `MonJeu.pc/drive_c/Games/MonJeu/Binaries/Win64/`. Les valeurs exactes dépendent de la façon dont le jeu a été installé. Ce qui compte, c'est de retrouver le dossier qui contient le fichier nommé après `CMD=`.

> **Votre jeu n'est pas un dossier `.pc` mais un fichier unique** (par exemple `.wsquashfs`) ? C'est un format compressé **en lecture seule** : on ne peut pas y ajouter de fichiers. Ce cas n'est pas encore couvert par ce guide ; demandez de l'aide (voir [Partager votre résultat](../SIGNALER_UN_RESULTAT.md)).
>
> **Pas de fichier `autorun.cmd` ?** Ce cas n'est pas encore couvert par ce guide. Consultez la [page Windows du wiki Batocera](https://wiki.batocera.org/systems:windows) ou demandez de l'aide.

<a id="copier"></a>
## 3. Copier les fichiers

Dans [Préparer l'installation](PREPARER.md), faites, **sur votre autre ordinateur** :

1. l'étape **1** (tester d'abord le jeu sans rien modifier) ;
2. les étapes **2 et 3** (choisir x64 ou x86, télécharger, décompresser) ;
3. la partie **« Sauvegarder »** de l'étape 4, appliquée au dossier trouvé ci-dessus ;
4. l'étape **5** : copier les fichiers nécessaires dans ce dossier ; conservez tout SDL3.dll d'origine et sélectionnez XInput dans ce cas.

<a id="autorun"></a>
## 4. Configurer l'environnement du jeu (`autorun.cmd` si votre runner le prend en charge)

Les exemples `ENV=` suivants sont à vérifier pour votre version et votre fichier existant. Si le format est différent, utilisez la configuration par jeu du runner. N'utilisez pas ces exemples dans un script Windows ordinaire.

1. **Faites une copie de sauvegarde** de `autorun.cmd` **sur votre autre ordinateur**, par exemple dans un dossier `Documents/sauvegarde-batocera/MonJeu/`. (Évitez de la renommer dans le dossier du jeu : Windows masque les extensions et le nom obtenu peut être trompeur.)
2. Ouvrez `autorun.cmd` avec un éditeur de texte simple (**clic droit → Ouvrir avec**, jamais de double-clic sous Windows).
3. Cherchez une ligne qui commence par **`ENV=`**.

**Cas A — il n'y a pas de ligne `ENV=`** : ajoutez cette ligne, seule, à la fin du fichier :

```text
ENV=env WINEDLLOVERRIDES="gameinput=n,b"
```

**Cas B — il y a déjà une ligne `ENV=` sans `WINEDLLOVERRIDES`** : ne créez pas une seconde ligne `ENV=`. Ajoutez ` WINEDLLOVERRIDES="gameinput=n,b"` (avec l'espace devant) **à la fin de la ligne existante**.

**Cas C — la ligne `ENV=` contient déjà `WINEDLLOVERRIDES="…"`** : ajoutez `;gameinput=n,b` **juste avant le guillemet fermant** si gameinput n'y figure pas déjà ; sinon remplacez uniquement son entrée. Ne touchez pas au reste de la ligne (elle contient souvent des réglages graphiques indispensables au jeu).


4. Enregistrez. **Ne modifiez aucune autre ligne** (`DIR=`, `CMD=`…).

<a id="verifier"></a>
## 5. Lancer et vérifier

1. Lancez le jeu depuis l'interface de Batocera, comme d'habitude.
2. Testez la manette **en jeu**, puis quittez.
3. Rouvrez le dossier du jeu depuis votre autre ordinateur : cherchez un nouveau fichier **`gameinput-unified-….log`** à côté de `gameinput.dll`. Il confirme que la DLL a été appelée si la journalisation a pu écrire dans ce dossier.

| Ce que vous constatez | Que faire |
|---|---|
| Fichier `.log` présent **et** manette qui fonctionne | Réussi ! [Partagez votre résultat](../SIGNALER_UN_RESULTAT.md). |
| Fichier `.log` présent, manette inactive | [Dépannage](../DEPANNAGE.md#chargee-sans-manette) |
| Aucun fichier `.log` | Vérifiez le dossier (`DIR=`) et la ligne `ENV=`, puis [Dépannage](../DEPANNAGE.md#pas-de-journal) |

> 💡 **Service de priorité Bluetooth.** Si vous utilisez un service qui réordonne les manettes Bluetooth (par exemple *bluetooth_priority*), notez s'il est actif dans votre retour, mais **ne le modifiez pas** pour l'installation.

<details>
<summary>Diagnostic avancé : journaux de lancement de Batocera</summary>

Ajoutez temporairement ` WINEDEBUG=+loaddll` à la fin de la ligne `ENV=`, lancez puis quittez le jeu. Les journaux de lancement se trouvent dans `share/system/logs/` (`es_launch_stderr.log` et `es_launch_stdout.log`). Cherchez `gameinput.dll`. **Retirez ensuite `WINEDEBUG=+loaddll`** : ce réglage ralentit le jeu et produit des journaux énormes.

</details>

<a id="retour"></a>
## Revenir en arrière

1. Supprimez uniquement les fichiers que vous avez ajoutés (et éventuellement les journaux). Ne supprimez pas un SDL3.dll d'origine.
2. Restaurez tous les fichiers sauvegardés.
3. Remettez dans le dossier du jeu la copie de `autorun.cmd` sauvegardée sur votre autre ordinateur.

Voir aussi [Désinstaller](DESINSTALLER.md).
