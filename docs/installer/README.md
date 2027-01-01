# Installer GameInput unifié — par où commencer ?

🇬🇧 [English version](../en/install/README.md)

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

Chaque guide se termine par la même vérification simple : **un nouveau fichier `gameinput-unified-….log` peut apparaître dans le dossier de la DLL** après lancement. Il confirme l'appel de notre DLL si la journalisation est activée et le dossier accessible en écriture ; son absence n'est pas une preuve de non-chargement ; il reste ensuite à tester la manette. Détails dans [Dépannage](../DEPANNAGE.md#dll-chargee).

## En cas de problème

- [Dépannage](../DEPANNAGE.md) : les problèmes fréquents et leurs solutions, classés par symptôme.
- [Désinstaller](DESINSTALLER.md) : restaurer les fichiers et réglages d'origine.
- [Partager votre résultat](../SIGNALER_UN_RESULTAT.md) : même un échec nous aide.

## Quelle version télécharger ?

| Version | Pour qui ? |
|---|---|
| **GameInput unifié 1.7.1** (stable recommandée) | Version publiée recommandée, celle que décrivent ces guides. **Son code a été joué plusieurs heures dans Kingdom Come: Deliverance II sous Batocera / Proton**, vibrations et reconnexion comprises ; autres configurations à tester. Volants et retour de force expérimentaux. |
| GameInput unifié 1.0.0 (stable précédente) | Solution de repli si la 1.7.1 pose problème : confirmée dans RENNSPORT et DreamWorks Shrek 2 Remastered / Batocera 44 / Proton. Même installation, sans `gamecontrollerdb.txt`. [Page de la version](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/gameinput-unified-1.0.0). |
| GameInput unifié 0.1.0 (première stable) | Plus ancienne : elle conserve la logique RC5 testée sur RENNSPORT / Batocera 44 / Proton. Même installation. [Page de la version](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/gameinput-unified-0.1.0). |
| GameInput2XInput 1.5.0 (ancienne génération, un seul fichier) | Plan B si la version unifiée ne fonctionne pas avec votre jeu. [Son guide est séparé](https://github.com/sebastiencoudrain-max/GameInput/tree/master). Ne mélangez jamais les deux. |

Les autres téléchargements de la page des versions (SDL3 POC, HID, Steam Input, sonde guidée…) sont des **expériences pour développeurs** : ignorez-les. Les préversions « GameInput unifié 1.x.0-rc.N » (actuellement 1.8.0-rc.1) sont des candidates en test pour volontaires, sans recette physique de leurs nouveautés.

**Guide en anglais / English installation and rollback:** [INSTALL.md](../../unified/INSTALL.md).
