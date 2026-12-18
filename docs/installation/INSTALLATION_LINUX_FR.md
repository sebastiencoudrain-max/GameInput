# Installation sous Linux — GameInput2XInput 1.3.0

> **Archive — moteur GameInput2XInput indépendant / historical standalone XInput guide.** Pour la version unifiée actuelle, voir [installation FR](../installer/README.md) / [current unified installation (EN)](../../unified/INSTALL.md). Les versions et commandes historiques ci-dessous sont conservées pour référence.

[English version](LINUX_INSTALLATION.md) · [Version stable](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.3.0) · [Compatibilité](../compatibility/COMPATIBILITY.md)

> Ce tutoriel utilise intentionnellement les archives et commandes de la **1.3.0 stable**. Pour la recette de la 1.5, télécharger la [RC1](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.5.0-rc1) et suivre le [protocole RC1](../compatibility/RC1_TEST_CHECKLIST_FR.md) ; ne pas utiliser les URLs 1.3.0 ci-dessous pour prétendre tester la 1.5. La validation matérielle publiée concerne la 1.3.0.

## 1. Périmètre et état des essais

GameInput2XInput est une DLL Windows partielle qui traduit les appels GameInput pris en charge en XInput. Elle se charge dans le processus du jeu Windows exécuté par Wine/Proton. Ce n'est ni un pilote Linux ni une implémentation complète de GameInput. Aucun paquet système, droit root, changement de noyau ou modification de Proton n'est nécessaire pour installer la DLL elle-même. Le jeu doit utiliser une ABI GameInput compatible et le runner doit exposer un contrôleur XInput fonctionnel.

| Système | Environnement visé | Validation de notre DLL |
|---|---|---|
| Batocera 44 | Wine/Proton, EmulationStation | RENNSPORT validé par le mainteneur, une manette à la fois |
| SteamOS / Steam Deck | Steam Proton | À tester |
| Bazzite | Steam Proton, éventuellement Lutris/Heroic | À tester |
| Nobara | Steam Proton/GE-Proton, éventuellement Lutris | À tester |
| Linux Mint / Ubuntu | Steam Proton, Wine, lanceurs tiers | À tester sur chacun |
| CachyOS | Steam Proton / Proton-CachyOS | À tester |
| ChimeraOS | Steam Proton | À tester |

Les procédures ci-dessous sont des instructions d'installation proposées, et non des résultats de recette sur les six autres cibles. Le rapport RENNSPORT ne précise pas le build exact du runner, les flags ou le checksum de la DLL testée. Les manettes USB et Bluetooth, la reconnexion, les vibrations et le multijoueur doivent être testés séparément. Ne pas utiliser cette DLL pour contourner un contrôle d'intégrité ou un anti-triche. Si le jeu n'autorise pas son remplacement, s'en tenir au diagnostic.

## 2. Préparation commune (les sept cibles)

1. Vérifier que le jeu Windows démarre avec son runner actuel sans la DLL et noter le comportement des manettes. Garder la même version du jeu, le même runner et le même préfixe pour la comparaison. Tester d'abord une manette connectée avant lancement.
2. Télécharger l'archive runtime [v1.3.0-x64.zip](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/download/v1.3.0/v1.3.0-x64.zip) ou [v1.3.0-x86.zip](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/download/v1.3.0/v1.3.0-x86.zip). Ne pas choisir une archive tools-only ou HID research. Les archives officielles contiennent déjà gameinput.dll.
3. Identifier le véritable EXE qui charge GameInput (pas nécessairement le launcher). Exécuter dans un terminal, avec le chemin réel :

~~~sh
file "/chemin/vers/jeu.exe"
~~~

PE32+ x86-64 = x64 ; PE32 Intel 80386 = x86. PE ARM/ARM64 n'est pas fourni. L'architecture du système Linux ne détermine pas celle du jeu. Si plusieurs EXE sont impliqués, identifier celui qui charge réellement GameInput via la trace de chargement.
4. Extraire l'archive dans un dossier de travail distinct, puis vérifier depuis ce dossier :

~~~sh
sha256sum -c SHA256.txt
~~~

Arrêter si une empreinte ne correspond pas. Conserver SOURCE.txt et le SHA-256 de l'archive/DLL dans le rapport. Fermer le jeu et ses processus associés.
5. Sauvegarder la DLL d'origine si elle existe, en dehors du dossier du jeu ou sous un nom unique non chargé par le jeu. Sauvegarder aussi l'INI et les options de lancement déjà présents. Copier uniquement gameinput.dll à côté de l'EXE concerné. Exemple depuis un shell Linux, après adaptation des chemins (l'usage du gestionnaire de fichiers est également possible) :

