# GameInput2SDL3 0.5.0 — DLL expérimentale

**Usage isolé de laboratoire uniquement. Ne pas remplacer gameinput.dll d'un jeu ou la 1.5 RC1.** Cette prérelease livre la sonde autonome précédente, gameinput.dll et un client SDK indépendant de test. L'export GameInputCreate exige explicitement GAMEINPUT2SDL3_EXPERIMENTAL=1 ; le client fixe lui-même cette variable dans son processus de test, pas globalement.

Dans un répertoire extrait dédié, SDL3.dll à côté des exécutables et de gameinput.dll :

```powershell
.\gameinput_dll_probe.exe
.\gameinput_dll_probe.exe --hardware
```

Le premier test utilise un joystick virtuel SDL ; il refuse de transmettre des vibrations si le périphérique lu ne correspond pas au fixture créé (ID exact, VID/PID). Déconnecter les autres manettes pour cette simulation. Le second exécute seulement la détection et lecture du premier gamepad physique ; aucune vibration. Ne pas confondre une absence de gamepad avec un test PASS. Pour plusieurs manettes, utiliser la sonde autonome `--diagnose 90`.

## Contrat et limites

- ABI v0 historique et vues v1 compilées contre Microsoft.GameInput 4.1.324 archivé ; clients indépendants v0/v1, QI et références partagées. Aucun cast de structure/vtable entre versions, v2+ non annoncées.
- GameInputCreate, GetCurrentTimestamp, GetCurrentReading, FindDeviceFromId, IUnknown, métadonnées et lecture gamepad immuable. Lecture sans filtre : dernière observation conservée parmi les générations connectées. IDs de session, pas d'identité physique permanente. Périphérique déconnecté : erreur ; lecture retenue reste immutable.
- Quatre canaux séparés selon capacités SDL, impulsion bornée à 250 ms, arrêt explicite ; pas de maintien autonome. GetDeviceStatus est la dernière topologie observée, non un polling autonome.
- Journal global borné à 512 changements observés, triés par ordre de publication. GetNextReading / GetPreviousReading (v0/v1) fonctionnent dans ce journal, avec filtre optionnel par génération ; référence évincée ou étrangère : REFERENCE_READING_TOO_OLD. GetTemporalReading v0 retourne la dernière observation retenue du device à la date ou avant celle-ci, sans interpolation ni garantie de capture exhaustive ; timestamp futur ou observation absente : erreur explicite. Les lectures retenues par le client restent immuables après éviction ou déconnexion.
- Callbacks de lecture et de topologie v0/v1 : filtre de device / gamepad, statut, énumération bloquante ou différée au prochain pompage, ou sans inventaire initial. Les callbacks de lecture sont émis uniquement sur changement observé, seuil analogique v0 zéro seulement (non-zéro E_NOTIMPL). Stop/Unregister sur thread propriétaire ; unregister en cours d'exécution arrête le token mais retourne false, à retenter après retour. Registre borné à 128 tokens, libérer les tokens et contextes explicitement. Les callbacks sont livrés sans verrou de la DLL, sur le thread qui pompe, avec réentrance en lecture sur le frame déjà commis. Enregistrement et shutdown pendant un callback refusés. Aucun callback autonome, capture de transitions entre polls ou conformité complète revendiquée.
- Raw, FFB, focus, boutons système, clavier, dispatcher et autres API non couvertes restent non implémentés. Retour explicite E_NOTIMPL lorsque possible ; pas de faux périphérique ou fausse réussite.
- Usages gamepad uniquement, aucune prise en charge souris/clavier/volant ni de l'ABI complète.

## Cycle de vie

Factory appelée sur le thread principal par le client de test, hors loader lock. Pas de DllMain applicatif, ni de thread interne. Appeler l'export de laboratoire GameInputSDL3Pump sur le thread propriétaire pour actualiser topologie/lectures et livrer les callbacks ; GetCurrentReading et autres méthodes de lecture/inscription déclenchent également le pompage. Aucun appel de callback dans la factory ou le shutdown. Appels de backend strictement sur le thread propriétaire ; les autres sont rejetés (RPC_E_WRONG_THREAD lorsque le retour permet une erreur, rumble ignoré sinon). QI et valeurs immuables restent thread-safe si le client respecte les références COM.

L'initialisation refuse un SDL déjà initialisé ; pas de coexistence revendiquée. Le backend n'appelle pas SDL_PollEvent ni ne vide une file d'événements externe : SDL_UpdateGamepads seulement. L'initialisation et le shutdown sont refcountés pour SDL_INIT_GAMEPAD, sans SDL_Quit global. Aucun changement de hints globaux. Le module est épinglé jusqu'à fin du processus afin de ne pas détruire SDL sous loader lock. L'export propre au POC GameInputSDL3Shutdown doit être appelé sur le thread propriétaire pour arrêter les sorties et fermer les handles avant SDL_QuitSubSystem ; les références encore détenues restent sûres pour libération/lectures historiques. Le journal et le registre de callbacks sont vidés au shutdown ; le module et un petit contexte fermé restent en mémoire, re-factory refusée après shutdown. Ne pas utiliser cette stratégie comme preuve de déchargement/rechargement ou d'intégration dans un jeu.

La fenêtre entre SDL initialisé et son appropriation ultérieure par un jeu n'est pas couverte ; pas de compatibilité physique/Proton ou de jeu revendiquée. Avant recette RENNSPORT, vérifier la sonde autonome et le probe isolé sous Proton puis définir et éprouver un modèle de pompage autonome sûr et de coexistence avec le SDL du jeu. POC 0.5 reste un banc de laboratoire ; le client réel du jeu n'a pas été validé.
