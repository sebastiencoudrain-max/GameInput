# GameInput2SDL3 — protocole de recette POC 0.2.0

Objectif : distinguer absence de périphérique SDL, joystick non mappé, échec d'ouverture et périphérique mappé mais entrées non observées. Cette sonde est autonome, pas une DLL de jeu. Aucun changement de configuration globale, driver, mapping ou préfixe de jeu.

## Windows

Extraire l'archive x64 (ou x86 si nécessaire) dans un nouveau dossier, conserver SDL3.dll à côté de l'exécutable. Ouvrir PowerShell dans ce dossier.

```powershell
.\gameinput2sdl3_poc.exe --selftest
.\gameinput2sdl3_poc.exe --diagnose 90 | Tee-Object -FilePath sdl3-windows.txt
$LASTEXITCODE
```

La commande --watch 60 conserve le détail de chaque snapshot modifié. --diagnose produit uniquement les événements de connexion, les inventaires et la synthèse de couverture. Ne pas utiliser --rumble-test si le matériel n'est pas accessible ; ce test facultatif demande exactement une manette.

## Wine / Proton / Batocera

Même package Windows et mêmes manettes, avec un préfixe de test séparé. Noter manuellement distribution, version de runner, mode USB/BT, mode firmware GP2040-CE (si utilisé), présence Steam Input ou virtualisation et jeu de comparaison. Un export Wine n'identifie pas la distribution ni le runner exact.

