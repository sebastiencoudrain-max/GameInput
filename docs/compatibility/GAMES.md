# Compatibilité par jeu / Game compatibility

**Mise à jour : 01/01/2027. Résultats matériels : GameInput unifié 1.0.0 (stable), candidates 1.3.0-rc.1, 1.4.0-rc.1 et 1.7.1-rc.1 (manette en jeu). Candidates 1.5.0-rc.1 et suivantes : aucune recette physique de leurs nouveautés (volants, retour de force, correspondances, pilote HID, clavier et souris). / 1.5.0-rc.1 and later candidates: no hardware acceptance of their new features yet.**

Cette liste n'est pas une liste de tous les jeux qui utilisent GameInput. Elle distingue notre recette physique, les candidats solides et les simples indices. / This is an evidence-ranked test queue, not a universal compatibility list. A game is only marked confirmed for our DLL after a scoped real-hardware report.

## Confirmé avec notre DLL / Confirmed with our DLL

| Jeu | DLL | Système | Résultat et preuve |
|---|---|---|---|
| RENNSPORT | 1.0.0 | Batocera 44 / Proton | ✅ Recette globale réussie selon le mainteneur, 18/12/2026. Versions exactes du jeu/Proton, manettes, INI et sous-tests non précisés pour cette session. |
| DreamWorks Shrek 2 Remastered | 1.0.0 | Batocera 44 / Proton | ✅ Jeu et commandes fonctionnels, vibrations et reconnexion confirmées par le mainteneur le 18/12/2026. Version exacte du jeu/runner, modèle de manette, INI et durée non précisés. [Contexte technique v1 (Proton #10366)](https://github.com/ValveSoftware/Proton/issues/10366). |
| DreamWorks Shrek 2 Remastered | 1.4.0-rc.1 | Batocera 44 / Proton | ✅ Commandes et vibrations fonctionnelles selon le mainteneur, 18/12/2026, `gameinput.ini` fourni (Hybride, `FocusPolicy=Ignore`). Journaux privés (deux sessions, environ 2 et 4 min) : API v1 par `GameInputCreate` (pas de `GameInputInitialize` ni d'API v2), une manette Xbox 360 (045e:028e, identifiée par SDL3 en observation), aucune erreur ni déconnexion, toutes les demandes de vibration transmises sans erreur ; le jeu demande `DisableBackgroundInput` (0x1), ignoré par défaut. Le jeu livre `redist/GameInputRedist.msi`, sans effet sur notre DLL. |
| Kingdom Come: Deliverance II | 1.7.1-rc.1 | Batocera / Proton | ✅ Plusieurs heures de jeu sans aucun problème, vibrations et reconnexion confirmées par le mainteneur le 01/01/2027. / Several hours of play without any problem, vibration and reconnection confirmed by the maintainer. Versions du jeu et du runner, manette, INI et comparaison sans la DLL non précisés ; aucun journal joint. Aucun essai de la stable 1.0.0 n'est enregistré pour ce jeu. [Contexte (Proton #8727)](https://github.com/ValveSoftware/Proton/issues/8727), [projet amont](https://github.com/andrew-ld/gameinput2xinput). |
| DreamWorks Shrek 2 Remastered, RENNSPORT | 1.3.0-rc.1 | Batocera 44 / Proton | ✅ Gestion de l'arrière-plan (`SetFocusPolicy`) confirmée fonctionnelle par le mainteneur, 18/12/2026. Depuis la 1.4.0-rc.1, ce comportement est optionnel (`FocusPolicy=Honor`). Détails de session non précisés. |
| RENNSPORT | RC5 (logique de 0.1.0) | Batocera 44 / Proton | Historique : commandes, vibrations fonctionnelles sur manette motorisée, reconnexion. Un seul joueur en jeu, pas de certification multijoueur. |

## Candidats prioritaires / High-priority candidates

| Jeu | Justification | Statut 1.0.0 |
|---|---|---|
| S.T.A.L.K.E.R. 2: Heart of Chornobyl | [Projet amont](https://github.com/andrew-ld/gameinput2xinput) testé ; [retour joueur](https://steamcommunity.com/app/1643320/discussions/0/4626981776940673939/) et [Proton #8260](https://github.com/ValveSoftware/Proton/issues/8260). | Très bon candidat ; notre 1.0.0 non testée |
| Chicken Invaders Collection (bêta) | [Forum du jeu](https://forum.chickeninvaders.com/t/chicken-invaders-collection-beta-steam/38956?page=4), un adaptateur amont permettait le lancement mais clavier et contrôle de manette non confirmés. | Candidat de recherche, compatibilité partielle possible |

## Autres pistes : présence de GameInput, pas preuve de compatibilité

| Jeu | Source / Evidence | Réserve |
|---|---|---|
| Baldur's Gate 3 | [Rapport technique tiers](https://github.com/domsvoboda/nexus-launcher/issues/540) (version Microsoft Store) : adaptateur XInput complété par un dispatcher sans file d'attente ; menu et manette Xbox fonctionnels selon l'auteur, campagne non validée. | 1.0.0 : CreateDispatcher absent. **1.1.0-rc.1** : CreateDispatcher fourni avec le même contrat ([matrice](../development/API_COVERAGE.md)) ; non testé. Autres blocages cités sans rapport avec GameInput (Crashpad, sauvegardes XGameRuntime). |
| Gears of War: E-Day | [Notes GE-Proton 11-15](https://github.com/GloriousEggroll/proton-ge-custom/releases/tag/GE-Proton11-15) : correctifs GameInput HID pour ce titre. | Des versions récentes de GameInput peuvent demander de nouvelles interfaces (au-delà de v0/v1) ; comparer d'abord au runner récent. |
| The Blood of Dawnwalker | [Hotfix 1.0.5, ajout d'un redistribuable](https://steamdb.info/patchnotes/25232147/). | Indice de dépendance, pas preuve d'appel natif ni de version d'interface. |
| God of War Ragnarök | [Patch 3](https://steamcommunity.com/games/2322010/announcements/detail/4681018807405631373) : changement de technologie pour la souris ; [redistribuable](https://steamdb.info/patchnotes/15819629/). | Usage pour la manette non établi par ces preuves. |
| 100 Pumpkins 2 | [Dépôt SteamDB](https://steamdb.info/depot/1824291/) : redistribuable et extension Scirra nommée GameInput. | Candidat modeste à coût d'essai potentiellement faible ; API et résultat inconnus. |
| Gravity Cannon | [Dépôt SteamDB](https://steamdb.info/depot/4317381/). | Redistribuable seul ; appel à confirmer. |
| Saturday Sábado | [Dépôt SteamDB](https://steamdb.info/depot/4444431/). | Redistribuable seul ; appel à confirmer. |
| 20 Trials to Heaven | [Dépôt SteamDB](https://steamdb.info/depot/5050281/). | Redistribuable seul ; appel à confirmer. |
| Cat Rhapsody | [Dépôt SteamDB](https://steamdb.info/depot/4773981/). | Redistribuable seul ; appel à confirmer. |
| WATERPUNK | [Dépôt SteamDB](https://steamdb.info/depot/3859431/). | Redistribuable seul ; appel à confirmer. |
| SIR ABANDON | [Dépôt SteamDB](https://steamdb.info/depot/1985301/). | Redistribuable seul ; appel à confirmer. |

**À ne pas confondre :** GameInput et Windows.Gaming.Input (WGI) sont des API distinctes. Les rapports concernant Spider-Man, Ratchet & Clank ou Ghost of Tsushima ([discussion Microsoft #20](https://github.com/microsoftconnect/GameInput/issues/20), voir rectification dans les commentaires) restent ambigus : ne pas les classer comme compatibles sur cette seule base. Un fichier `GameInput.dll` dans le dossier Managed d'un jeu Unity peut également être une bibliothèque .NET sans rapport avec le runtime natif Microsoft.

**Jeux protégés :** des fichiers GameInput sont signalés dans [Call of Duty](https://steamdb.info/patchnotes/25909941/) et [Battlefield 6](https://steamdb.info/depot/2807961/). Ils ne sont pas des cibles de déploiement recommandées, notamment en raison des protections d'intégrité et anti-triche. Aucun contournement.

## Comment valider un candidat

1. Vérifier que le jeu démarre et que la manette ne fonctionne pas correctement **sans** la DLL, avec le même runner.
2. Confirmer l'appel GameInput : import natif GameInputCreate, traces de chargement, ou nouveau journal `gameinput-unified-*.log`. La présence du redistribuable ne suffit pas.
3. Installer l'archive publiée de l'architecture réelle, selon le [guide](../installer/README.md), dans le dossier du jeu uniquement. Respecter les protections du jeu.
4. Essayer commandes en jeu, vibrations (si moteur), reconnexion et session prolongée ; noter la configuration et comparer à la référence sans DLL.
5. [Signaler le résultat](../SIGNALER_UN_RESULTAT.md) via le [formulaire GitHub](https://github.com/sebastiencoudrain-max/GameInput/issues/new?template=compatibility-report.yml). Garder les journaux bruts privés ; joindre une synthèse filtrée si utile.

Les autres versions de GameInput (v2 et suivantes) ne sont pas déclarées prises en charge par notre 1.0.0 (les candidates 1.4.0-rc.1 et suivantes ajoutent une v2 partielle et `GameInputInitialize`, sans v3/v4) ; le runtime Microsoft évolue et certains runners récents peuvent résoudre des problèmes sans notre DLL. Ne pas installer la DLL si le jeu fonctionne déjà normalement.
