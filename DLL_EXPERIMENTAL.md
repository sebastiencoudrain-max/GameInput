# GameInput2SDL3 0.7.0 — DLL expérimentale

**Première candidate de recette RENNSPORT, non validée en jeu.** Utiliser les probes en laboratoire, puis le [guide RENNSPORT](RENNSPORT_TEST_FR.md) uniquement pour un essai autorisé hors ligne. Ne pas modifier le préfixe/système ni la RC1. Cette prérelease livre la sonde autonome précédente, gameinput.dll et un client SDK indépendant de test. L'export GameInputCreate exige explicitement GAMEINPUT2SDL3_EXPERIMENTAL=1 ; le client fixe lui-même cette variable dans son processus de test, pas globalement.

Dans un répertoire extrait dédié, SDL3.dll à côté des exécutables et de gameinput.dll :

```powershell
.\gameinput_dll_probe.exe
.\gameinput_dll_probe.exe --hardware
.\gameinput_autonomous_probe.exe
.\gameinput_autonomous_probe.exe --shared
```

Le premier test utilise un joystick virtuel SDL ; il refuse de transmettre des vibrations si le périphérique lu ne correspond pas au fixture créé (ID exact, VID/PID). Déconnecter les autres manettes pour cette simulation. Le second exécute seulement la détection et lecture du premier gamepad physique ; aucune vibration. Ne pas confondre une absence de gamepad avec un test PASS. Pour plusieurs manettes, utiliser la sonde autonome `--diagnose 90`.

## Contrat et limites

- ABI v0 historique et vues v1 compilées contre Microsoft.GameInput 4.1.324 archivé ; clients indépendants v0/v1, QI et références partagées. Aucun cast de structure/vtable entre versions, v2+ non annoncées.
- GameInputCreate, GetCurrentTimestamp, GetCurrentReading, FindDeviceFromId, IUnknown, métadonnées et lecture gamepad immuable. Lecture sans filtre : dernière observation conservée parmi les générations connectées. IDs de session, pas d'identité physique permanente. Périphérique déconnecté : erreur ; lecture retenue reste immutable.
- Quatre canaux séparés selon capacités SDL, impulsion bornée à 250 ms, arrêt explicite ; pas de maintien autonome. GetDeviceStatus est la dernière topologie observée.
- Journal global borné à 512 changements observés, triés par ordre de publication. GetNextReading / GetPreviousReading (v0/v1) fonctionnent dans ce journal, avec filtre optionnel par génération ; référence évincée ou étrangère : REFERENCE_READING_TOO_OLD. GetTemporalReading v0 retourne la dernière observation retenue du device à la date ou avant celle-ci, sans interpolation ni garantie de capture exhaustive ; timestamp futur ou observation absente : erreur explicite. Les lectures retenues par le client restent immuables après éviction ou déconnexion.
- Callbacks de lecture et de topologie v0/v1 : filtre de device / gamepad, statut, énumération bloquante ou différée au prochain pompage, ou sans inventaire initial. Les callbacks de lecture sont émis uniquement sur changement observé, seuil analogique v0 zéro seulement (non-zéro E_NOTIMPL). Stop/Unregister sont sérialisés sur le propriétaire en mode autonome ; unregister de son propre callback en cours arrête le token mais retourne false, à retenter après retour. Registre borné à 128 tokens, libérer les tokens et contextes explicitement. Les callbacks sont livrés sans verrou de la DLL, sur le propriétaire, avec réentrance en lecture sur le frame déjà commis. Enregistrement, pump récursif et shutdown pendant callback refusés. Pas de garantie de capture de transitions entre polls ni de conformité complète.
- Raw, FFB, focus, boutons système, clavier, dispatcher et autres API non couvertes restent non implémentés. Retour explicite E_NOTIMPL lorsque possible ; pas de faux périphérique ou fausse réussite.
- Usages gamepad uniquement, aucune prise en charge souris/clavier/volant ni de l'ABI complète.

## Cycle de vie et modes du POC 0.6

Le premier GameInputCreate et GameInputSDL3Shutdown doivent être appelés sur le même thread principal de l'hôte, hors DllMain/loader lock. Pas de fermeture automatique depuis Release ou DllMain. Le mode est fixé lors de la première création :

| Variable processus | Valeur | Comportement |
|---|---|---|
| GAMEINPUT2SDL3_EXPERIMENTAL | 1 | Opt-in obligatoire |
| GAMEINPUT2SDL3_AUTONOMOUS | 1 | Propriétaire worker, pompage périodique cible 8 ms hors charge ; sinon mode manuel 0.5 |
| GAMEINPUT2SDL3_SHARE_SDL | 1 | Autorise uniquement une SDL déjà initialisée avec GAMEPAD actif sur le thread principal ; sinon refus par défaut |

