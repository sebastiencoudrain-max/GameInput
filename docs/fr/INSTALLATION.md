# Installation

[English](../en/INSTALLATION.md) · [Accueil](../../README.md)

## Ce qu'il faut

- Une manette que Wine présente en XInput. Le journal indique `pad 0 found` quand elle est vue.
- Le dossier du jeu, modifiable. Pour un jeu compressé (`.wsquashfs`), ajoutez les fichiers au dossier `.pc` avant la compression ; ce cas n'a pas été testé.
- Un profil Steam Input (`.vdf`) : voir [Configuration](CONFIGURATION.md).

## Batocera, pas à pas

Les commandes se tapent en SSH, ou dans un terminal de Batocera.

### 1. Trouver l'architecture et le nom

```
sh find-dll-name.sh "/userdata/roms/windows/Mon Jeu.pc"
```

L'outil lit les fichiers du jeu sans rien lancer ni modifier. Il affiche :

- l'architecture de chaque exécutable : `x64` ou `x86` ;
- les noms de DLL système que le jeu utilise ;
- les DLL de ce nom **déjà présentes** dans le dossier.

Choisissez le premier nom disponible dans cet ordre :

| Ordre | Nom | Effet |
|---|---|---|
| 1 | `xinput1_4`, `xinput1_3`, `xinput9_1_0`, `xinput1_2`, `xinput1_1` | Le jeu lit la manette par cette DLL. keyB-mapping peut lui montrer la manette remappée, ou la cacher. **C'est le meilleur choix.** |
| 2 | `version` | Beaucoup de jeux la chargent. Clavier et souris seulement ; le jeu voit toujours la vraie manette. |
| 3 | `winmm`, `winhttp`, `dinput8` | Même effet que `version`. |

Si le jeu utilise plusieurs noms `xinput`, installez une copie sous chacun : une seule fait le mappage, les autres la suivent. Vous pouvez aussi associer `version` et un nom `xinput`.

> **N'écrasez jamais une DLL déjà présente** dans le dossier du jeu : elle appartient au jeu ou à un autre mod. Prenez un autre nom.

Pour vérifier ce qu'un jeu charge vraiment, lancez-le puis tapez, en adaptant le nom de l'exécutable :

```
for p in $(pgrep -f MonJeu.exe); do grep -o -i -E '[^/]*(xinput[0-9_]+|version|winmm|winhttp|dinput8)\.dll' /proc/$p/maps; done | sort -u
```

### 2. Copier la DLL

Prenez `x64/keyb-mapping.dll` ou `x86/keyb-mapping.dll` selon l'architecture de l'exécutable, copiez-la **à côté de cet exécutable** et renommez-la avec le nom choisi, par exemple `xinput1_4.dll`.

### 3. Ajouter le profil

Placez le fichier `.vdf` dans le même dossier. Son nom n'a pas d'importance.

### 4. Modifier `autorun.cmd`

Wine préfère ses propres DLL. Il faut lui demander d'utiliser la vôtre d'abord :

```
CMD="MonJeu.exe"
ENV=env WINEDLLOVERRIDES="${WINEDLLOVERRIDES};xinput1_4=n,b"
```

- `n,b` signifie « native, puis intégrée » : la DLL du dossier d'abord, celle de Wine ensuite.
- Gardez `${WINEDLLOVERRIDES};` pour ne pas perdre les réglages de Batocera.
- **Une seule ligne `ENV=`.** Dans nos essais, une deuxième ligne `ENV=` n'était pas prise en compte. Mettez toutes les variables sur la même ligne.
- Pour plusieurs noms : `version,xinput1_4=n,b`.
- Enregistrez le fichier avec des fins de ligne Linux (LF).

### 5. Lancer et vérifier

Lancez le jeu. Un fichier `keyb-mapping-<nombre>.log` apparaît à côté de la DLL. La ligne `mapper active` confirme que le profil est en service. Sinon, voir [Dépannage](DEPANNAGE.md).

## Autres environnements Wine

La DLL et le profil se placent de la même façon. Seule la manière de déclarer la DLL change. Les noms de menus peuvent varier selon les versions.

| Environnement | Où déclarer `xinput1_4=n,b` |
|---|---|
| Wine en ligne de commande | `WINEDLLOVERRIDES="xinput1_4=n,b" wine MonJeu.exe` |
| `winecfg` | Onglet Bibliothèques → nouveau remplacement `xinput1_4` → « Native puis intégrée » |
| Lutris | Configurer le jeu → Options du lanceur → Remplacements de DLL : clé `xinput1_4`, valeur `n,b` |
| Heroic | Réglages du jeu → variables d'environnement : `WINEDLLOVERRIDES` = `xinput1_4=n,b` |
| Proton lancé par Steam | Options de lancement : `WINEDLLOVERRIDES="xinput1_4=n,b" %command%` |

Avec Steam, Steam Input fait déjà ce travail : keyB-mapping est surtout utile pour les jeux lancés **sans** Steam. Si vous l'utilisez quand même, désactivez Steam Input pour ce jeu, sinon la manette serait traduite deux fois.

Sous Windows, le principe est le même et aucun réglage n'est nécessaire, mais ce cas n'a pas été testé.

## Retirer

Supprimez la DLL renommée et retirez son nom de la ligne `ENV=`. Vous pouvez aussi supprimer le `.vdf`, `keyb-mapping.ini`, `native-actions.ini`, `native-actions.template.ini` et les fichiers `keyb-mapping-*.log`. Rien d'autre n'est modifié.
