# GameInput2SDL3 — POC 0.7.0 (expérimental)

**Sonde autonome et DLL expérimentale : POC 0.7 pour le premier essai contrôlé RENNSPORT.** Voir [guide RENNSPORT](RENNSPORT_TEST_FR.md). La branche conserve les anciens fichiers XInput comme référence historique mais le workflow SDL3 compile exclusivement `sdl3_poc/`. Ne pas installer l'ancien projet Visual Studio dans un jeu en pensant utiliser SDL3.

Ce POC expérimente le backend SDL3 indépendamment de Steam : inventaire des manettes SDL-mappées, VID/PID et autres informations disponibles, ID d'instance de session, transitions attach/detach, conversion positionnelle vers les boutons/axes/gâchettes GameInput v0/v1, snapshots observés séparés par appareil, et test volontaire des 4 canaux de vibration. Seul SDL décide du backend système et des mappings disponibles ; SDL3 sous Wine ne signifie pas automatiquement accès natif à hidraw. Aucun identifiant matériel persistant, pompage autonome optionnel de laboratoire, aucune injection en jeu ; la DLL expérimentale couvre uniquement un sous-ensemble des API COM.

## Téléchargement et test

Télécharger le POC depuis la [prérelease SDL3 POC 0.7.0](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/sdl3-poc-0.7.0). Le workflow [GameInput2SDL3 standalone POC](https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/workflows/main.yml) publie une prérelease versionnée seulement après réussite des builds et tests x86/x64, sans remplacer Latest. Les artefacts restent disponibles dans le run du commit exact. Chaque archive possède une somme SHA256 ; une version déjà publiée n'est pas écrasée. Décompresser dans un dossier de diagnostic : garder `SDL3.dll` à côté de `gameinput2sdl3_poc.exe`. Ne pas remplacer une DLL système. Le premier essai RENNSPORT se fait uniquement dans une installation/environnement autorisé, hors ligne, selon [le guide de sauvegarde et restauration](RENNSPORT_TEST_FR.md).

Sous Windows (PowerShell) :

```powershell
.\gameinput2sdl3_poc.exe --list
.\gameinput2sdl3_poc.exe --watch 60
.\gameinput2sdl3_poc.exe --diagnose 60 | Tee-Object -FilePath sdl3-windows.txt
.\gameinput2sdl3_poc.exe --selftest
```

Sous Wine (si Wine disponible et préfixe de test configuré) :

```bash
wine ./gameinput2sdl3_poc.exe --list
wine ./gameinput2sdl3_poc.exe --diagnose 60
```

Sous UMU/Proton, depuis un terminal graphique d'une distribution où `umu-run` et Proton sont configurés, utiliser un **préfixe de test séparé** (adapter le chemin Proton à l'installation réelle) :

```bash
WINEPREFIX="$HOME/.local/share/gameinput2sdl3-poc-prefix" PROTONPATH="/chemin/vers/GE-Proton" umu-run "$PWD/gameinput2sdl3_poc.exe" --diagnose 60
```

Batocera 44 utilise son propre lanceur Wine/Proton : ne pas présumer que les chemins/commandes ci-dessus existent ; noter le runner/prefix réellement choisi. L'objectif est de comparer avec le même runner que les jeux, sans modifier leurs DLL/INI. Voir [protocole de recette](POC_RECETTE.md) pour les commandes, critères et comparaisons. Aucune compatibilité matérielle générale ni compatibilité Proton n'est revendiquée.

### Nouveau mode diagnostic (0.2.0)

`--diagnose 60` collecte pendant 60 secondes un rapport texte compact : plateforme/architecture, présence de l'export Wine (indice, pas certitude), réglages de hints SDL (pas le driver choisi), inventaire de joysticks mappés/non mappés et bilan par génération de connexion (boutons observés, transitions, min/max par axe, arrivées/départs). Aucun moteur activé automatiquement ; aucun chemin matériel ni numéro de série brut affiché. Rapport limité à 64 joysticks par inventaire et 128 générations ; un dépassement ou un inventaire incomplet est signalé, code 2. `status=no-mapped-gamepad` n'est pas un PASS : zéro gamepad est un constat, pas une erreur d'exécution. `--autotest` devient un alias de `--selftest` ; les sorties des tests antérieurs sont conservées.