Dans Batocera, identifier le runner réellement installé (ne pas supposer que le nom et le chemin sont identiques à d'autres distributions) :

```sh
find /usr/wine -type f \( -name wine -o -name wine64 \) -print 2>/dev/null
```

Depuis le dossier contenant le POC extrait, adapter WINE_BIN au runner effectivement utilisé par les jeux ; le lancement direct de Wine n'est pas nécessairement équivalent au lanceur Proton complet.

```sh
WINE_BIN='/chemin/reel/vers/wine64'
WINEPREFIX=/userdata/system/gameinput2sdl3-test-prefix "$WINE_BIN" --version
WINEPREFIX=/userdata/system/gameinput2sdl3-test-prefix "$WINE_BIN" "$PWD/gameinput2sdl3_poc.exe" --diagnose 90 > sdl3-batocera.txt 2>&1
rc=$?
cat sdl3-batocera.txt
echo "exit=$rc"
```

Si le lanceur UMU est déjà configuré sur la machine, préférer le même Proton que le jeu dans un préfixe séparé :

```sh
WINEPREFIX="$HOME/.local/share/gameinput2sdl3-poc-prefix" PROTONPATH="/chemin/reel/vers/GE-Proton" umu-run "$PWD/gameinput2sdl3_poc.exe" --diagnose 90
```

Ne pas installer la sonde comme gameinput.dll ; ne pas supprimer ou modifier les préfixes des jeux. Si le runner direct nécessite des variables/bibliothèques de son lanceur, utiliser le lanceur normal en mode de test, noter l'écart et ne pas assimiler un échec de démarrage à un échec de SDL.

## Recette reproductible

1. Un pad USB : exécuter --diagnose 90, parcourir les 14 boutons standard, D-pad, sticks complets et gâchettes. Observer les extrêmes, relâcher au neutre.
2. Un pad BT : répéter ; si le transport est unknown, noter le transport réel manuellement. Aucun identifiant persistant n'est déduit.
3. Deux pads, idéalement même modèle : alterner les commandes, observer chaque génération séparément. La synthèse ne démontre pas à elle seule une isolation physique ; vérifier que seul le pad manipulé change.
4. Débrancher/rebrancher pendant le diagnostic. Refaire une partie des commandes : nouvelles générations et anciennes historiques.
5. GP2040-CE : documenter le mode et vérifier le D-pad et le mapping des boutons. Un joystick visible mais non mappé indique une piste SDL ; ne pas inventer de mapping universel.
6. Vibration volontaire sur un seul pad avec --rumble-test. Noter séparément l'acceptation SDL et la sensation des moteurs. Aucun test physique automatique.

## Interprétation et retour

| Champ | Sens |
|---|---|
| ENV / HINT | Contexte visible par le processus ; pas une preuve du backend réel |
| INVENTORY | Nombre de joysticks exposés à SDL, mappés/non mappés, ouverts |
| JOYSTICK | Métadonnées modèle et ID de session, pas identité persistante |
| COVERAGE | Nombre de snapshots modifiés (inclut le premier), masque boutons vus et transitions observées, min/max normalisés |
| SUMMARY | Arrivées (incluent l'inventaire initial), départs observés, maximum simultané, générations et pertes d'inventaire |
| exit 0 | Collecte terminée sans perte signalée ; même si aucun gamepad |
| exit 1 / 2 | Erreur fatale / commande invalide ou collecte incomplète |

Le polling différé peut manquer des transitions très courtes ; les données ne constituent pas une mesure de latence. L'inventaire global des joysticks est observé à environ une seconde et lors des changements de topologie mappée. Des joysticks brièvement connectés peuvent être manqués. Les valeurs observées ne sont pas un verdict PASS/FAIL physique. Limite 64 joysticks par inventaire, 16 gamepads ouverts et 128 générations de couverture. Une sortie "no-mapped-gamepad" peut signifier aucun joystick ou seulement des joysticks non mappés ; regarder INVENTORY.

Conserver les rapports texte et BUILD_INFO.txt ; retirer tout nom personnalisé ou information privée avant de les partager. Comparer à GameInput2XInput sous les mêmes conditions (nombre de pads, boutons, axes, hotplug et vibration), sans conclure que les ID SDL sont les indices XInput. Noter PASS / FAIL / NON TESTÉ par action réellement effectuée.


## POC 0.5.0 : probe DLL isolé (avant toute recette jeu)

Dans le dossier extrait x64 ou x86 correspondant au runner, lancer d'abord sous Windows puis avec le même runner Proton en préfixe de laboratoire indépendant :

```powershell
.\gameinput_dll_probe.exe
.\gameinput_dll_probe.exe --hardware
```

```sh
WINEPREFIX="$HOME/.local/share/gameinput2sdl3-poc-prefix" PROTONPATH="/chemin/reel/vers/GE-Proton" umu-run "$PWD/gameinput_dll_probe.exe"
WINEPREFIX="$HOME/.local/share/gameinput2sdl3-poc-prefix" PROTONPATH="/chemin/reel/vers/GE-Proton" umu-run "$PWD/gameinput_dll_probe.exe" --hardware
```

Déconnecter les autres manettes pour le probe virtuel (sinon il refuse le fixture ambigu). Le premier mode valide le journal, les callbacks et la déconnexion virtuels, pas un jeu réel. Le mode hardware n'envoie aucune vibration ni ne valide une manipulation physique. Garder les sorties et BUILD_INFO.txt ; en cas d'échec, noter l'étape et le HRESULT. La DLL 0.5 demeure un banc de laboratoire, ne pas installer dans RENNSPORT.

## POC 0.6.0 : modes autonomes en banc isolé

```powershell
.\gameinput_autonomous_probe.exe
.\gameinput_autonomous_probe.exe --shared
```

Sous Proton, ouvrir un préfixe de laboratoire indépendant avec le même runner que le jeu, depuis le répertoire du package :

```sh
WINEPREFIX="$HOME/.local/share/gameinput2sdl3-poc-prefix" PROTONPATH="/chemin/reel/vers/GE-Proton" umu-run "$PWD/gameinput_autonomous_probe.exe"
WINEPREFIX="$HOME/.local/share/gameinput2sdl3-poc-prefix" PROTONPATH="/chemin/reel/vers/GE-Proton" umu-run "$PWD/gameinput_autonomous_probe.exe" --shared
```

Le probe crée ses propres joysticks virtuels et sélectionne leur ID exact. Déconnecter les autres manettes ; ne pas exécuter dans le processus du jeu. Relever les marqueurs `SDL autonomous SDK v0/v1 PASS`, `Official SDK v1 autonomous callback/reentrant read PASS` et, en partagé, `SDL shared-owner lifecycle PASS`. Conserver les rapports, HRESULT et BUILD_INFO.txt. Un PASS virtuel n'est pas une validation physique ni un PASS RENNSPORT.
