# Changelog

## 0.7.0 — experimental / expérimental, first published version / première version publiée

- **EN:** redrawn radial menus. The entry you aim at slides out of the wheel, takes the accent colour and leaves its slot lit; an arc in the centre follows the stick. New options `MenuColor` and `MenuAnimation`. Menus already seen open at once.
- **FR :** menus radiaux redessinés. L'entrée visée se détache de la roue, prend la couleur choisie et laisse son emplacement éclairé ; un arc au centre suit le stick. Nouvelles options `MenuColor` et `MenuAnimation`. Les menus déjà vus s'ouvrent aussitôt.

## 0.6.1 — experimental / expérimental

- **EN:** the names of the radial menus are found automatically: labels of the profile, actions of the game listed in `native-actions.ini`, other profiles of the folder. Nothing has to be filled in; `menu-labels.ini` remains as an option. Ready-to-use Oxygen Not Included guide.
- **FR :** les noms des menus radiaux sont trouvés automatiquement : libellés du profil, actions du jeu listées dans `native-actions.ini`, autres profils du dossier. Rien n'est à remplir ; `menu-labels.ini` reste possible. Guide Oxygen Not Included prêt à l'emploi.

## 0.6.0 — experimental / expérimental

- **EN:** action layers (apply, hold, remove), following the rules published by Valve. Radial menus are drawn over the game; names come from the profile or from `menu-labels.ini`, and a template is written for any profile. New options `MenuOverlay` and `MenuSize`. An input held while a layer or a mode shift changes it keeps its first binding until released.
- **FR :** couches d'actions (appliquer, maintenir, retirer), selon les règles publiées par Valve. Les menus radiaux s'affichent par-dessus le jeu ; les noms viennent du profil ou de `menu-labels.ini`, et un modèle est écrit pour n'importe quel profil. Nouvelles options `MenuOverlay` et `MenuSize`. Une commande tenue pendant qu'une couche ou un mode shift la modifie garde sa première action jusqu'au relâchement.

## 0.5.0 — experimental / expérimental

- **EN:** one single name, `version.dll`, delivered ready to copy; the eight other names of 0.4.0 are gone. The remapped or hidden pad now works under this name: the XInput functions seen by the game are redirected in memory. `check-game.sh` replaces `find-dll-name.sh`. If you used 0.4.0 under another name, delete that file and use `version=n,b`.
- **FR :** un seul nom, `version.dll`, livrée prête à copier ; les huit autres noms de la 0.4.0 disparaissent. La manette remappée ou cachée fonctionne maintenant sous ce nom : les fonctions XInput vues par le jeu sont redirigées en mémoire. `check-game.sh` remplace `find-dll-name.sh`. Si vous utilisiez la 0.4.0 sous un autre nom, supprimez ce fichier et utilisez `version=n,b`.

## 0.4.0 — experimental / expérimental

- **EN:** first version of the independent `keyB-mapping` branch. One DLL for every game (x64 and x86), usable under nine system DLL names; virtual or hidden pad under an `xinput` name; Steam Input files of version 2 and 3; template of native actions written for any game; `find-dll-name.sh`; Wine integration tests.
- **FR :** première version de la branche indépendante `keyB-mapping`. Une seule DLL pour tous les jeux (x64 et x86), utilisable sous neuf noms de DLL système ; manette virtuelle ou cachée sous un nom `xinput` ; fichiers Steam Input de version 2 et 3 ; modèle d'actions natives écrit pour n'importe quel jeu ; `find-dll-name.sh` ; tests d'intégration sous Wine.

Earlier prototypes (0.1 to 0.3) lived in the `feat/vdf-mapper-1.9` branch under other file names (`mapper.ini`, `mapper-*.log`). / Les prototypes 0.1 à 0.3 sont sur la branche `feat/vdf-mapper-1.9`, avec d'autres noms de fichiers (`mapper.ini`, `mapper-*.log`).