### Contrat de backend (0.3.0)

`backend_contract.hpp` expose des valeurs indépendantes de SDL et des baux de connexion limités à une session. Un adaptateur réel `sdl_port.hpp` et un backend simulé vérifient les lectures immuables, le routage des quatre canaux, le refus des identités obsolètes et des appels hors thread propriétaire. Le selftest vérifie aussi la fermeture explicite et l'arrêt des sorties. Voir [contrat et limites d'intégration DLL](SDL3_BACKEND_CONTRACT.md). Le POC 0.4 introduit la DLL expérimentale. Le POC 0.5 y ajoute un journal borné, les callbacks de lecture et de topologie et le pompage explicite sur le thread propriétaire ; aucun chargement en jeu validé.

### DLL expérimentale (0.7.0)

Voir [DLL expérimentale et commandes de test](DLL_EXPERIMENTAL.md). L'activation est explicitement requise ; ne pas installer dans un jeu. Le client indépendant teste les vues SDK v0/v1, la lecture précédente/suivante, les callbacks filtrés, deux pads virtuels identiques, l'éviction après 540 changements et l'arrêt. Le moteur SDL reste mono-thread propriétaire ; le mode autonome optionnel sérialise les appels clients et livre les callbacks sur son worker. Deux probes SDK vérifient le mode autonome exclusif et la coexistence contrôlée avec la même SDL3.dll. Le mode manuel reste le défaut.

### Vibration (facultative)

**Connecter exactement une manette** avant d'exécuter volontairement `--rumble-test`. La sonde refuse un inventaire incomplet ou plusieurs pads ; elle teste successivement quatre canaux à 20 % pendant 150 ms, envoie des arrêts et borne toute requête à 1 seconde. Un canal non annoncé par SDL est ignoré ; ne pas confondre retour "accepted" et réponse physique. `--selftest` utilise seulement deux joysticks virtuels SDL créés dans le processus, sans vibration physique intentionnelle.

### Interprétation et limites

- ID SDL : unique pour une connexion dans le processus, change à la reconnexion, ne persiste pas. Même modèle ≠ même manette ; aucun numéro de série brut affiché.
- Boutons par position (sud=A etc.), axes normalisés [-1,1] avec inversion verticale SDL (+Y bas) vers GameInput (+Y haut), gâchettes [0,1] ; pas de remapping automatique ni d'axes raw. Guide/paddles, clavier, souris, FFB et capteurs hors périmètre.
- Le GameInputGamepadState de référence n'est qu'une structure de valeurs ; les tests de layout ne signifient pas que GameInputCreate, IUnknown ou une vtable sont exposés.
- Snapshot par changement observé, numéro de séquence par instance et ordre total ; observation à ~20 ms en mode watch, pas de garantie de capture de toutes les transitions. Les métadonnées sont capturées à l'ouverture, pas rafraîchies en continu ; wireless n'est pas forcément Bluetooth, batterie est une estimation rapportée par SDL. Limite de 16 gamepads ouverts ; inventaire incomplet annoncé.
- Backend réel exige SDL3 3.4.22 (version épinglée et archive VC SHA256 contrôlée en CI), licence zlib livrée avec SDL. Pas de dépendance Steamworks directe.
- Revoir [roadmap SDL3](SDL3_ROADMAP.md) avant l'intégration en DLL. Source sous [GPL-3.0](LICENSE), issue du projet [andrew-ld/gameinput2xinput](https://github.com/andrew-ld/gameinput2xinput). Conversion normalisée inspirée des méthodes de la branche dev-1.5.0 ; aucune copie du SDK ou des bibliothèques SDL3 dans Git.
