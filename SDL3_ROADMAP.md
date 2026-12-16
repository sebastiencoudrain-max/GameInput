# GameInput2SDL3 — roadmap expérimentale

La branche `gameinput2sdl3` part d'une ancienne base XInput (historique conservé, non publiée comme SDL3). Le POC 0.1.0 implémente un **exécutable autonome** à partir des concepts vérifiés sur les branches GameInput2XInput, GameInput2HID et GameInput2SteamInput. Ne pas fusionner la branche dans la stable ni modifier la release 1.5 RC1.

| Jalon | Objectif | État |
|---|---|---|
| POC 0.1.0 | Pin SDL3 3.4.22, portable mapping, inventory/SDL instance IDs, snapshot, 4 moteurs optionnels, CLI list/watch/rumble/selftest | Implémenté ; CI x86/x64, SDK hash et selftest virtuel réussis. Publication automatique en prérelease versionnée, jamais Latest, après réussite des deux architectures. Recette réelle à faire. |
| POC 0.2 | Recette physique Windows puis même runner Wine/Proton/Batocera ; comparer GameInput2XInput et SDL3 (USB, BT, manettes identiques, encoders GP2040-CE) | Sonde 0.2.0 publiée, rapport de couverture et inventaire mappé/non mappé ; recette sur runner et matériel à faire. Voir [protocole](POC_RECETTE.md). |
| POC 0.3 | Contrat de backend injectable ; adapter les vues GameInput v0/v1 et lifetime de 1.5 sans supposer la stabilité des IDs physiques ; gestion des threads, SDL_Init/SDL_Quit sur thread approprié et coexistence éventuelle avec SDL du jeu | Contrat portable 0.3.0, adaptateur SDL réel, tests du cycle de session et du routage ; plan de projection v0/v1 et de coexistence, ABI COM/SDK indépendant à faire. Voir [contrat](SDL3_BACKEND_CONTRACT.md). |
| POC 0.4 | Premier gameinput.dll expérimental, ABI SDK indépendante x86/x64, erreurs et fallback explicites ; aucun partage de profils ambigu | Première DLL de laboratoire v0/v1, lecture courante et rumble, vérification clients SDK indépendants ; callbacks/historique, coexistence, recette Proton et jeu encore à faire. Voir [limites](DLL_EXPERIMENTAL.md). |
| POC 0.5 | Journal borné et callbacks SDK v0/v1, test de stress virtuel, pompage explicite et gates avant essai jeu | Implémentation de laboratoire ; recette réelle non exécutée. Voir [DLL](DLL_EXPERIMENTAL.md). |
| POC 0.6 | Worker optionnel, accès COM sérialisés, shutdown et partage explicite de la même SDL3.dll | Implémentation de laboratoire, tests indépendants exclusif/partagé et concurrence ; recette Proton/jeu non effectuée. |
| POC 0.7 (proposé) | Recette autonome et DLL isolée sous Proton puis gates RENNSPORT/Batocera (cycle de vie réel, verrous, multi, hotplug et moteurs si supportés) | À faire ; ne pas installer la DLL de laboratoire dans un jeu avant validation des gates. |

### Leçons réutilisées

- XInput 1.5 : normalisation asymétrique des endpoints, publication de snapshots immuables par valeur, numéros de séquence et générations, absence d'écriture sur périphérique perdu.
- HID : ne jamais assimiler VID/PID ou nom à une identité physique ; SDL instance ID est seulement une identité de connexion, collision/duplicats ne doivent pas réattribuer un profil.
- Steam Input : 4 canaux séparés, refus des canaux non supportés, aucune vibration implicite ; vérifier les réponses physiques.
- SDK Microsoft : les 14 bits GameInput et le layout GameInputGamepadState sont vérifiés par un client de compilation indépendant ; aucune déclaration de conformité COM ou de compatibilité physique.

Références : [SDL3 Gamepad](https://wiki.libsdl.org/SDL3/CategoryGamepad), [SDL_InitSubSystem](https://wiki.libsdl.org/SDL3/SDL_InitSubSystem), [SDL_AttachVirtualJoystick](https://wiki.libsdl.org/SDL3/SDL_AttachVirtualJoystick), [SDL3 release 3.4.22](https://github.com/libsdl-org/SDL/releases/tag/release-3.4.22).
