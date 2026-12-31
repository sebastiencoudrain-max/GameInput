# Changelog

## 0.5.0 — experimental / expérimental

- **EN:** one single name, `version.dll`, delivered ready to copy; the eight other names of 0.4.0 are gone. The remapped or hidden pad now works under this name: the XInput functions seen by the game are redirected in memory. `check-game.sh` replaces `find-dll-name.sh`. If you used 0.4.0 under another name, delete that file and use `version=n,b`.
- **FR :** un seul nom, `version.dll`, livrée prête à copier ; les huit autres noms de la 0.4.0 disparaissent. La manette remappée ou cachée fonctionne maintenant sous ce nom : les fonctions XInput vues par le jeu sont redirigées en mémoire. `check-game.sh` remplace `find-dll-name.sh`. Si vous utilisiez la 0.4.0 sous un autre nom, supprimez ce fichier et utilisez `version=n,b`.

## 0.4.0 — experimental / expérimental

- **EN:** first version of the independent `keyB-mapping` branch. One DLL for every game (x64 and x86), usable under nine system DLL names; virtual or hidden pad under an `xinput` name; Steam Input files of version 2 and 3; template of native actions written for any game; `find-dll-name.sh`; Wine integration tests.
- **FR :** première version de la branche indépendante `keyB-mapping`. Une seule DLL pour tous les jeux (x64 et x86), utilisable sous neuf noms de DLL système ; manette virtuelle ou cachée sous un nom `xinput` ; fichiers Steam Input de version 2 et 3 ; modèle d'actions natives écrit pour n'importe quel jeu ; `find-dll-name.sh` ; tests d'intégration sous Wine.

Earlier prototypes (0.1 to 0.3) lived in the `feat/vdf-mapper-1.9` branch under other file names (`mapper.ini`, `mapper-*.log`). / Les prototypes 0.1 à 0.3 sont sur la branche `feat/vdf-mapper-1.9`, avec d'autres noms de fichiers (`mapper.ini`, `mapper-*.log`).
