# Installation

[English](../en/INSTALLATION.md) · [Accueil](../../README.md)

## Ce qu'il faut

- L'archive de [keyB-mapping](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/keyb-mapping-0.7.0), à décompresser.
- Une manette que Wine présente en XInput. Le journal indique `pad 0 found` quand elle est vue.
- Le dossier du jeu, modifiable. Pour un jeu compressé (`.wsquashfs`), ajoutez les fichiers au dossier `.pc` avant la compression ; ce cas n'a pas été testé.
- Un profil Steam Input (`.vdf`) : voir [Configuration](CONFIGURATION.md).

## Batocera, pas à pas

Les commandes se tapent en SSH, ou dans un terminal de Batocera.

### 1. Vérifier le jeu

```
sh check-game.sh "/userdata/roms/windows/Mon Jeu.pc"
```

L'outil lit les fichiers du jeu sans rien lancer ni modifier. Il affiche :

- l'architecture de chaque exécutable : `x64` ou `x86` ;
- les fichiers du jeu qui utilisent `version.dll` ;
- une éventuelle `version.dll` **déjà présente**.

`version.dll` est une DLL de Windows qui sert à lire le numéro de version des fichiers. Beaucoup de jeux et de moteurs l'utilisent, mais pas tous : si aucun fichier n'est trouvé, essayez quand même, puis regardez si le journal apparaît.

> **Une `version.dll` est déjà dans le dossier ?** Elle appartient au jeu ou à un autre mod. Ne l'écrasez pas : les deux ne peuvent pas être utilisées ensemble.

### 2. Copier la DLL

Copiez `x64/version.dll` ou `x86/version.dll`, selon l'architecture de l'exécutable, **à côté de cet exécutable**. Ne la renommez pas.

### 3. Ajouter le profil

Placez le fichier `.vdf` dans le même dossier. Son nom n'a pas d'importance.

### 4. Modifier `autorun.cmd`

Pour `version.dll`, Wine préfère la sienne à celle du dossier du jeu. Sans cette ligne, keyB-mapping n'est pas chargée :

```
CMD="MonJeu.exe"
ENV=env WINEDLLOVERRIDES="${WINEDLLOVERRIDES};version=n,b"
```

- `n,b` signifie « native, puis intégrée » : la DLL du dossier d'abord, celle de Wine ensuite.
- Gardez `${WINEDLLOVERRIDES};` pour ne pas perdre les réglages de Batocera.
- **Une seule ligne `ENV=`.** Dans nos essais, une deuxième ligne `ENV=` n'était pas prise en compte. Mettez toutes les variables sur la même ligne.
- Cette ligne est la même pour tous les jeux.
- Enregistrez le fichier avec des fins de ligne Linux (LF).

### 5. Lancer et vérifier

Lancez le jeu. Un fichier `keyb-mapping-<nombre>.log` apparaît à côté de la DLL. La ligne `mapper active` confirme que le profil est en service. Sinon, voir [Dépannage](DEPANNAGE.md).

## Autres environnements Wine

La DLL et le profil se placent de la même façon. Seule la manière de déclarer la DLL change. Les noms de menus peuvent varier selon les versions.

| Environnement | Où déclarer `version=n,b` |
|---|---|
| Wine en ligne de commande | `WINEDLLOVERRIDES="version=n,b" wine MonJeu.exe` |
| `winecfg` | Onglet Bibliothèques → nouveau remplacement `version` → « Native puis intégrée » |
| Lutris | Configurer le jeu → Options du lanceur → Remplacements de DLL : clé `version`, valeur `n,b` |
| Heroic | Réglages du jeu → variables d'environnement : `WINEDLLOVERRIDES` = `version=n,b` |
| Proton lancé par Steam | Options de lancement : `WINEDLLOVERRIDES="version=n,b" %command%` |

Avec Steam, Steam Input fait déjà ce travail : keyB-mapping est surtout utile pour les jeux lancés **sans** Steam. Si vous l'utilisez quand même, désactivez Steam Input pour ce jeu, sinon la manette serait traduite deux fois.

Sous Windows, le principe est le même et aucun réglage n'est nécessaire, mais ce cas n'a pas été testé.

## Retirer

Supprimez `version.dll` et retirez `;version=n,b` de la ligne `ENV=`. Vous pouvez aussi supprimer le `.vdf`, `keyb-mapping.ini`, `native-actions.ini`, `native-actions.template.ini` et les fichiers `keyb-mapping-*.log`. Rien d'autre n'est modifié.
