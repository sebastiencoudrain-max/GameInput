# Recette physique GameInput2XInput 1.5.0-RC1 — Batocera 44

> **Archive — moteur GameInput2XInput indépendant / historical standalone XInput guide.** Pour la version unifiée actuelle, voir [installation FR](../installer/README.md) / [current unified installation (EN)](../../unified/INSTALL.md).

**Candidat, pas stable.** Utiliser les archives officielles de la [RC1](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.5.0-rc1). Choisir l'architecture de l'EXE du jeu (x64 pour PE32+ x86-64, x86 pour PE32 Intel 80386). Avant installation, jeu arrêté, vérifier le SHA256 de l'archive avec le manifeste et celui de gameinput.dll avec SHA256.txt interne. Conserver SOURCE.txt.

## Installation réversible

1. Repérer l'EXE réellement lancé dans le dossier du jeu. Sauvegarder la gameinput.dll en place sous un nom non chargé, hors du dossier du jeu de préférence. Conserver les fichiers INI/paramètres Runner.
2. Copier uniquement gameinput.dll de la bonne architecture à côté de l'EXE. Ne pas remplacer un fichier système Proton/Wine ni installer globalement.
3. Dans les options de lancement déjà fonctionnelles, conserver les autres overrides et ajouter/remplacer uniquement l'entrée gameinput=n,b (ou conserver gameinput=n si c'est déjà la configuration validée du jeu). Ne pas modifier le préfixe Wine ni les options graphiques. Pour le diagnostic temporaire, WINEDEBUG=+loaddll permet de vérifier que la DLL native locale est chargée ; retirer cette trace après test.
4. Si problème : arrêter le jeu, restaurer le fichier précédent (ou retirer la DLL si aucune n'existait) et les options d'origine. Ne contourner aucun anti-cheat.

## Séquence proposée — commencer par la configuration 1.3 fonctionnelle

| Test | Attendu | Résultat / remarques |
|---|---|---|
| RENNSPORT — lancement depuis EmulationStation, mode par défaut | Pas de plantage, contrôle utilisable | |
| Xbox One / Xbox Wireless — boutons, sticks, gâchettes | Réponse correcte, aucune double entrée | |
| GP2040-CE — deux contrôleurs arcade, profils D-pad et stick | Boutons et directions correctement lus | |
| Oniverse Walli — connexion Bluetooth avant lancement | Détection, axes et boutons corrects | |
| Débrancher/rebrancher manette USB ; éteindre/rallumer Bluetooth | Retour des contrôles sans redémarrage si supporté | |
| Remplacer la manette active pendant le jeu | Sélection d'une manette disponible | |
| Vibration puis arrêt | Pas de vibration bloquée ni de routage erroné | |
| Relancer trois fois puis quitter | Pas de crash, pas de régression de retour ES | |
| Second jeu GameInput (si disponible et DLL locale autorisée) | Détection et gameplay ; noter le résultat, ne pas extrapoler | |
| OPTION : GAMEINPUT2XINPUT_MULTIPAD=1 sur jeu réellement multijoueur | Ports séparés, déconnexion/reconnexion sans permutation inattendue | |
| OPTION : MULTIPAD=1 et GAMEINPUT2XINPUT_HOTPLUG=1 | Notifications autonomes ; module épinglé jusqu'à la fin du processus | |

Ne modifier qu'un paramètre à la fois. Ne pas activer les options multi/autonome avant le test de la configuration connue. Le service d'ordre Bluetooth éventuel reste inchangé pour la comparaison.

## En cas d'échec

Relever le jeu, version runner Proton/Wine, architecture, mode, manettes, résultat du test, SOURCE.txt, hash du DLL et extraits pertinents des logs. Sous Batocera, consulter notamment /userdata/system/logs/es_launch_stderr.log et es_launch_stdout.log. Pour un log de la DLL, activer temporairement GAMEINPUT2XINPUT_LOG=1 avant le lancement et vérifier gameinput.log près de la DLL. Ne publier aucun chemin ou identifiant privé sans revue.

La RC1 doit être testée physiquement avant toute promotion stable. Les tests de 1.4 restent différés et ne sont pas déclarés validés.