~~~sh
game="/chemin/vers/le/dossier/de/l-executable"
pkg="/chemin/vers/archive-extraite"
(
  set -e
  cd "$game"
  test -f "$pkg/gameinput.dll"
  if [ -e gameinput.dll ] || [ -L gameinput.dll ]; then
    backup="gameinput.dll.original.$(date +%Y%m%d-%H%M%S)"
    test ! -e "$backup" && test ! -L "$backup" || exit 1
    cp -pL -- gameinput.dll "$backup"
  fi
  # Ne jamais écraser une DLL cible à travers un lien symbolique.
  if [ -L gameinput.dll ]; then
    echo "DLL cible symbolique : arrêt, traiter manuellement."
    exit 1
  fi
  cp -- "$pkg/gameinput.dll" gameinput.dll
  sha256sum gameinput.dll
)
~~~

Ne pas copier dans system32, syswow64, le répertoire de Proton ou /usr/lib. Ne pas modifier une installation globale de Wine. Une DLL par jeu, sans configuration commune imposée.


## Tutoriel débutant — commandes à copier-coller

**Important :** le nom du projet est GameInput2XInput, mais les ZIP officiels 1.3.0 contiennent déjà `gameinput.dll`. Ne pas la renommer. `gameinput2xinput.dll` est le nom intermédiaire de compilation, pas le fichier à rechercher dans les releases. Le fichier INI conserve son propre nom `gameinput2xinput.ini`.

### A. Ouvrir un terminal et trouver le bon EXE

Sous KDE, ouvrir Konsole ; sous GNOME/Cinnamon, ouvrir Terminal (souvent Ctrl+Alt+T). Sur Steam Deck/Bazzite/ChimeraOS en mode jeu, passer au bureau d'abord. Sur Batocera utiliser SSH depuis un autre ordinateur (voir section Batocera). Dans Steam, Bibliothèque > clic droit sur le jeu > Gérer > Parcourir les fichiers locaux. Dans le gestionnaire de fichiers, copier le chemin absolu du véritable EXE ; s'il y a un sous-dossier Binaries/Win64, regarder dedans. Les launchers ne sont pas forcément les EXE qui chargent GameInput.

Dans le terminal, vérifier les outils :

~~~sh
for tool in bash file realpath curl unzip sha256sum mktemp; do
  command -v "$tool" || echo "Missing: $tool"
done
~~~

Si un outil manque, privilégier le téléchargement dans le navigateur, l'extraction graphique et la vérification via un outil disponible. Ne pas déverrouiller un OS immuable. Sur Mint/Ubuntu uniquement, si nécessaire et si vous êtes administrateur : `sudo apt update && sudo apt install file curl unzip`. Sur les autres systèmes ne pas installer de paquet juste pour la DLL.

Copier la commande suivante. La première ligne ouvre Bash même si votre shell habituel est Fish ; conserver ce terminal pour toutes les étapes. À l'invite, coller le chemin de l'EXE **sans guillemets**, puis Entrée. Exemple de chemin (ne pas copier si différent) : `/home/deck/.local/share/Steam/steamapps/common/MonJeu/Binaries/Win64/MonJeu.exe`.

~~~sh
bash
~~~

Une fois Bash ouvert, copier le bloc suivant :

~~~sh
read -r -p "Full path to the Windows .exe (without quotes): " EXE
if [ -f "$EXE" ]; then
  EXE="$(realpath "$EXE")"
  GAME_DIR="$(dirname "$EXE")"
  file "$EXE"
else
  unset EXE GAME_DIR
  echo "STOP: executable not found. Repeat this step."
fi
~~~

Si STOP apparaît, corriger le chemin avant de continuer. Résultat attendu : PE32+ ... x86-64 (64 bits) ou PE32 ... Intel 80386 (32 bits). Le nom MonJeu est fictif. Pour repérer les EXE depuis le dossier du jeu : `find . -type f -iname '*.exe' -print`. Ne pas choisir un installateur ou désinstallateur. Si plusieurs EXE sont possibles, utiliser la trace de chargement décrite plus bas ; le script ne peut pas identifier à lui seul quel processus appelle GameInput.

### B. Télécharger, extraire et contrôler automatiquement le ZIP officiel

Copier le bloc entier. Il choisit le ZIP à partir de l'architecture de l'EXE, contrôle l'empreinte de l'archive puis le manifeste interne. Il ne modifie aucun fichier du jeu. Si une commande échoue, arrêter et corriger l'erreur.

