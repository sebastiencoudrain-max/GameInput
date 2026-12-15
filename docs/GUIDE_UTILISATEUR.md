# Guide utilisateur — GameInput2XInput

**Version stable actuelle : 1.3.0.** Pour installer cette version, suivre en priorité le [guide Linux pour les sept systèmes](INSTALLATION_LINUX_FR.md). Les descriptions des anciennes versions ci-dessous sont historiques ; voir la [recette RENNSPORT](COMPATIBILITY.md).

## 1. Choisir la version

- **original / amont 1.0.4** : référence historique XInput, principalement pour le retour arrière. La 1.0.3 amont a été signalée fonctionnelle sur RENNSPORT avec Batocera 44. La 1.0.4 amont inclut les corrections de vibration KCD2.
- **1.1.0 — ancienne version stable** : version de référence à utiliser en priorité hors Steam. Une manette virtuelle, boutons, axes, deux moteurs de vibration. Runtime C++ statique en Release x86/x64 ; seuls KERNEL32.dll et XINPUT1_4.dll sont importés directement ou en différé dans la build vérifiée. Le jeu peut avoir d'autres dépendances. Version acceptée par le mainteneur ; les essais physiques contrôlés seront ajoutés progressivement à la matrice de compatibilité. **master / 1.3.0** est désormais la version stable ; release/1.3.0 est sa branche de maintenance.
- **gameinput2steaminput** : version expérimentale XInput avec option de vibration Steam Input à quatre canaux. N'ajoute ni support multimanette ni gâchettes adaptatives DualSense.
- **gameinput2hid** : outil de diagnostic HID autonome. Ne pas le copier à la place de gameinput.dll ; il n'envoie aucune vibration.
- **gameinput2sdl3** : branche réservée au futur backend SDL3. Aucun backend SDL3 utilisable à ce stade.

Voir [le tableau des branches](../README.md) pour les archives. Ne pas combiner plusieurs DLL GameInput.

## 2. Téléchargement et vérification

Depuis GitHub Actions, ouvrir une exécution réussie de la bonne branche puis Artifacts. Pour 1.3.0 stable : préférer les archives de la page Releases ; les archives CI gameinput-x64 ou gameinput-x86 restent disponibles. Les builds dev concernent désormais la prochaine version. Pour Steam Input : experimental-steaminput-x64 ou experimental-steaminput-x86. Pour HID : research-hid-probe-x64 ou research-hid-probe-x86. Les archives peuvent expirer. En cas d'expiration, reconstruire le commit souhaité ou relancer une build autorisée.

Sous Linux/Batocera, depuis le répertoire extrait d'une archive contenant SHA256.txt :

```sh
sha256sum -c SHA256.txt
```

Sous Windows PowerShell :

```powershell
Get-FileHash .\gameinput.dll -Algorithm SHA256
Get-Content .\SHA256.txt
```

Comparer les empreintes. SOURCE.txt identifie la révision source ; DEPENDENCIES.txt et IMPORTS.txt décrivent les imports binaires, pas les bibliothèques transitives ou résolues dynamiquement. Conserver ces fichiers et les licences avec l'archive originale. Les archives historiques amont n'ont pas nécessairement ces fichiers.

## 3. Déterminer l'architecture et installer

Sur Linux : `file "/chemin/vers/jeu.exe"` ; PE32+ x86-64 correspond à x64, PE32 Intel 80386 à x86. Sous Visual Studio Developer Command Prompt : `dumpbin /headers "C:\chemin\jeu.exe"`. Chercher machine x64 ou x86. Un OS 64 bits peut exécuter un jeu 32 bits.

Fermer complètement le jeu. Repérer l'exécutable qui charge GameInput (pas forcément le launcher). Sauvegarder la DLL éventuelle avant de copier la nouvelle. Exemple Bash après adaptation des chemins :

```sh
cd "/chemin/vers/le/dossier/de/jeu"
if [ -e gameinput.dll ]; then
  cp -n gameinput.dll gameinput.dll.original
fi
cp "/chemin/vers/archive-extraite/gameinput.dll" gameinput.dll
```

