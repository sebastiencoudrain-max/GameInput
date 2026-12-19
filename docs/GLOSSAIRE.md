# Petit lexique

🇬🇧 [English version](en/GLOSSARY.md)

Les mots techniques que vous croiserez dans cette documentation, expliqués simplement.

| Mot | Explication |
|---|---|
| **DLL** | Un fichier de programme Windows (`.dll`) qu'un jeu charge pour utiliser une fonction précise. Notre `gameinput.dll` est une DLL. |
| **GameInput** | La technologie récente de Microsoft que les jeux utilisent pour lire les manettes, claviers, etc. C'est la « langue » que parle votre jeu. |
| **XInput** | L'ancienne technologie de Microsoft pour les manettes (époque Xbox 360). Proton et Wine la gèrent très bien. |
| **SDL / SDL3** | Une bibliothèque libre, très utilisée par les jeux et émulateurs, qui sait lire un grand nombre de manettes. `SDL3.dll` en est la version 3. |
| **Wine** | Logiciel libre qui permet de faire tourner des programmes Windows sous Linux, en « traduisant » leurs demandes. |
| **Proton** | La version de Wine intégrée à Steam, préréglée pour les jeux. GE-Proton et Proton-CachyOS en sont des variantes. |
| **Runner** | Dans Lutris, Heroic ou Batocera : la version de Wine ou de Proton utilisée pour faire tourner un jeu. |
| **Lanceur** (*launcher*) | Le logiciel qui démarre vos jeux : Steam, Heroic, Lutris, Bottles, ou l'interface de Batocera. |
| **Préfixe** (*prefix*), **bouteille** | Le « faux disque Windows » dans lequel Wine/Proton installe et fait tourner un jeu. |
| **Options de lancement** | Champ des propriétés d'un jeu dans Steam permettant d'ajouter des réglages au démarrage. |
| **`%command%`** | Mot spécial des options de lancement Steam, remplacé par « la commande qui lance le jeu ». |
| **Variable d'environnement** | Un réglage nommé, transmis au jeu au démarrage (par exemple `WINEDLLOVERRIDES`). |
| **`WINEDLLOVERRIDES`** | La variable qui indique à Wine/Proton quelle version d'une DLL utiliser. |
| **`n,b`** (native, builtin) | « Préfère une DLL Windows (*native*) à la version intégrée de Wine (*builtin*). » Le chargeur doit encore trouver une DLL locale compatible. |
| **x64 / x86** | Versions 64 bits / 32 bits d'un programme. Notre fichier doit correspondre à celle **du jeu**. |
| **`.exe`** | Un programme Windows. Le « vrai » `.exe` d'un jeu est celui qui fait tourner le jeu, pas son lanceur. |
| **INI** | Un fichier texte de réglages, organisé en sections `[Section]` et lignes `Clé=Valeur`. |
| **Journal** (*log*) | Fichier texte où notre DLL note ce qu'elle fait. Il sert à vérifier et à diagnostiquer. |
| **Mode / backend** | La méthode utilisée par notre fichier pour lire la manette : XInput, SDL3, ou Hybride (XInput fournit les manettes, SDL3 observe ; à partir des candidates 1.5, SDL3 fournit aussi les volants et joysticks). |
| **Steam Input** | Fonction de Steam qui peut convertir et remapper votre manette avant le jeu. |
| **Empreinte (SHA-256)** | Une sorte de code de contrôle calculé à partir d'un fichier : s'il est identique à celui publié, le fichier est intact. (À ne pas confondre avec une signature numérique.) |
| **Version stable / candidate (RC)** | Stable : publication recommandée par le mainteneur, dans un périmètre documenté ; ce statut ne garantit pas une validation physique universelle. Candidate : en test, réservée aux volontaires. |
| **HID / mode HID brut** | Les données brutes d'un périphérique USB ; dans Proton (option hidraw), la manette arrive telle quelle au lieu d'être présentée comme une manette Xbox 360. |
| **HIDAPI / DirectInput** | Deux pilotes de SDL pour lire une manette reçue en HID (candidates 1.6 et 1.7). |
| **Correspondance** (*mapping*) | Ligne qui dit quel bouton physique est A, B, etc. (fichier `gamecontrollerdb.txt`). |
| **Anti-triche** | Logiciel de certains jeux en ligne qui surveille le jeu pour détecter les tricheurs. |
| **ProtonDB** | Site communautaire où les joueurs indiquent comment tourne chaque jeu sous Proton : [protondb.com](https://www.protondb.com/). |
