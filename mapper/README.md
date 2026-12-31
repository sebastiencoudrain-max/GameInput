# Steam Input profile mapper — experimental / Mappeur de profils Steam Input — expérimental

[English](#english) · [Français](#français)

## English

A separate component from the GameInput DLL, for games that do **not** load `gameinput.dll`. It is built as a proxy `version.dll` (x64): the game loads it by name, every call is relayed to the system `version.dll`, and a worker thread turns the pad into keyboard and mouse input according to a Steam Input `.vdf` profile. Not part of any release; `unified/VERSION` is unchanged.

**Profile choice.** Put a Steam Input `.vdf` next to the DLL, under its original name. Order: `Profile=` in `mapper.ini`, then `mapper.vdf`, then the `.vdf` offering the most usable bindings. Without a usable profile the DLL only relays.

**Supported:** all activators but chords (normal, soft, long, double, start and release presses, cycled bindings), buttons, D-pad, stick as D-pad, stick as mouse, triggers, radial menus (all four activation styles, no on-screen display), mode shifts, action set change, keys, mouse buttons and wheel, `hold_repeats`, native game actions through an equivalents file. **Not yet:** action layers, XInput output, trackpads, gyro. Content that is not performed is counted in the journal, never replaced.

**Native game actions.** Official profiles often bind actions (`game_action`) that only Steam can deliver. Copy the file of your game from [games](games/) next to the DLL as `native-actions.ini`: it lists the keys doing the same thing. Actions without an equivalent stay inactive and are counted. The file uses the default keys of the game: edit it if you changed them. Format: `action = key_press G`, combinations with ` + `, `hold_repeats` at the end to repeat while held, `Camera = keys UP DOWN LEFT RIGHT` and `Cursor = cursor 1100` for sticks.

**Optional `mapper.ini`:**

```ini
[Mapper]
; Profile=my_profile.vdf
CursorSpeed=1100
DeadZonePercent=24
```

**Wine / Proton (Batocera `autorun.cmd`, one single `ENV=` line):**

```
ENV=env WINEDLLOVERRIDES="${WINEDLLOVERRIDES};version=n,b"
```

**Build (MinGW-w64):** `x86_64-w64-mingw32-g++ -std=c++17 -O2 -shared -static -s mapper/version_proxy.cpp mapper/version.def -o version.dll -luser32`

When an input has both a normal and a long or double press, the normal press waits until the others can no longer win, unless the profile says it is not interruptable; default times are 0.5 s (long) and 0.3 s (double). These rules are assumptions too.

Assumptions from observed files, not from documentation: radial entries run clockwise from the top; `touchmenu_button_fire_type` 0 to 3 follow the order of the activation styles in Valve's documentation; with exactly two action sets, `CHANGE_PRESET 32766` selects the other one.

The game may also read the pad by itself: actions can then happen twice. Input is sent only while the game is in front, and everything held is released when it leaves the front or the pad disconnects. Do not use a proxy DLL with online games protected by anti-cheat. The journal `mapper-<PID>.log` holds states, counts and file names, no key or label. Portable tests: `tests/unified/vdf_mapper_tests.cpp`. The DLL itself was tried under Wine 9.0 with a simulated pad; there is no acceptance on Windows.

## Français

Un composant séparé de la DLL GameInput, pour les jeux qui ne chargent **pas** `gameinput.dll`. Il est construit comme une `version.dll` relais (x64) : le jeu la charge par son nom, chaque appel est transmis à la `version.dll` du système, et un thread de travail transforme la manette en clavier et souris selon un profil Steam Input `.vdf`. Il ne fait partie d'aucune release ; `unified/VERSION` est inchangé.

**Choix du profil.** Placez un `.vdf` de Steam Input à côté de la DLL, sous son nom d'origine. Ordre : `Profile=` dans `mapper.ini`, puis `mapper.vdf`, puis le `.vdf` qui offre le plus de commandes utilisables. Sans profil utilisable, la DLL se contente de relayer.

**Pris en charge :** tous les activators sauf les accords (appuis normal, léger, long, double, au début et au relâchement, commandes en cycle), boutons, croix, stick en croix, stick en souris, gâchettes, menus radiaux (les quatre styles d'activation, sans affichage à l'écran), mode shifts, changement d'action set, touches, boutons et molette de souris, `hold_repeats`, actions natives du jeu grâce à un fichier d'équivalences. **Pas encore :** couches, sortie XInput, pavés tactiles, gyroscope. Le contenu non exécuté est compté dans le journal, jamais remplacé.

**Actions natives du jeu.** Les profils officiels utilisent souvent des actions (`game_action`) que seul Steam peut transmettre. Copiez le fichier de votre jeu depuis [games](games/) à côté de la DLL sous le nom `native-actions.ini` : il donne les touches qui font la même chose. Une action sans équivalent reste inactive et est comptée. Le fichier reprend les touches par défaut du jeu : modifiez-le si vous les avez changées. Format : `action = key_press G`, combinaisons avec ` + `, `hold_repeats` à la fin pour répéter pendant l'appui, `Camera = keys HAUT BAS GAUCHE DROITE` et `Cursor = cursor 1100` pour les sticks.

**`mapper.ini` facultatif :** voir l'exemple ci-dessus (`Profile`, `CursorSpeed` en pixels par seconde, `DeadZonePercent`).

**Wine / Proton (`autorun.cmd` de Batocera, une seule ligne `ENV=`) :** voir la ligne ci-dessus. **Compilation (MinGW-w64) :** voir la commande ci-dessus.

Quand une entrée a un appui normal et un appui long ou double, l'appui normal attend que les autres ne puissent plus l'emporter, sauf si le profil le déclare non interruptible ; durées par défaut : 0,5 s (long) et 0,3 s (double). Ces règles sont aussi des hypothèses.

Hypothèses tirées de fichiers observés, et non d'une documentation : les entrées radiales tournent dans le sens horaire depuis le haut ; `touchmenu_button_fire_type` 0 à 3 suit l'ordre des styles d'activation de la documentation de Valve ; avec exactement deux action sets, `CHANGE_PRESET 32766` désigne l'autre.

Le jeu peut aussi lire la manette lui-même : une action peut alors se produire deux fois. Les entrées ne sont envoyées que lorsque le jeu est au premier plan, et tout est relâché quand il le quitte ou que la manette se déconnecte. N'utilisez pas de DLL relais avec un jeu en ligne protégé par un anti-triche. Le journal `mapper-<PID>.log` contient des états, des compteurs et des noms de fichiers, ni touche ni libellé. Tests portables : `tests/unified/vdf_mapper_tests.cpp`. La DLL elle-même a été essayée sous Wine 9.0 avec une manette simulée ; aucune recette sous Windows.
