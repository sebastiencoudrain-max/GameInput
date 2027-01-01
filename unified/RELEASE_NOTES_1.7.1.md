# GameInput unified 1.7.1 — stable

**Français plus bas.** This community DLL is a partial GameInput v0/v1/v2 compatibility implementation, not Microsoft GameInput. It replaces 1.0.0 as the recommended release, by decision of the maintainer. The runtime source is the one of 1.7.1-rc.1 (`15de5f1`), unchanged: only the version number, the documentation and the publication workflow differ. 1.0.0 remains available as a fallback.

## Tested on real hardware

By the maintainer, on Batocera with Proton:

- **Kingdom Come: Deliverance II** with 1.7.1-rc.1: several hours of play without any problem, vibration and reconnection confirmed (1 January 2027).
- **DreamWorks Shrek 2 Remastered** with 1.4.0-rc.1 and 1.0.0, **RENNSPORT** with 1.3.0-rc.1 and 1.0.0 (December 2026).

CI covers x86 and x64 with virtual devices only. Other games, Windows, Steam Deck and other systems still need reports.

## New since 1.0.0

- **More games start:** `CreateDispatcher` (1.1), callback registrations that were refused (1.2), `GameInputInitialize` and a partial API v2 (1.4).
- **More complete controllers:** Xbox/Guide and Share buttons, battery, motion sensors when SDL3 owns the pad (1.5).
- **Mixed-up buttons:** community mapping file `gamecontrollerdb.txt` (1.6); choice of the driver, HIDAPI or DirectInput, for each controller received as HID (1.7); a log hint when Hybrid hides such a controller (1.7.1).
- **Optional:** controller at rest while another program is in front, `FocusPolicy=Honor` (1.3, off by default since 1.4).

## Experimental: wheels, sticks and force feedback

Racing wheels, arcade and flight sticks and force feedback (1.5) are included and **have never been tested on real hardware**. Known limits of this version:

- a force feedback stop refused by the driver is not retried: an effect could last longer than expected;
- the delay between two repetitions of an effect is ignored.

Both are addressed in the 1.8.0-rc.1 candidate. With a force feedback wheel, start with a low strength. `[Input] Joysticks=false` turns these devices off.

## Install

Choose x64 or x86 to match the actual game executable, back up the existing files, then copy **`gameinput.dll`, `SDL3.dll`, `gameinput.ini` and `gamecontrollerdb.txt`** beside it. On Steam, use the launch options `WINEDLLOVERRIDES="gameinput=n,b" %command%`.

**Updating from 1.0.0:** replace the four files, including `gameinput.ini`, which has new sections. Write your own settings back in the new file. See `INSTALL.md` in the ZIP, or the [guides for each system](https://github.com/sebastiencoudrain-max/GameInput/blob/main/docs/en/install/README.md).

---

# Français

Cette DLL communautaire est une implémentation partielle de GameInput v0/v1/v2, pas celle de Microsoft. Elle remplace la 1.0.0 comme version recommandée, sur décision du mainteneur. Le code est celui de la 1.7.1-rc.1 (`15de5f1`), inchangé : seuls le numéro de version, la documentation et le circuit de publication diffèrent. La 1.0.0 reste disponible en repli.

## Essayée sur du vrai matériel

Par le mainteneur, sous Batocera avec Proton :

- **Kingdom Come: Deliverance II** avec la 1.7.1-rc.1 : plusieurs heures de jeu sans aucun problème, vibrations et reconnexion confirmées (1er janvier 2027).
- **DreamWorks Shrek 2 Remastered** avec la 1.4.0-rc.1 et la 1.0.0, **RENNSPORT** avec la 1.3.0-rc.1 et la 1.0.0 (décembre 2026).

La CI couvre x86 et x64, avec des appareils virtuels seulement. Les autres jeux, Windows, le Steam Deck et les autres systèmes attendent encore des retours.

## Nouveautés depuis la 1.0.0

- **Davantage de jeux démarrent :** `CreateDispatcher` (1.1), enregistrements de rappels auparavant refusés (1.2), `GameInputInitialize` et API v2 partielle (1.4).
- **Manettes plus complètes :** boutons Xbox/Guide et Share, batterie, capteurs de mouvement quand SDL3 gère la manette (1.5).
- **Boutons mélangés :** liste communautaire `gamecontrollerdb.txt` (1.6) ; choix du pilote, HIDAPI ou DirectInput, pour chaque manette reçue en HID (1.7) ; indice dans le journal quand l'Hybride cache une telle manette (1.7.1).
- **En option :** manette au repos quand un autre programme est au premier plan, `FocusPolicy=Honor` (1.3, désactivé par défaut depuis la 1.4).

## Expérimental : volants, joysticks et retour de force

Les volants, sticks arcade, joysticks de vol et le retour de force (1.5) sont inclus mais **n'ont jamais été essayés sur du vrai matériel**. Limites connues de cette version :

- un arrêt du retour de force refusé par le pilote n'est pas retenté : un effet pourrait durer plus longtemps que prévu ;
- le délai entre deux répétitions d'un effet est ignoré.

Les deux sont traités dans la candidate 1.8.0-rc.1. Avec un volant à retour de force, commencez par une force faible. `[Input] Joysticks=false` désactive ces appareils.

## Installer

Choisissez x64 ou x86 selon le vrai exécutable du jeu, sauvegardez les fichiers existants, puis copiez **`gameinput.dll`, `SDL3.dll`, `gameinput.ini` et `gamecontrollerdb.txt`** à côté de lui. Sous Steam, options de lancement : `WINEDLLOVERRIDES="gameinput=n,b" %command%`.

**Mise à jour depuis la 1.0.0 :** remplacez les quatre fichiers, y compris `gameinput.ini`, qui contient de nouvelles sections. Reportez ensuite vos réglages dans le nouveau fichier. Voir `INSTALL.md` dans l'archive, ou les [guides par système](https://github.com/sebastiencoudrain-max/GameInput/blob/main/docs/installer/README.md).