Vérifier que la sauvegarde correspond bien à la DLL que l'on souhaite préserver ; utiliser un nom différent si une sauvegarde existe déjà. Les ZIP officiels de notre projet contiennent déjà gameinput.dll : aucun renommage. Ne pas remplacer une DLL dans system32/syswow64 ni changer les pilotes. Sur Windows, Wine DLL overrides ne s'applique pas ; le chargement local dépend du jeu et de ses règles de recherche. Les versions modernes de GameInput et leurs ABI ne sont pas toutes prises en charge.

## 4. Wine, Proton et Steam

Pour un jeu utilisant les options de lancement Steam, exemple si aucun autre override n'est nécessaire :

```sh
WINEDLLOVERRIDES="gameinput=n,b" %command%
```

n,b signifie native puis builtin ; n signifie native uniquement. Préserver les overrides déjà configurés et supprimer une éventuelle entrée gameinput contradictoire. Hors Steam, exécuter le jeu dans son préfixe et avec son runner habituels, par exemple depuis le bon répertoire, uniquement si ce préfixe est destiné à Wine classique :

```sh
WINEPREFIX="/chemin/vers/prefixe" WINEDLLOVERRIDES="gameinput=n,b" wine jeu.exe
```

Cet exemple minimal n'est pas une commande générique UMU/Proton ; ne pas substituer Wine système à Proton ni réinitialiser le préfixe. Si les autres overrides sont nécessaires, les conserver dans la valeur.

## 5. Batocera / autorun.cmd

Exemple de configuration RENNSPORT utilisée avec le DLL amont sur Batocera 44 ; adapter au jeu et à son runner. Modifier uniquement la ligne ENV pertinente du fichier autorun.cmd et conserver les autres réglages.

```ini
ENV=env WINEDLLOVERRIDES="winemenubuilder.exe=;dxgi,d3d8,d3d9,d3d10core,d3d11,d3d12,d3d12core=n;nvapi64,nvapi=;gameinput=n"
```

Ne pas copier cet ensemble d'overrides pour un autre jeu sans vérifier ses besoins. Dans Batocera, ENV=env est important dans cette configuration. Une mauvaise valeur peut empêcher DXVK ou VKD3D de se charger. Le DLL doit être à côté du vrai exécutable et non simplement à la racine du dossier .pc.

Pour désactiver la journalisation (branches 1.1.0 et dérivées), ajouter à la **même** ligne ENV : `GAMEINPUT2XINPUT_LOG=0`. La valeur est lue une fois par processus ; redémarrer le jeu. Les anciennes versions peuvent écrire le journal dans le répertoire courant du processus ; la 1.3.0 utilise le dossier de la DLL. L'amont 1.0.4 n'offre pas nécessairement cette option.

Diagnostic temporaire : ajouter `WINEDEBUG=+loaddll,+ginput,+xinput` à la même ligne ENV ; retirer après le test car les logs peuvent devenir volumineux. Vérifier les fichiers `/userdata/system/logs/es_launch_stderr.log` et `es_launch_stdout.log` s'ils existent. La trace doit montrer gameinput.dll native et non exclusivement builtin. Si GameInputCreate reste un stub builtin, vérifier chemin, architecture, override et DLL réellement chargée.

## 6. Vibrations

Le backend classique transmet lowFrequency + leftTrigger au moteur basse fréquence et highFrequency + rightTrigger au moteur haute fréquence, avec limitation et conversion sur 16 bits. Les gâchettes ne vibrent pas indépendamment via XInput. Un jeu peut n'envoyer aucune vibration. Les informations de périphérique virtuel ne garantissent pas la présence physique de quatre moteurs.

Sur la branche Steam Input uniquement, ajouter :

```sh
GAMEINPUT2XINPUT_STEAM_RUMBLE=1 WINEDLLOVERRIDES="gameinput=n,b" %command%
```