~~~sh
(
  set -e -o pipefail
  test -n "${EXE:-}"
  test -f "$EXE"
  case "$(file -b "$EXE")" in
    *PE32+*x86-64*) ARCH=x64 ;;
    *PE32*80386*) ARCH=x86 ;;
    *) echo "STOP: unsupported or unknown executable architecture"; exit 1 ;;
  esac
  BASE=https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/download/v1.3.0
  ZIP="v1.3.0-$ARCH.zip"
  WORK="$(mktemp -d "$HOME/gameinput2xinput-1.3.0.XXXXXX")"
  cd "$WORK"
  curl -fL --retry 2 "$BASE/$ZIP" -o "$ZIP"
  curl -fL --retry 2 "$BASE/v1.3.0-SHA256.txt" -o v1.3.0-SHA256.txt
  grep -F "  $ZIP" v1.3.0-SHA256.txt | sha256sum -c -
  unzip -q "$ZIP" -d package
  cd package
  sha256sum -c SHA256.txt
  file gameinput.dll
  printf '\nPackage ready: %s/package\n' "$WORK"
)
~~~

Résultat attendu : `v1.3.0-x64.zip: OK` (ou x86), puis `gameinput.dll: OK` et les autres fichiers vérifiés. Noter la ligne Package ready. Les ZIP sont aussi téléchargeables depuis [Releases](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.3.0). Si curl est absent, télécharger le ZIP et le fichier v1.3.0-SHA256.txt via le navigateur ; extraire dans un nouveau dossier et effectuer les mêmes contrôles avant copie.

### C. Installer uniquement gameinput.dll et sauvegarder l'original

Fermer complètement le jeu et ses launchers. Copier le bloc, puis coller le chemin Package ready à l'invite. Le bloc vérifie de nouveau le manifeste et les architectures, refuse les liens symboliques et conserve l'état initial dans un dossier de sauvegarde unique. Ne pas lancer deux fois pour le même jeu sans conserver la toute première sauvegarde.

~~~sh
read -r -p "Package directory printed above (without quotes): " PKG
(
  set -e -o pipefail
  test -n "${EXE:-}"
  test -f "$EXE"
  test -f "$PKG/gameinput.dll"
  cd "$PKG"
  sha256sum -c SHA256.txt
  case "$(file -b "$EXE")" in
    *PE32+*x86-64*) ARCH=x64 ;;
    *PE32*80386*) ARCH=x86 ;;
    *) echo "STOP: unsupported EXE"; exit 1 ;;
  esac
  case "$(file -b gameinput.dll)" in
    *PE32+*x86-64*) DLL_ARCH=x64 ;;
    *PE32*80386*) DLL_ARCH=x86 ;;
    *) echo "STOP: unsupported DLL"; exit 1 ;;
  esac
  test "$ARCH" = "$DLL_ARCH" || { echo "STOP: architecture mismatch"; exit 1; }
  PKG="$(pwd -P)"
  cd "$(dirname "$EXE")"
  if [ -L gameinput.dll ] || { [ -e gameinput.dll ] && [ ! -f gameinput.dll ]; }; then
    echo "STOP: unexpected destination type"; exit 1
  fi
  BACKUP="$(mktemp -d "$HOME/gameinput2xinput-backup.XXXXXX")"
  printf '%s\n' "$(pwd -P)" > "$BACKUP/game-directory.txt"
  if [ -f gameinput.dll ]; then
    cp -p gameinput.dll "$BACKUP/original.dll"
  else
    touch "$BACKUP/no-original"
  fi
  sha256sum "$PKG/gameinput.dll" | cut -d ' ' -f 1 > "$BACKUP/installed.sha256"
  printf 'Keep this backup directory: %s\n' "$BACKUP"
  TMP="$(mktemp .gameinput-install.XXXXXX)"
  trap 'rm -f -- "$TMP"' EXIT
  cp "$PKG/gameinput.dll" "$TMP"
  mv -f -- "$TMP" gameinput.dll
  sha256sum gameinput.dll
  echo "Installed gameinput.dll"
)
~~~

Résultat attendu : Installed gameinput.dll. Conserver le chemin de sauvegarde affiché **en dehors du jeu**. Pour voir la DLL et son empreinte : `ls -l "$GAME_DIR/gameinput.dll"` puis `sha256sum "$GAME_DIR/gameinput.dll"`. Ensuite appliquer la configuration du lanceur correspondant (sections suivantes). Ne pas lancer une commande Wine au hasard.

### D. Vérifier le chargement sous Steam

Dans les options de lancement Steam, si elles étaient vides, saisir exactement `PROTON_LOG=1 WINEDEBUG=+loaddll WINEDLLOVERRIDES="gameinput=n,b" %command%`. Si elles ne l'étaient pas, fusionner les variables et conserver le wrapper existant. Ne pas saisir cette ligne dans un terminal. Lancer puis fermer le jeu. Dans Bash :