Les probes règlent eux-mêmes les variables : ne rien configurer globalement. `gameinput_dll_probe.exe` conserve le mode manuel ; `gameinput_autonomous_probe.exe` est le banc autonome, avec ou sans `--shared` (processus distincts). Ne pas laisser de manettes physiques connectées pendant les fixtures virtuels ; leur identité est vérifiée avant tout envoi de vibration.

- Mode manuel : appels de backend sur le thread d'initialisation uniquement, sinon RPC_E_WRONG_THREAD. GameInputSDL3Pump et lectures déclenchent un scan. 
- Mode autonome : InitSubSystem sur thread principal, construction/fermeture du backend et InputSession sur worker. Les appels COM pris en charge passent par une file synchrone bornée (128 demandes), sans verrou de file pendant l'exécution ou les callbacks ; saturation signale ERROR_BUSY pour les appels HRESULT. Rumble de démarrage (API void) peut être refusé silencieusement en saturation ; arrêt/Stop/Unregister attendent une place. Les callbacks tournent sur worker, y compris énumération bloquante. Les lectures réentrantes utilisent le frame commis. L'intervalle de 8 ms est une cible hors charge, pas une latence mesurée ni une garantie de cadence.
- Les appels synchrones attendent la fin de leur demande ; pas d'abandon d'une commande référençant un buffer du client. Ne pas faire attendre un callback sur un autre thread qui appelle GameInput, ni appeler GameInput sous un verrou SDL/jeu dont le worker a besoin. Le paramètre de timeout Unregister v0 n'est pas encore implémenté ; l'annulation est coopérative, pas d'interruption forcée d'un callback bloqué. Arrêter/désinscrire les callbacks avant de libérer leurs contextes, même si la dernière Release essaie d'annuler son scope. 
- SDL partagé : uniquement la même instance SDL3.dll à laquelle la DLL est liée et dont GAMEPAD est déjà actif ; une référence InitSubSystem GAMEPAD est acquise, puis relâchée après arrêt du worker. Pas de SDL_Quit global, pas de SDL_PollEvent ni purge de file, pas de changement de hints globaux. Le probe `--shared` maintient une référence hôte, un joystick virtuel et un événement personnalisé avant/après shutdown ; cette simulation n'établit pas la coexistence avec toutes les configurations SDL du jeu. L'hôte doit garantir que SDL reste initialisée et ne quitte pas pendant nos appels ; une SDL statiquement liée ou une autre SDL.dll n'est pas détectée.
- Shutdown explicite : fermer l'admission, terminer les demandes acceptées, arrêter les sorties émises par le backend, libérer handles/journal/registre sur propriétaire, joindre le worker puis SDL_QuitSubSystem sur thread initial. Pas de verrou factory pendant attente/join. Le module et un petit contexte fermé restent épinglés jusqu'à fin du processus ; re-factory refusée. Les lectures retenues restent immuables. Pas de déchargement/rechargement garanti.

## Validation et limites

Les tests virtuels SDK indépendants couvrent callbacks autonomes, lecture réentrante, 1200 lectures/recherches depuis six clients, passage de commandes de rumble, fermeture owner et conservation du SDL externe/événement. Les suites 0.5 restent exécutées. La prérelease reste **un banc de laboratoire** : pas de recette Wine/Proton, manettes physiques ou RENNSPORT établie. Aucun déploiement en jeu avant essai isolé Proton et validation du modèle de verrouillage, du démarrage sur thread principal, du shutdown et des besoins réels de l'API du jeu.


## Profil game-test 0.7

`gameinput-sdl3.ini` à côté de la DLL active explicitement le mode autonome, cache de lectures depuis le frame commis (échec si absence ou cache >500 ms), sorties coalescées par génération et annulation de callback avec attente bornée à 1 seconde (auto-annulation sans attente). Une vibration de démarrage en file plus de 100 ms est rejetée ; la durée de pulsation est 250 ms maximum. Les probes historiques spécifient une variable EXPERIMENTAL=0/1 et passent outre l'INI, le probe `--game-test` utilise réellement le fichier INI. Le journal borné 256 KiB est créé à côté de la DLL, nommé gameinput-sdl3-<PID>.log : startup, statut SDL, topologie, erreurs, compteur d'accès, callbacks, interfaces non reconnues (sans numéros de série ni états de boutons).

Le mode game-test ne nécessite pas que le jeu connaisse GameInputSDL3Shutdown : le module/worker restent épinglés jusqu'à la fin du processus, sans fermeture dans DllMain. Dernière Release annule les inscriptions de son scope sans attendre une invocation en cours, le client doit désinscrire avec succès avant de libérer ses données. Fin processus testée par probe ; pas de déchargement/rechargement à chaud. Initialisation SDL sur premier appelant supposé thread principal ; partage désactivé par défaut. L'enregistrement de callback est encore synchrone sur owner ; éviter les attentes/verrous externes. Le timeout v0 est borné et retourne false si callback encore actif. Avec un callback bloqué, le cache expire : aucun faux état frais. Ne pas utiliser pour contourner un contrôle d'intégrité/anti-cheat.