Sur Batocera, ajouter `GAMEINPUT2XINPUT_STEAM_RUMBLE=1` à la ligne ENV existante, sans supprimer les autres réglages. L'option reste désactivée par défaut. Redémarrer pour chaque changement. Le jeu doit déjà avoir chargé steam_api64.dll (ou steam_api.dll en 32 bits) et initialisé SteamInput006. Le type Steam Input doit correspondre à Xbox One et un handle doit correspondre au port XInput. Sinon le backend classique est utilisé. Aucune DLL Steam supplémentaire à télécharger ni à copier. Hors Steam, le retour XInput est attendu si l'interface n'est pas disponible. L'appel Steam ne confirme pas une vibration physique. La version expérimentale n'a pas encore de journal distinct attestant la sélection du backend.

Pour tester : comparer la même scène avec option désactivée puis activée, avec Steam Input autorisé pour le jeu, vibrations du jeu activées et une seule manette. Vérifier les moteurs, gâchettes, arrêt des vibrations et reconnexion. Si vibration continue, quitter le jeu et arrêter la manette si nécessaire. Revenir à la DLL de référence.

## 7. HID et SDL3

HID : télécharger research-hid-probe correspondant à l'architecture du runner, extraire et exécuter hid_probe.exe hors jeu. Sous Windows PowerShell : `.\hid_probe.exe | Tee-Object hid-probe-local.txt`. Sous Wine classique compatible : `wine hid_probe.exe > hid-probe-local.txt 2>&1`. Sous Batocera/Proton utiliser le runner et préfixe de test adaptés ; ne pas supposer que le Wine système est équivalent au runner du jeu. Comparer USB et Bluetooth, un périphérique à la fois. Les commandes Linux `lsusb` et `ls /sys/class/hidraw` sont des inventaires complémentaires. Une longueur de rapport de sortie non nulle n'atteste pas la prise en charge des vibrations. Ne pas modifier les permissions ni envoyer des rapports arbitraires. Voir le [plan HID](https://github.com/sebastiencoudrain-max/gameinput2xinput/blob/gameinput2hid/HID_RESEARCH.md).

SDL3 : aucune DLL SDL3 à installer ; ne pas télécharger SDL3.dll dans l'espoir d'activer une fonctionnalité inexistante. Voir la [feuille de route SDL3](https://github.com/sebastiencoudrain-max/gameinput2xinput/blob/gameinput2sdl3/SDL3_ROADMAP.md).

## 8. Dépannage et retour arrière

| Symptôme | Vérification |
|---|---|
| DLL introuvable / erreur de chargement | Nom, emplacement, architecture, imports et override ; ne pas télécharger des DLL système aléatoires |
| Jeu ne démarre plus | Restaurer la DLL et les options d'origine ; vérifier les overrides graphiques et la compatibilité ABI |
| Aucune entrée | Tester XInput dans le même runner/préfixe, une seule manette, vérifier la trace native |
| Manette incorrecte | En mode classique, une seule manette virtuelle utilise le premier slot disponible ; en mode multimanette dev, vérifier les indices d'énumération et les ports XInput |
| Absence de vibration | Activer les vibrations dans le jeu, vérifier alimentation et support du runner, tester la version classique |
| Pas de vibration des gâchettes avec Steam | Interface/version, correspondance du slot, modèle pris en charge ; le fallback est possible |
| Aucun HID visible | XInput peut fonctionner sans accès HID exposé au processus Windows |
| Journal absent | Vérifier le répertoire courant et GAMEINPUT2XINPUT_LOG |

Quitter le jeu, retirer uniquement la DLL installée pour le test et remettre la sauvegarde originale si elle existait. Restaurer les options ENV et Steam précédentes. Ne pas supprimer le préfixe ou les sauvegardes de jeu. Consulter [la matrice de compatibilité et le modèle de rapport](COMPATIBILITY.md).

## 9. Compiler depuis les sources

Visual Studio 2022 avec Développement Desktop en C++, MSVC v143 et Windows SDK. Cloner le dépôt, sélectionner la branche, ouvrir gameinput2xinput.sln, choisir Release x64 ou x86, générer. Pour les branches basées sur 1.1.0 récente, Release est /MT ; la référence original et le point de départ SDL3 utilisent les réglages historiques. L'outil HID est séparé du projet DLL.

```bat
git clone https://github.com/sebastiencoudrain-max/gameinput2xinput.git
cd gameinput2xinput
git switch master
msbuild gameinput2xinput.vcxproj /m /p:Configuration=Release /p:Platform=x64
```

Pour x86, utiliser Platform=Win32. Lancer depuis un Developer Command Prompt approprié. Le nom intermédiaire de compilation est gameinput2xinput.dll (usage développeur uniquement). Le workflow de packaging le copie sous le nom gameinput.dll ; les utilisateurs téléchargent directement gameinput.dll dans les ZIP officiels. Vérifier le répertoire de sortie dans le journal MSBuild. Ne pas distribuer les builds Debug. Pour les branches avec audit : `scripts/audit-dependencies.ps1` avec DllPath et ReportDirectory, dans un environnement contenant dumpbin. Les tests et builds CI sont décrits dans le workflow de chaque branche. La validation en jeu reste indispensable.

## Outil de diagnostic autonome (1.2.0-dev)

Voir [GAMEINPUT_TEST.md](GAMEINPUT_TEST.md) pour télécharger et utiliser gameinput_test.exe avec les DLL du projet, notamment la 1.1.0 stable. Il liste les périphériques, affiche les entrées et permet de demander des vibrations temporisées. Sur dev 1.2.0, le prototype multimanette est activable par GAMEINPUT2XINPUT_MULTIPAD=1 avant le lancement. Il énumère jusqu'à quatre ports connectés, avec des lectures et vibrations indépendantes. Par défaut, le mode historique à une manette est conservé. Les essais physiques restent nécessaires.

## Version candidate 1.2.0-RC1

La RC1 est une préversion, pas la version stable. Le mode historique reste le défaut. Pour tester plusieurs manettes, activer `GAMEINPUT2XINPUT_MULTIPAD=1` avant le lancement du jeu. Le Test Center graphique permet de comparer XInput direct et la DLL choisie. Les essais physiques sous Windows et Batocera/Wine restent à effectuer. Voir [GAMEINPUT_TEST_CENTER.md](GAMEINPUT_TEST_CENTER.md) et [INPUT_LATENCY.md](INPUT_LATENCY.md).

## Surveillance autonome expérimentale (1.3.0-dev)

Définir `GAMEINPUT2XINPUT_MULTIPAD=1` et `GAMEINPUT2XINPUT_HOTPLUG=1` avant le premier appel GameInputCreate. Une surveillance est démarrée uniquement après un abonnement de périphérique et effectue une tentative environ toutes les 100 ms (sans garantie de délai). Elle cesse les interrogations sans abonnement actif. **Attention : ce mode facultatif épingle la DLL jusqu'à la fin du processus ; impossible de la décharger ou de la remplacer à chaud.** Le mode par défaut ne change pas. Redémarrer le jeu pour changer de mode. Les callbacks peuvent être exécutés sur le thread de surveillance : désinscrire avec succès avant de libérer leur contexte. Les essais physiques et la compatibilité Wine restent à valider.

## Configuration locale (1.3.0)

Placer `gameinput2xinput.ini` à côté de la DLL de chaque jeu. Le Test Center permet de le modifier sans charger la DLL. Exemple (multimanette et surveillance autonome désactivées par défaut) :

```ini
[General]
MultiPad=false
[Hotplug]
Enabled=false
PollingInterval=100
[Logging]
Enabled=true
Level=Info
MaxFileSizeMB=5
MaxFiles=3
Console=true
```

Pour le multijoueur, passer MultiPad à true. Hotplug.Enabled=true avec MultiPad=true active le mode autonome qui conserve la DLL chargée jusqu'à la fin du processus. Les variables d'environnement documentées priment sur l'INI ; redémarrer le jeu après une modification. Les journaux sont propres à la DLL du jeu. Le Test Center ne mesure pas la latence physique. Le rapport RENNSPORT/Batocera 44 est disponible dans COMPATIBILITY.md ; les autres systèmes et modes restent à tester.