~~~sh
find "$HOME" -maxdepth 1 -type f -name 'steam-*.log' -print
find "$HOME/.var/app/com.valvesoftware.Steam" -maxdepth 4 -type f -name 'steam-*.log' -print 2>/dev/null
read -r -p "Path to this game's steam-APPID.log: " LOG
grep -i 'gameinput\.dll' "$LOG" | tail -n 40
~~~

Si le log est ailleurs (PROTON_LOG_DIR personnalisé), utiliser ce chemin. Rechercher une ligne de chargement native avec le chemin du jeu ; builtin seul n'est pas une preuve. La forme exacte varie selon Wine. Supprimer PROTON_LOG=1 et WINEDEBUG=+loaddll après diagnostic en conservant l'override. Pour voir les journaux locaux :

~~~sh
find "$GAME_DIR" -maxdepth 1 -type f -iname '*.log' -print
~~~

Un démarrage réussi ne confirme pas à lui seul l'utilisation de la DLL. Tester A/B, sticks, LT/RT et reconnexion, puis comparer au jeu sans DLL.

### E. Désinstaller avec la sauvegarde créée en C

Fermer le jeu. Dans Bash, copier ce bloc et saisir le dossier de sauvegarde de C. Il refuse d'écraser une DLL modifiée depuis l'installation (par exemple par une mise à jour du jeu). Dans ce cas, ne pas forcer : examiner les fichiers ou utiliser la vérification officielle du jeu.

~~~sh
read -r -p "Backup directory printed at installation (without quotes): " BACKUP
(
  set -e -o pipefail
  test -n "$BACKUP"
  test -f "$BACKUP/game-directory.txt"
  test -f "$BACKUP/installed.sha256"
  BACKUP="$(realpath "$BACKUP")"
  cd "$(cat "$BACKUP/game-directory.txt")"
  test -f gameinput.dll && test ! -L gameinput.dll
  CURRENT="$(sha256sum gameinput.dll | cut -d ' ' -f 1)"
  test "$CURRENT" = "$(cat "$BACKUP/installed.sha256")" || {
    echo "STOP: DLL changed since installation; inspect manually."; exit 1;
  }
  if [ -f "$BACKUP/original.dll" ] && [ ! -e "$BACKUP/no-original" ]; then
    TMP="$(mktemp .gameinput-restore.XXXXXX)"
    trap 'rm -f -- "$TMP"' EXIT
    cp -p "$BACKUP/original.dll" "$TMP"
    mv -f -- "$TMP" gameinput.dll
  elif [ -f "$BACKUP/no-original" ] && [ ! -e "$BACKUP/original.dll" ]; then
    rm -- gameinput.dll
  else
    echo "STOP: ambiguous backup"; exit 1
  fi
  echo "Original DLL state restored"
)
~~~

Restaurer ensuite exactement les anciennes options Steam ou le fichier autorun.cmd sauvegardé, ainsi que l'INI si modifié. Ne pas effacer le préfixe ni les sauvegardes. Si vous avez fermé le terminal, rouvrir Bash et exécuter directement ce bloc ; il retrouve le dossier du jeu à partir de la sauvegarde.

## 3. Batocera 44 — EmulationStation (Windows)

Statut : seul environnement ayant fait l'objet de l'essai RENNSPORT décrit dans [COMPATIBILITY.md](../compatibility/COMPATIBILITY.md).

**Exemple concret depuis un PC du même réseau :** activer SSH dans les paramètres Services de Batocera si nécessaire, relever l'adresse IP dans les paramètres réseau. Dans PowerShell ou Terminal du PC, saisir (remplacer 192.168.1.130 par l'adresse réelle) :

~~~sh
ssh root@192.168.1.130
~~~

Accepter l'empreinte uniquement si elle correspond à votre borne et saisir le mot de passe configuré. Les commandes suivantes s'exécutent alors sur Batocera, pas sur votre PC :

~~~sh
ls -ld /userdata/roms/windows
ls -1 /userdata/roms/windows
cd /userdata/roms/windows
find . -maxdepth 2 -iname autorun.cmd -print
~~~

Exemple fictif, adapter le nom exact du dossier, puis lire son fichier :

~~~sh
cd "/userdata/roms/windows/MonJeu.pc"
cat autorun.cmd
find . -type f -iname '*.exe' -print
pwd
~~~

Utiliser le chemin réel de l'EXE trouvé pour les blocs A–C du tutoriel. Si les outils de téléchargement ne sont pas disponibles sur la borne, télécharger et vérifier le ZIP sur le PC, puis copier gameinput.dll via le partage réseau dans le dossier du vrai EXE (sauvegarder l'ancienne DLL). Depuis le dossier .pc, sauvegarder et éditer :

~~~sh
cp -p autorun.cmd "autorun.cmd.original.$(date +%Y%m%d-%H%M%S)"
nano autorun.cmd
~~~

