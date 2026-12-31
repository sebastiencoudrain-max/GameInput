# Example / Exemple: Oxygen Not Included

[English](#english) · [Français](#français) · [Home / Accueil](../../README.md)

## English

This game does not use the pad by itself outside Steam. It is a good example of a game played entirely with a keyboard and mouse profile.

### 1. Download a profile

Open the page and click **Download .vdf**:

| Profile | Page | Extra file |
|---|---|---|
| **ONIsuff** (community, Xbox 360), recommended | <https://www.steaminputdb.com/config/3795487720> | none |
| Official Xbox 360 profile by Klei | <https://www.steaminputdb.com/config/2756551883> | [`native-actions.ini`](native-actions.ini) |

The profiles are not included here: they belong to their authors.

### 2. Files next to `OxygenNotIncluded.exe`

```
OxygenNotIncluded.exe
version.dll              ← from the x64 folder
<profile>.vdf            ← downloaded, any name
keyb-mapping.ini         ← optional, from this folder
native-actions.ini       ← official profile only, from this folder
menu-labels.ini          ← ONIsuff: menu-labels.en.ini or menu-labels.fr.ini, renamed
```

Check first that the folder has no `version.dll` of its own.

### 3. `autorun.cmd` on Batocera

```
CMD="OxygenNotIncluded.exe"
ENV=env WINEDLLOVERRIDES="${WINEDLLOVERRIDES};version=n,b"
```

Elsewhere: `WINEDLLOVERRIDES="version=n,b" wine OxygenNotIncluded.exe`.

### 4. Controls

**ONIsuff**

| Pad | Action |
|---|---|
| Left stick / right stick | Cursor / camera |
| A / B | Left click / right click |
| X / Y | Dig / cancel |
| LT / RT | Zoom out / zoom in |
| L3 / R3 | Pause / speed |
| D-pad right / left / down | O (rotate) / B (copy) / 3 |
| D-pad up | Switch between the two control sets |
| Hold LB + right stick, set 1 | Build menus 1 to 9, 0, -, = |
| Hold LB + right stick, set 2 | Overlays F1 to F11 |
| Hold LB + left stick, set 1 | Tools: K, M, Y, Shift+D, I, T, N, Insert |
| Hold LB + left stick, set 2 | Menus: V, F, L, period, J, R |

**Official profile**

| Pad | Action |
|---|---|
| Left stick / right stick | Cursor / camera |
| A or RT / B or LT | Left click / right click |
| X / Y | Dig / cancel |
| LB / RB | Zoom out / zoom in |
| Back or L3 / R3 / Start | Pause / speed / menu |
| D-pad up, down, left, right | Skills, starmap, priorities, research |

Five controls of the official profile use back buttons that an Xbox pad does not have.

### What was checked

- On Batocera, by the maintainer: version 0.5.0 with ONIsuff and a French keyboard. Cursor, clicks, zoom, radial menus and the switch between sets behaved as expected.
- Under Wine 9.0 with a simulated pad: the menus of ONIsuff on screen, and the official profile with `native-actions.ini`.
- **Not yet played:** version 0.6.0 (menus on screen), and the official profile.

`native-actions.ini` uses the [default keys listed by DefKey](https://defkey.com/oxygen-not-included-shortcuts). If you changed the keys in the game, change them there too.

## Français

Hors de Steam, ce jeu n'utilise pas la manette par lui-même. C'est un bon exemple de jeu joué entièrement avec un profil clavier et souris.

### 1. Télécharger un profil

Ouvrez la page et cliquez sur **Download .vdf** :

| Profil | Page | Fichier en plus |
|---|---|---|
| **ONIsuff** (communauté, Xbox 360), conseillé | <https://www.steaminputdb.com/config/3795487720> | aucun |
| Profil officiel Xbox 360 de Klei | <https://www.steaminputdb.com/config/2756551883> | [`native-actions.ini`](native-actions.ini) |

Les profils ne sont pas fournis ici : ils appartiennent à leurs auteurs.

### 2. Fichiers à côté de `OxygenNotIncluded.exe`

```
OxygenNotIncluded.exe
version.dll              ← du dossier x64
<profil>.vdf             ← téléchargé, nom libre
keyb-mapping.ini         ← facultatif, dans ce dossier
native-actions.ini       ← profil officiel seulement, dans ce dossier
menu-labels.ini          ← ONIsuff : menu-labels.fr.ini ou menu-labels.en.ini, à renommer
```

Vérifiez d'abord que le dossier ne contient pas déjà un `version.dll`.

### 3. `autorun.cmd` sous Batocera

```
CMD="OxygenNotIncluded.exe"
ENV=env WINEDLLOVERRIDES="${WINEDLLOVERRIDES};version=n,b"
```

Ailleurs : `WINEDLLOVERRIDES="version=n,b" wine OxygenNotIncluded.exe`.

### 4. Commandes

**ONIsuff**

| Manette | Action |
|---|---|
| Stick gauche / stick droit | Curseur / caméra |
| A / B | Clic gauche / clic droit |
| X / Y | Creuser / annuler |
| LT / RT | Zoom arrière / zoom avant |
| L3 / R3 | Pause / vitesse |
| Croix droite / gauche / bas | O (tourner) / B (copier) / 3 |
| Croix haut | Bascule entre les deux jeux de commandes |
| LB maintenu + stick droit, jeu 1 | Menus de construction 1 à 9, 0, -, = |
| LB maintenu + stick droit, jeu 2 | Calques F1 à F11 |
| LB maintenu + stick gauche, jeu 1 | Outils : K, M, Y, Maj+D, I, T, N, Inser |
| LB maintenu + stick gauche, jeu 2 | Menus : V, F, L, point, J, R |

**Profil officiel**

| Manette | Action |
|---|---|
| Stick gauche / stick droit | Curseur / caméra |
| A ou RT / B ou LT | Clic gauche / clic droit |
| X / Y | Creuser / annuler |
| LB / RB | Zoom arrière / zoom avant |
| Back ou L3 / R3 / Start | Pause / vitesse / menu |
| Croix haut, bas, gauche, droite | Compétences, carte stellaire, priorités, recherche |

Cinq commandes du profil officiel utilisent des boutons arrière qu'une manette Xbox n'a pas.

### Ce qui a été vérifié

- Sur Batocera, par le mainteneur : la version 0.5.0 avec ONIsuff et un clavier français. Curseur, clics, zoom, menus radiaux et bascule entre les jeux de commandes se sont comportés comme prévu.
- Sous Wine 9.0 avec une manette simulée : les menus d'ONIsuff à l'écran, et le profil officiel avec `native-actions.ini`.
- **Pas encore joué :** la version 0.6.0 (menus à l'écran), et le profil officiel.

`native-actions.ini` reprend les [touches par défaut listées par DefKey](https://defkey.com/oxygen-not-included-shortcuts). Si vous avez changé les touches dans le jeu, changez-les aussi dans ce fichier.
