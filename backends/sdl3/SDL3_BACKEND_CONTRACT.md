# GameInput2SDL3 POC 0.3.0 — contrat injectable et préparation DLL

Le POC reste un exécutable autonome. Le backend SDL existant reste utilisable par le diagnostic 0.2 ; la nouvelle frontière de valeurs est exercée avec un backend simulé et avec de vrais joysticks virtuels SDL. Ce document décrit le contrat implémenté et les prérequis encore ouverts, pas une ABI GameInput complète.

## Frontière

- `backend_contract.hpp` : InputBackend (poll, latest, output, stopOutputs), InputSession, ControllerValue, Snapshot, Connection, Lease et résultats d'accès. Aucune inclusion SDL/Windows/COM dans cette frontière.
- `sdl_port.hpp` : adapte l'inventaire, les entrées/sorties et les générations du Backend SDL. Retient le token de départ avant effacement. Aucun pointeur SDL n'est exposé par le contrat.
- `contract_tests.cpp` : fournisseur injecté simulé utilisant Ledger ; aucun SDL ni jeu. `--selftest` exerce le contrat réel via VirtualPad.
- State est la valeur normalisée commune au futur adaptateur GameInput. Le layout et les 14 bits sont vérifiés en CI contre le header historique présent dans le dépôt. Une vérification indépendante des SDK v0 et v1, les vtables et l'ABI COM restent à réaliser.

## Règles d'accès

Chaque session possède une portée locale distincte. Un Lease associe cette portée à un ID de connexion et une génération. Ni l'ID SDL, ni VID/PID, ni le nom ne sont des identifiants physiques persistants. Un bail d'une autre session ou d'une connexion perdue est refusé. Les snapshots sont copiés par valeur, leur séquence appartient à la génération ; ils ne changent jamais après publication. Une lecture issue d'un inventaire incomplet peut restituer la dernière observation avec statut explicite, sans garantir que la topologie est complète.

| Access | Sens interne (pas un HRESULT) |
|---|---|
| ok | opération de contrat autorisée ; l'acceptation de sortie est indiquée séparément par paire de moteurs |
| incomplete | inventaire non complet / non encore observé ; lecture éventuelle conservée ; nouveaux moteurs bloqués |
| stale | bail vide, étranger, déconnecté ou génération différente |
| wrongThread | appel refusé avant consultation du backend |
| closed | session close ; aucun accès backend supplémentaire |
| outputError | erreur SDL de sortie ou d'arrêt |

Les quatre canaux ne sont ni fusionnés ni inventés ; le résultat de chaque paire est conservé. Un arrêt explicite est autorisé pendant un inventaire incomplet ; toute durée est bornée à 1000 ms, durée 0 signifie arrêt. Close arrête les sorties précédemment émises par le backend, pas toutes les manettes du système ; échec d'arrêt explicite, backend essaie à nouveau à la destruction. Une déconnexion entre lecture et sortie peut produire skipped ; ne jamais assimiler Access::ok à vibration physique. 

## Thread et propriété

Une session non propriétaire et non déplaçable référence un backend qui doit survivre à la session. Un propriétaire unique crée, utilise et détruit le backend et appelle close avant destruction. Les appels provenant d'autres threads ne touchent pas son état mutable. Le contrat ne gère pas la synchronisation de la durée de vie contre un destructeur concurrent. Une session par backend, pas de polling concurrent. Le destructeur de la session ne fait volontairement aucun I/O ; le backend reste responsable de sa destruction sur le thread propriétaire.

Le POC standalone appelle SDL_SetMainReady / SDL_Init sur le thread principal, détruit tous les handles et fixtures avant SDL_Quit. Il consomme les événements SDL de son propre processus. Ce fonctionnement **ne doit pas être copié tel quel dans une DLL de jeu** : un jeu peut déjà avoir initialisé SDL et posséder sa file d'événements. Il ne faut ni appeler SDL_Quit global depuis une DLL partageant SDL, ni vider les événements du jeu.

## Prochaine étape 0.4 : gates avant le premier gameinput.dll

1. Vérifier les headers SDK v0/v1 et compiler des clients indépendants (x86/x64) ; définir les exports/factory, QueryInterface, AddRef/Release et codes HRESULT documentés. State est une valeur interne ; construire les structures SDK explicites, sans cast de pointeur entre ABI v0/v1.
2. Définir la projection de lecture : objet de lecture immutable avec référence au device logique et à sa génération, conversion de timestamp par horloge documentée, accès lecture courante et gestion déconnexion. Ne pas prétendre supporter des API GameInput non implémentées.
3. Choisir et tester un propriétaire de SDL compatible avec Wine et le jeu : initialisation hors DllMain/loader lock, équilibre InitSubSystem/QuitSubSystem ou runtime isolé si validé, pas de global SDL_Quit dans un processus partagé. Modèle de pumping explicite sans consommer d'événement du jeu. Documenter et refuser le mode de coexistence non vérifié.
4. Mettre les demandes provenant de threads COM dans une file bornée vers le thread propriétaire ; gérer refus, annulation et arrêt ordonné sans attente sous loader lock, sans callback utilisateur sous verrou. Ne pas introduire de thread ou de shutdown DllMain à ce stade.
5. Conserver un seul backend par session (pas de basculement automatique XInput/SDL), aucun routage de vibration par numéro de joueur/VID/PID. Ajouter tests de charge, reconnexion concurrents, callbacks, arrêt et moteur absent ; réaliser la recette Proton autonome avant de distribuer une DLL à tester en jeu.

La compatibilité matérielle, le runtime SDL partagé/isolé et le comportement de la DLL sous Wine/Proton ne sont pas établis par les tests du contrat.