Si nano n'est pas disponible, utiliser vi ou éditer le fichier via le partage SMB avec un éditeur texte. Dans nano : Ctrl+O, Entrée, Ctrl+X. Modifier uniquement ENV comme indiqué ci-dessous. Contrôler ensuite :

~~~sh
grep -nE '^(DIR|CMD|ENV)=' autorun.cmd
~~~

Après le lancement depuis EmulationStation, rechercher les traces :

~~~sh
grep -i 'gameinput\.dll' /userdata/system/logs/es_launch_stderr.log /userdata/system/logs/es_launch_stdout.log 2>/dev/null | tail -n 40
~~~

Pour revenir en arrière, quitter le jeu, retourner dans le dossier .pc, puis afficher les sauvegardes :

~~~sh
ls -l autorun.cmd.original.*
read -r -p "Nom exact du fichier de sauvegarde autorun.cmd : " ORIGINAL_CMD
if [ -f "$ORIGINAL_CMD" ] && [ ! -L "$ORIGINAL_CMD" ]; then
  cp -p -- "$ORIGINAL_CMD" autorun.cmd
else
  echo "STOP : sauvegarde introuvable"
fi
~~~

Choisir la sauvegarde réalisée avant cet essai, puis appliquer le bloc E pour la DLL. Ne pas supprimer le dossier .pc.

- Ouvrir le dossier du jeu sous /userdata/roms/windows/MonJeu.pc/ via F1 (gestionnaire de fichiers) ou le partage SMB share/roms/windows. Le stockage réel peut être déporté ; utiliser le dossier effectivement lancé.
- Lire autorun.cmd : les entrées DIR et CMD indiquent le répertoire et l'exécutable utilisés. Copier la DLL à côté de l'EXE GameInput, qui peut être dans un sous-dossier.
- Sauvegarder autorun.cmd. Si aucune variable WINEDLLOVERRIDES n'existe dans ENV, ajouter à l'ENV existant (ne pas créer une seconde ligne ENV concurrente). Exemple minimal pour une configuration qui n'a besoin d'aucun autre override :

~~~ini
ENV=env WINEDLLOVERRIDES="gameinput=n,b"
~~~

Si le jeu a déjà une liste d'overrides, ajouter gameinput à cette même liste, séparé par un point-virgule ; conserver les variables, DIR/CMD et le moteur graphique. Exemple historique documenté pour RENNSPORT, à utiliser seulement si les autres réglages correspondent déjà au jeu :

~~~ini
ENV=env WINEDLLOVERRIDES="winemenubuilder.exe=;dxgi,d3d8,d3d9,d3d10core,d3d11,d3d12,d3d12core=n;nvapi64,nvapi=;gameinput=n"
~~~

Ne pas généraliser cette liste à tous les jeux. n force la DLL native sans fallback ; n,b autorise ensuite la version builtin. En cas d'autre syntaxe de runner, suivre sa configuration existante. Ne pas effacer les overrides DXVK/VKD3D.

Relancer depuis EmulationStation avec le Wine/Proton habituel. Pour diagnostiquer, ajouter temporairement WINEDEBUG=+loaddll à la même ligne ENV ; consulter /userdata/system/logs/es_launch_stderr.log et es_launch_stdout.log s'ils existent. La destination peut varier selon le runner. Retirer WINEDEBUG après l'essai.

Si un service de réaffectation des manettes est actif (par exemple bluetooth_priority), le noter ; ne pas le modifier pour l'installation. Comparer les connexions Bluetooth avant/après lancement.

