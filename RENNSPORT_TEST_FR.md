# RENNSPORT — essai SDL3 POC 0.7.0 (non validé)

Cette version est indépendante de XInput. Elle cible le premier essai contrôlé, avec le même runner Proton et le même préfixe que votre essai XInput de référence. **Uniquement dans une installation autorisée à charger une DLL de compatibilité, en mode hors ligne. Si le jeu refuse ce type de DLL, ne pas contourner le refus.** Aucun fichier système, pilote, anti-cheat ou sauvegarde de jeu à modifier.

### 1. Vérifications avant copie

Télécharger l'archive x64 si l'exécutable réel de RENNSPORT est PE32+ x86-64, sinon x86. Sous Batocera, `file "/chemin/vers/RENNSPORT.exe"`. Décompresser dans un répertoire séparé. Depuis ce répertoire :
```sh
sha256sum -c SHA256SUMS.txt
```
Si possible, avant tout essai jeu, exécuter `gameinput_autonomous_probe.exe --game-test` avec le runner de test (aucune autre manette connectée) ; le test utilise une fixture virtuelle. `gameinput_dll_probe.exe --hardware` détecte aussi les manettes sans vibration, en mode manuel. 

### 2. Installation locale et réversible (jeu complètement fermé)

Adapter les deux chemins. Le dossier cible doit être **celui du vrai EXE qui charge GameInput**, pas nécessairement la racine .pc. La sauvegarde ci-dessous refuse un dossier de sauvegarde déjà existant et toute SDL3.dll différente de notre version. Ne jamais écraser une SDL3.dll livrée par le jeu.
```sh
SRC="/chemin/vers/archive-extraite"
JEU="/chemin/vers/dossier-du-vrai-exe"
(
  set -e
  [ -f "$SRC/gameinput.dll" ] && [ -f "$SRC/SDL3.dll" ] && [ -f "$SRC/gameinput-sdl3.ini" ]
  cd "$JEU"
  if [ -e SDL3.dll ] && ! cmp -s SDL3.dll "$SRC/SDL3.dll"; then
    echo "SDL3.dll existante différente : arrêter ici, ne pas écraser"; exit 1
  fi
  mkdir .gameinput-sdl3-0.7-backup
  for f in gameinput.dll SDL3.dll gameinput-sdl3.ini; do
    if [ -e "$f" ]; then cp -p "$f" ".gameinput-sdl3-0.7-backup/$f"; else touch ".gameinput-sdl3-0.7-backup/$f.absent"; fi
  done
  cp "$SRC/gameinput.dll" "$SRC/SDL3.dll" "$SRC/gameinput-sdl3.ini" .
)
```

Sous Batocera, garder **les overrides graphiques et tous les autres réglages de la ligne ENV de votre autorun.cmd**. Le paramètre déjà utilisé en 1.3, `gameinput=n` dans WINEDLLOVERRIDES, doit rester. Si le runner ne charge pas la DLL locale, vérifier la trace de chargement ; ne pas remplacer de DLL système ou contourner une interdiction. Sur Steam, option de lancement si aucun autre override requis : `WINEDLLOVERRIDES="gameinput=n" %command%`. Si des overrides existent, ajouter/remplacer uniquement l'entrée gameinput. Retirer une éventuelle variable GAMEINPUT2SDL3_EXPERIMENTAL de ce profil de lancement : elle est réservée aux probes et a priorité sur l'INI.

### 3. Essai

D'abord une seule manette Xbox connectée. Vérifier démarrage, menu, direction, accélérateur/frein, boutons. Ensuite, si tout fonctionne, tester changement de manette, déconnexion/reconnexion et vibrations en jeu. Quitter en cas de problème. Ne pas tester en multijoueur en ligne. Les moteurs sont bornés et indépendants seulement si le backend les expose ; aucun résultat physique revendiqué.
Le fichier `gameinput-sdl3-<PID>.log` est à côté de la DLL. Joindre son contenu et les dernières lignes de `/userdata/system/logs/es_launch_stderr.log`. Chercher GameInputCreate success, connect VID/PID, heartbeat, QueryInterface unsupported, refus SDL. Si aucun log : mauvais dossier/chargement, permissions ou DLL dépendante non trouvée. Si SDL3 est déjà initialisée, ne pas activer automatiquement ShareSDL : commencer par le mode exclusif et nous transmettre le log.

### 4. Restaurer la version précédente

Jeu fermé. Exécuter dans le même dossier que lors de l'installation ; ne pas faire si vous avez modifié ces fichiers depuis la sauvegarde.
```sh
cd "$JEU"
(
  set -e
  [ -d .gameinput-sdl3-0.7-backup ]
  for f in gameinput.dll SDL3.dll gameinput-sdl3.ini; do
    [ -f ".gameinput-sdl3-0.7-backup/$f" ] || [ -f ".gameinput-sdl3-0.7-backup/$f.absent" ] || exit 1
  done
  for f in gameinput.dll SDL3.dll gameinput-sdl3.ini; do
    if [ -f ".gameinput-sdl3-0.7-backup/$f" ]; then
      cp -p ".gameinput-sdl3-0.7-backup/$f" "$f"
    else
      rm -f "$f"
    fi
  done
  echo "Restauration terminée ; sauvegarde conservée."
)
```
Remettre aussi la ligne ENV initiale si elle a été modifiée. Ne pas effacer de préfixe ni de sauvegarde du jeu.
