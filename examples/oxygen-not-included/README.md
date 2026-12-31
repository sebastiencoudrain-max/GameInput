# Oxygen Not Included with a gamepad / à la manette

[English](#english) · [Français](#français) · [keyB-mapping](../../README.md)

![Radial menus of the ONIsuff profile](menus.png)

*Menus of the ONIsuff profile while LB is held, captured over a test program. / Menus du profil ONIsuff en tenant LB, capturés au-dessus d'un programme de test.*

## English

Outside Steam, Oxygen Not Included does not use the pad by itself. keyB-mapping gives it full pad controls from a community Steam Input profile: cursor, camera, tools, build menus and overlays, with radial menus on screen.

> **Do you start the game from Steam?** You do not need this DLL. Open the page of the profile below and use **Preview | Apply**: Steam Input does the work. This guide is for the game started without Steam, on Batocera or with Wine or Proton.

### 1. Download

1. **keyB-mapping:** `keyb-mapping-0.6.1.zip` from the [release page](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/keyb-mapping-0.6.1).
2. **The profile:** open <https://www.steaminputdb.com/config/3795487720> (ONIsuff, for Xbox 360 pads) and click **Download .vdf**. The profile belongs to its author and is not included in the archive.

### 2. Copy three files next to `OxygenNotIncluded.exe`

| File | Where it comes from |
|---|---|
| `version.dll` | folder `x64` of the archive |
| the `.vdf` profile | your download, any name |
| `native-actions.ini` | folder `examples/oxygen-not-included` of the archive; names the menus |

If the game folder already has a `version.dll`, stop: it belongs to another mod.

### 3. Tell Wine to use the DLL

**Batocera** – in `autorun.cmd`, one single `ENV=` line:

```
CMD="OxygenNotIncluded.exe"
ENV=env WINEDLLOVERRIDES="${WINEDLLOVERRIDES};version=n,b"
```

**Other Wine or Proton setups** – set the environment variable `WINEDLLOVERRIDES` to `version=n,b`, for example:

```
WINEDLLOVERRIDES="version=n,b" wine OxygenNotIncluded.exe
```

Lutris, Heroic and `winecfg`: see [Installation](../../docs/en/INSTALLATION.md#other-wine-environments).

### 4. Play

| Pad | Action |
|---|---|
| Left stick / right stick | Cursor / camera |
| A / B | Left click / right click |
| X / Y | Dig / cancel |
| LT / RT | Zoom out / zoom in |
| L3 / R3 | Pause / game speed |
| Start / Back | Menu (Esc) / Tab |
| D-pad right / left / down | O (rotate) / B (copy) / 3 |
| **D-pad up** | Switch between the two control sets |
| **Hold LB, set 1** | Right stick: build menus. Left stick: tools |
| **Hold LB, set 2** | Right stick: overlays. Left stick: vitals, consumables, priorities, schedule, skills, research |

Hold LB, push a stick towards an entry, and it is selected. One entry of the tool menu stays named "Shift + D": its use is not confirmed.

### 5. If something is wrong

A file `keyb-mapping-<number>.log` appears next to the DLL when it is loaded.

- **No such file:** the DLL is not loaded. Check the `ENV=` line and the place of `version.dll`.
- **The menus do not show:** use borderless windowed mode instead of exclusive full screen. The controls work even without the display.
- **Cursor too fast or too slow:** copy `keyb-mapping.ini` from the example folder and change `CursorSpeed`.
- **Wrong key:** the profile uses the default keys of the game. If you changed them, reset them in the game options.

More in [Troubleshooting](../../docs/en/TROUBLESHOOTING.md). To remove everything, delete the three files and take `;version=n,b` out of the `ENV=` line.

### Other profiles

| Profile | State |
|---|---|
| [ONIsuff](https://www.steaminputdb.com/config/3795487720), Xbox 360 | Recommended, every control is supported |
| [Official profile by Klei](https://www.steaminputdb.com/config/2756551883), Xbox 360 | Usable with `native-actions.ini`, not yet confirmed in the game. Five controls need back buttons that an Xbox pad does not have |

`native-actions.ini` uses the [default keys listed by DefKey](https://defkey.com/oxygen-not-included-shortcuts).

### What was checked

- **In the game, on Batocera, by the maintainer:** version 0.5.0 with ONIsuff. Cursor, clicks, zoom, radial menus (without display) and the switch between sets.
- **Under Wine 9.0 with a simulated pad:** the menus on screen with their names, and the official profile.
- **Not yet confirmed in the game:** the menus on screen (new since 0.6.0), and the official profile. Feedback is welcome.

## Français

Hors de Steam, Oxygen Not Included n'utilise pas la manette par lui-même. keyB-mapping lui donne des commandes complètes à partir d'un profil Steam Input de la communauté : curseur, caméra, outils, menus de construction et calques, avec des menus radiaux à l'écran.

> **Vous lancez le jeu depuis Steam ?** Cette DLL ne vous sert à rien. Ouvrez la page du profil ci-dessous et utilisez **Preview | Apply** : Steam Input fait le travail. Ce guide concerne le jeu lancé sans Steam, sur Batocera ou avec Wine ou Proton.

### 1. Télécharger

1. **keyB-mapping :** `keyb-mapping-0.6.1.zip` sur la [page de la release](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/keyb-mapping-0.6.1).
2. **Le profil :** ouvrez <https://www.steaminputdb.com/config/3795487720> (ONIsuff, pour manettes Xbox 360) et cliquez sur **Download .vdf**. Le profil appartient à son auteur et n'est pas inclus dans l'archive.

### 2. Copier trois fichiers à côté de `OxygenNotIncluded.exe`

| Fichier | D'où il vient |
|---|---|
| `version.dll` | dossier `x64` de l'archive |
| le profil `.vdf` | votre téléchargement, nom libre |
| `native-actions.ini` | dossier `examples/oxygen-not-included` de l'archive ; donne leur nom aux menus |

Si le dossier du jeu contient déjà un `version.dll`, arrêtez-vous : il appartient à un autre mod.

### 3. Demander à Wine d'utiliser la DLL

**Batocera** – dans `autorun.cmd`, une seule ligne `ENV=` :

```
CMD="OxygenNotIncluded.exe"
ENV=env WINEDLLOVERRIDES="${WINEDLLOVERRIDES};version=n,b"
```

**Autres installations de Wine ou Proton** – donnez à la variable d'environnement `WINEDLLOVERRIDES` la valeur `version=n,b`, par exemple :

```
WINEDLLOVERRIDES="version=n,b" wine OxygenNotIncluded.exe
```

Lutris, Heroic et `winecfg` : voir [Installation](../../docs/fr/INSTALLATION.md#autres-environnements-wine).

### 4. Jouer

| Manette | Action |
|---|---|
| Stick gauche / stick droit | Curseur / caméra |
| A / B | Clic gauche / clic droit |
| X / Y | Creuser / annuler |
| LT / RT | Zoom arrière / zoom avant |
| L3 / R3 | Pause / vitesse du jeu |
| Start / Back | Menu (Échap) / Tab |
| Croix droite / gauche / bas | O (tourner) / B (copier) / 3 |
| **Croix haut** | Bascule entre les deux jeux de commandes |
| **LB maintenu, jeu 1** | Stick droit : menus de construction. Stick gauche : outils |
| **LB maintenu, jeu 2** | Stick droit : calques. Stick gauche : santé, consommables, priorités, horaires, compétences, recherche |

Maintenez LB, poussez un stick vers une entrée : elle est choisie. Les noms affichés sont en anglais, comme dans le jeu. Une entrée du menu des outils garde le nom « Shift + D » : son rôle n'est pas confirmé.

### 5. En cas de problème

Un fichier `keyb-mapping-<nombre>.log` apparaît à côté de la DLL quand elle est chargée.

- **Aucun fichier :** la DLL n'est pas chargée. Vérifiez la ligne `ENV=` et l'emplacement de `version.dll`.
- **Les menus ne s'affichent pas :** utilisez le mode fenêtré sans bordure plutôt que le plein écran exclusif. Les commandes fonctionnent même sans affichage.
- **Curseur trop rapide ou trop lent :** copiez le `keyb-mapping.ini` du dossier d'exemple et changez `CursorSpeed`.
- **Mauvaise touche :** le profil utilise les touches par défaut du jeu. Si vous les avez changées, rétablissez-les dans les options du jeu.

Plus de détails dans [Dépannage](../../docs/fr/DEPANNAGE.md). Pour tout retirer, supprimez les trois fichiers et enlevez `;version=n,b` de la ligne `ENV=`.

### Autres profils

| Profil | État |
|---|---|
| [ONIsuff](https://www.steaminputdb.com/config/3795487720), Xbox 360 | Conseillé, toutes les commandes sont prises en charge |
| [Profil officiel de Klei](https://www.steaminputdb.com/config/2756551883), Xbox 360 | Utilisable avec `native-actions.ini`, pas encore confirmé dans le jeu. Cinq commandes demandent des boutons arrière qu'une manette Xbox n'a pas |

`native-actions.ini` reprend les [touches par défaut listées par DefKey](https://defkey.com/oxygen-not-included-shortcuts).

### Ce qui a été vérifié

- **Dans le jeu, sur Batocera, par le mainteneur :** la version 0.5.0 avec ONIsuff. Curseur, clics, zoom, menus radiaux (sans affichage) et bascule entre les jeux de commandes.
- **Sous Wine 9.0 avec une manette simulée :** les menus à l'écran avec leurs noms, et le profil officiel.
- **Pas encore confirmé dans le jeu :** les menus à l'écran (nouveaux depuis la 0.6.0), et le profil officiel. Vos retours sont les bienvenus.