Référence : [Wiki Windows/WINE Batocera](https://wiki.batocera.org/systems:windows).

## 4. Procédure Steam/Proton commune

Utilisée par SteamOS, Bazzite, Nobara, Mint/Ubuntu, CachyOS et ChimeraOS. Elle ne s'applique pas à un binaire Linux natif.

1. Passer en mode bureau si nécessaire. Dans Steam, Bibliothèque > clic droit sur le jeu > Gérer > Parcourir les fichiers locaux (ou Propriétés > Fichiers installés > Parcourir). Ce chemin est préférable à une bibliothèque codée en dur : stockage interne, microSD, disque secondaire ou Flatpak peuvent différer.
2. Vérifier dans Propriétés > Compatibilité que le jeu Windows utilise Proton. Pour un titre avec build Linux native, forcer un outil de compatibilité approprié seulement si l'on souhaite réellement tester la version Windows. Conserver le runner déjà fonctionnel, noter sa version.
3. Appliquer la préparation commune. Dans Propriétés > Général > Options de lancement, sauvegarder la valeur existante. Exemple si aucun autre réglage n'est requis :

~~~sh
WINEDLLOVERRIDES="gameinput=n,b" %command%
~~~

S'il existe déjà une variable WINEDLLOVERRIDES, fusionner les valeurs, remplacer uniquement une ancienne entrée gameinput contradictoire et conserver une seule affectation. Exemple illustratif avec un autre override et un wrapper existants (ne pas les ajouter s'ils n'étaient pas nécessaires) :

~~~sh
WINEDLLOVERRIDES="dinput8=n,b;gameinput=n,b" mangohud %command%
~~~

4. Relancer le jeu depuis Steam, sans changer de préfixe. Si besoin, vérifier le chargement avec une option temporaire :

~~~sh
PROTON_LOG=1 WINEDEBUG=+loaddll WINEDLLOVERRIDES="gameinput=n,b" %command%
~~~

Adapter en conservant les autres options. Le fichier steam-APPID.log est créé dans PROTON_LOG_DIR ou généralement le dossier personnel visible du runner. Pour Flatpak, tenir compte de son environnement isolé. Rechercher gameinput.dll et le chargement native ; un chargement builtin seul n'est pas une validation. Retirer la trace après test. Une bibliothèque ou un launcher peut imposer une autre règle de chargement : ne pas installer dans le préfixe pour forcer globalement la DLL.

Référence : [Valve Proton — options de lancement et logs](https://github.com/ValveSoftware/Proton#runtime-config-options).

## 5. SteamOS / Steam Deck

Steam > Marche/arrêt > Basculer vers le bureau ; ouvrir Konsole. Exécuter A–C, puis Steam > Bibliothèque > jeu > Propriétés > Général > Options de lancement. Si ce champ était vide, coller :

~~~sh
WINEDLLOVERRIDES="gameinput=n,b" %command%
~~~
Si des options existent déjà, appliquer la fusion décrite en section 4. Fermer Propriétés, lancer le jeu, vérifier selon D et revenir en mode jeu si nécessaire. Pour annuler, appliquer E et restaurer le champ d'origine.

Statut : à tester.

- Bouton Steam > Marche/arrêt > Basculer vers le bureau. Ouvrir Steam et localiser les fichiers avec la procédure commune. Exécuter file dans Konsole ou utiliser un outil PE fiable.
- Installer la DLL et configurer les options Steam selon la section 4. Ne pas désactiver la protection du système en lecture seule et ne pas utiliser sudo.
- Revenir en mode Jeu pour lancer le titre. Noter si Steam Input est activé pour ce jeu ; comparer un changement de ce réglage séparément, sans le désactiver systématiquement. Tester les commandes intégrées puis une manette externe.

Sources : [FAQ mode bureau](https://help.steampowered.com/fr/faqs/view/671A-4453-E8D2-323C) et [guide Proton Steam Deck](https://help.steampowered.com/fr/faqs/view/7DD4-C618-182E-0E49).

## 6. Bazzite

Depuis le menu Applications, ouvrir Konsole ou Terminal. Exécuter A–C. Dans Steam, Propriétés du jeu > Général > Options de lancement, saisir si le champ était vide :

~~~sh
WINEDLLOVERRIDES="gameinput=n,b" %command%
~~~
Si des options existent déjà, appliquer la fusion décrite en section 4. Fermer Propriétés, lancer le jeu, vérifier selon D et revenir en mode jeu si nécessaire. Pour annuler, appliquer E et restaurer le champ d'origine.

Statut : à tester.

- En édition Gaming Mode, passer en mode bureau depuis le menu d'alimentation. Sur les éditions de bureau, ouvrir directement Steam.
- Repérer l'installation via Steam, appliquer les sections 2 et 4. Conserver un éventuel wrapper gamescope/mangohud déjà configuré ; ne pas modifier le système immuable.
- Pour un titre non-Steam déjà configuré dans Lutris/Heroic, utiliser la section 11 (ne pas ajouter %command% dans une variable du lanceur). Tester d'abord le mode de jeu habituel.

Sources : [Options de lancement Bazzite](https://docs.bazzite.gg/fr/Gaming/launch-options-env-variables/) et [Lanceurs](https://docs.bazzite.gg/Gaming/Game_Launchers/).

## 7. Nobara

Ouvrir Konsole ou Terminal depuis le menu Applications. Exécuter A–C ; dans Steam, Propriétés > Général > Options de lancement, coller si vide :

~~~sh
WINEDLLOVERRIDES="gameinput=n,b" %command%
~~~
Si des options existent déjà, appliquer la fusion décrite en section 4. Fermer Propriétés, lancer le jeu, vérifier selon D et revenir en mode jeu si nécessaire. Pour annuler, appliquer E et restaurer le champ d'origine.

Statut : à tester.

- Sur édition desktop, ouvrir Steam ; sur édition HTPC, passer au bureau si nécessaire. Appliquer les sections 2 et 4.
- Conserver le Proton/GE-Proton déjà sélectionné. Ne pas installer un autre runner ou des pilotes pour la seule DLL.
- Pour un jeu Lutris, configurer uniquement ce jeu selon la section 11. Tester à runner constant, puis éventuellement comparer une autre version de Proton dans un second essai.

Source : [Guide Nobara](https://wiki.nobaraproject.org/en/new-user-guide-general-guidelines).

## 8. Linux Mint / Ubuntu

Ouvrir Terminal (Ctrl+Alt+T), exécuter A–C, puis dans Steam > Propriétés > Général > Options de lancement, coller si vide :

~~~sh
WINEDLLOVERRIDES="gameinput=n,b" %command%
~~~
Si des options existent déjà, appliquer la fusion décrite en section 4. Fermer Propriétés, lancer le jeu, vérifier selon D et revenir en mode jeu si nécessaire. Pour annuler, appliquer E et restaurer le champ d'origine.

Statut : à tester séparément sur chaque distribution.

- Avec Steam déjà installé, ouvrir les fichiers du jeu et appliquer les sections 2 et 4. Une installation Steam classique ou Flatpak peut utiliser un dossier différent : privilégier Parcourir les fichiers locaux.
- Avec Wine classique ou un lanceur tiers, utiliser la section 11. Conserver le préfixe et la version de Wine qui font déjà fonctionner le jeu. Aucun paquet apt n'est requis par notre DLL elle-même ; les dépendances du runner restent à la charge de son installation normale.
- Ne pas confondre un jeu natif Linux et un EXE Windows exécuté sous Wine. Noter l'édition et la version exacte de Mint ou Ubuntu dans le rapport.

## 9. CachyOS

Ouvrir Konsole ou Terminal. Exécuter A–C (la première commande bash évite les différences de syntaxe Fish). Dans Steam > Propriétés > Général > Options de lancement, coller si vide :

~~~sh
WINEDLLOVERRIDES="gameinput=n,b" %command%
~~~
Si des options existent déjà, appliquer la fusion décrite en section 4. Fermer Propriétés, lancer le jeu, vérifier selon D et revenir en mode jeu si nécessaire. Pour annuler, appliquer E et restaurer le champ d'origine.

Statut : à tester.

- Ouvrir Steam (mode bureau sur édition handheld si nécessaire) et appliquer les sections 2 et 4.
- Si le jeu utilise déjà Proton-CachyOS, garder cette version pour le premier essai. Noter si le runner est Proton-CachyOS, sa variante SLR, Proton officiel ou GE-Proton.
- Préserver les options game-performance/gamescope déjà présentes, le cas échéant. N'installer aucun paquet gaming supplémentaire uniquement pour la DLL.

Source : [Guide gaming CachyOS](https://wiki.cachyos.org/fr/configuration/gaming/).

## 10. ChimeraOS

Passer au bureau depuis le menu Steam, ouvrir Terminal. Exécuter A–C puis Steam > Propriétés > Général > Options de lancement, coller si vide :

~~~sh
WINEDLLOVERRIDES="gameinput=n,b" %command%
~~~
Si des options existent déjà, appliquer la fusion décrite en section 4. Fermer Propriétés, lancer le jeu, vérifier selon D et revenir en mode jeu si nécessaire. Pour annuler, appliquer E et restaurer le champ d'origine.

Statut : à tester.

- Depuis l'interface Steam, passer au bureau via le menu prévu par ChimeraOS. Ouvrir Steam, repérer les fichiers du titre Windows et appliquer les sections 2 et 4.
- Revenir à la session de jeu habituelle. ChimeraOS peut gérer automatiquement certains runners et raccourcis : vérifier que les options ajoutées restent présentes après le retour à l'interface de jeu.
- Pour les jeux non-Steam importés via Chimera, utiliser la méthode Steam uniquement si le raccourci lance un véritable EXE via Proton et accepte les options de lancement. Sinon, respecter le lanceur qui gère le jeu. Ne pas remonter le système en écriture pour installer la DLL.

Sources : [Getting Started](https://github.com/ChimeraOS/chimeraos/wiki/Getting-Started) et [FAQ ChimeraOS](https://github.com/ChimeraOS/chimeraos/wiki/FAQ).

## 11. Jeux hors Steam : lanceurs tiers et Wine

Après la préparation commune, ajouter la variable WINEDLLOVERRIDES avec la valeur gameinput=n,b dans les réglages **du jeu**. Fusionner avec les overrides existants. Ne pas écrire %command% dans la valeur. Les noms de menus varient suivant les versions.

| Lanceur | Emplacement indicatif |
|---|---|
| Lutris | Clic droit jeu > Configurer > Options système > Variables d'environnement |
| Heroic | Paramètres du jeu > Avancé > Variables d'environnement |
| Bottles | Configuration du programme ou de la bouteille dédiée > variables d'environnement/overrides ; éviter une bouteille partagée entre plusieurs jeux |
| UMU | Ajouter la variable dans le script/lanceur UMU existant, conserver GAMEID, PROTONPATH, WINEPREFIX et l'exécutable |
| Wine classique | Depuis le dossier de l'EXE, utiliser le préfixe Wine existant |

**Exemple de saisie dans Lutris/Heroic :** cliquer sur Ajouter une variable, entrer WINEDLLOVERRIDES dans Nom/Key et gameinput=n,b dans Valeur/Value (sans guillemets). Enregistrer, fermer les paramètres et lancer depuis le même lanceur. Pour diagnostiquer ajouter une seconde variable WINEDEBUG de valeur +loaddll ; retirer ensuite cette seconde variable. Si WINEDLLOVERRIDES existait déjà, éditer sa valeur au lieu de créer un doublon.

Exemple Wine classique seulement :

~~~sh
cd "/chemin/vers/le/dossier/de/l-executable"
WINEPREFIX="/chemin/vers/prefixe-existant" WINEDLLOVERRIDES="gameinput=n,b" wine jeu.exe
~~~

Ce n'est pas une commande générique pour Proton ou UMU. Ne jamais substituer le Wine système à un préfixe Proton ni réinitialiser ce dernier. Si le lanceur possède déjà des overrides, les conserver. Pour Heroic, voir [variables d'environnement](https://github.com/Heroic-Games-Launcher/HeroicGamesLauncher/wiki/Environment-Variables). Les chemins doivent être accessibles au lanceur, y compris dans son bac à sable Flatpak.

## 12. Configuration facultative, commune aux sept cibles

La 1.3.0 utilise une configuration locale à côté de la DLL. L'INI est facultatif. Pour un premier essai conserver le mode historique par défaut (une manette virtuelle). Exemple gameinput2xinput.ini :

~~~ini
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
~~~

Les valeurs d'environnement prévalent sur l'INI ; redémarrer après modification. MultiPad=true est une option expérimentée en CI (jusqu'à quatre slots XInput) ; le multijoueur physique n'est pas validé. Hotplug.Enabled=true avec MultiPad=true active le mode autonome, qui garde la DLL chargée jusqu'à la fin du processus. Ne pas activer les deux options d'emblée pour un jeu non testé. Les journaux 1.3.0 se trouvent auprès de la DLL, sous réserve d'accès en écriture. Si le fichier est absent, vérifier l'INI, GAMEINPUT2XINPUT_LOG et le chargement natif. Aucun backend HID de secours n'est inclus dans la stable.

## 13. Vérification, dépannage et désinstallation

- Vérifier le chargement natif avec les logs du runner, l'empreinte de gameinput.dll et le journal local. Un jeu démarré ne prouve pas qu'il utilise notre DLL. Comparer sans/avec DLL, une manette à la fois : A/B, sticks, LT/RT, croix, puis vibrations et reconnexion. Tester Bluetooth avant et après démarrage séparément.
- Si le jeu ne démarre plus : architecture PE, emplacement réel de l'EXE, ABI GameInput, overrides existants. Si XInput ne fonctionne pas dans le même runner, la DLL stable ne peut pas produire les entrées manquantes. Ne pas modifier le système ou les protections du jeu pour tenter de les contourner.
- Pour revenir à l'état initial, quitter tous les processus du jeu, retirer uniquement la DLL installée pour l'essai et restaurer la sauvegarde exacte si une DLL existait. Restaurer les options de lancement/autorun.cmd/variables d'origine et l'ancien INI, ou retirer celui créé pour le test. Ne pas supprimer le préfixe, les sauvegardes ni les données utilisateur. Une mise à jour ou vérification Steam peut modifier les fichiers du jeu : vérifier la DLL avant de refaire un essai.
- Publier un résultat (réussi, partiel ou échoué) dans les [Issues GitHub](https://github.com/sebastiencoudrain-max/gameinput2xinput/issues/new) avec le [modèle de rapport](../compatibility/COMPATIBILITY.md). Préciser distribution/version, Steam natif/Flatpak ou lanceur, runner exact, jeu/version, architecture et SHA-256, manette et transport, Steam Input, service de réaffectation, résultat avant/après, trace native et retour arrière. Masquer chemins privés, identifiants et numéros de série.

Dernière révision documentaire : 15 décembre 2026. Aucune nouvelle validation matérielle n'est revendiquée par ce guide.
