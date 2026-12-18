# Installer GameInput unifié — par où commencer ?

L'installation consiste à **copier 3 fichiers dans le dossier du jeu**, puis, sous Linux, à **ajouter une ligne** dans les réglages du jeu. Aucun mot de passe, aucun terminal n'est nécessaire dans le parcours principal. Comptez 10 à 15 minutes la première fois.

> Vous ne savez pas ce qu'est une DLL ou Proton ? Lisez d'abord [Comment ça marche ?](../COMMENT_CA_MARCHE.md) (5 minutes).

## Choisissez votre système

Chaque guide commence par la **préparation commune** ([Préparer l'installation](PREPARER.md) : vérifier que votre jeu est concerné, télécharger le bon fichier, trouver le bon dossier, sauvegarder), puis donne la dernière étape propre à votre système.

> **Sur Steam Deck ?** Commencez par [passer en mode bureau](STEAM_LINUX.md#steam-deck-et-steamos) : tout se fait depuis le bureau.

| Vous jouez… | Guide à suivre |
|---|---|
| Avec **Steam** sur **Steam Deck / SteamOS** | [Steam sous Linux](STEAM_LINUX.md#steam-deck-et-steamos) |
| Avec **Steam** sur **Bazzite**, **CachyOS**, **Nobara**, **ChimeraOS** | [Steam sous Linux](STEAM_LINUX.md) (encadré de votre système) |
| Avec **Steam** sur **Linux Mint**, **Ubuntu**, **Pop!_OS**, **Fedora**, **Arch**… | [Steam sous Linux](STEAM_LINUX.md) |
| Sur **Batocera** (dossier `roms/windows`) | [Batocera](BATOCERA.md) |
| Avec **Lutris**, **Heroic**, **Bottles** ou **Wine** directement | [Autres lanceurs](AUTRES_LANCEURS.md) |
| Sous **Windows** | [Windows](WINDOWS.md) — à lire attentivement, ce n'est en général **pas nécessaire** |

Votre système n'est pas dans la liste ? Si vous lancez le jeu avec **Steam + Proton**, suivez [Steam sous Linux](STEAM_LINUX.md) : la méthode est la même partout.

## Vérifier que ça marche

Chaque guide se termine par la même vérification simple : **un fichier `gameinput-unified-….log` doit apparaître dans le dossier du jeu** après l'avoir lancé. Il prouve que le jeu a chargé notre fichier ; il reste ensuite à tester la manette. Détails dans [Dépannage](../DEPANNAGE.md#dll-chargee).

## En cas de problème

- [Dépannage](../DEPANNAGE.md) : les problèmes fréquents et leurs solutions, classés par symptôme.
- [Désinstaller](DESINSTALLER.md) : revenir exactement à l'état d'origine en 2 minutes.
- [Partager votre résultat](../SIGNALER_UN_RESULTAT.md) : même un échec nous aide.

## Quelle version télécharger ?

| Version | Pour qui ? |
|---|---|
| **GameInput unifié 1.0.0** (stable, la plus récente) | **Tout le monde. C'est celle que décrivent ces guides.** |
| GameInput unifié 0.1.0 (stable précédente) | Solution de repli si la 1.0.0 pose problème : c'est la version validée sur RENNSPORT / Batocera 44. Même installation. [Page de la version](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/gameinput-unified-0.1.0). |
| GameInput2XInput 1.5.0 (ancienne génération, un seul fichier) | Plan B si la version unifiée ne fonctionne pas avec votre jeu. [Son guide est séparé](https://github.com/sebastiencoudrain-max/GameInput/tree/master). Ne mélangez jamais les deux. |

Les autres téléchargements de la page des versions (SDL3 POC, HID, Steam Input, sonde guidée…) sont des **expériences pour développeurs** : ignorez-les.
