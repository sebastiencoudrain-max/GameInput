# VDF profile compiler (internal, not wired into the DLL) / Compilateur de profil VDF (interne, non relié à la DLL)

## English

`unified/vdf_profile.hpp` turns a document read by the [VDF parser](VDF_PARSER.md) into a read-only `Profile`: action sets, layers, the active group of each physical source, enabled mode shifts, activators and bindings. **No runtime behaviour changes**: the DLL does not include it, `unified/VERSION` is unchanged and nothing is released.

- **Active content only:** a Steam Input file keeps old, disabled groups. Only groups marked `active` in a preset, enabled mode shifts and the groups they refer to are compiled. `disabled_activators` are ignored.
- **References:** a group of mode `reference` is followed to its content, even when the target is itself marked inactive. Loops and missing targets are reported.
- **Routes:** each binding says what it needs, not what is implemented: `output` (key, mouse, wheel, XInput button), `internal` (mode shift, layer, action set), `nativeAction` (Steam Input `game_action`: a key equivalent is needed, GameInput cannot emit it), `unresolved`.
- **Nothing is guessed:** unresolved active content gives a *blocking* diagnostic (code, line, group id; never a key, label or title). Digital native actions are counted in `Summary` instead. `compile()` returns null only for *fatal* problems.
- **Limits:** 64 sets, 256 source bindings per preset, 8192 groups and 8192 compiled bindings.

Assumptions taken from observed files, not from documentation:

1. In `add_layer N`, `hold_layer N`, `remove_layer N` and `CHANGE_PRESET N`, `N` is the preset id plus one. The target is accepted only when the id and the position in the file agree.
2. Large `CHANGE_PRESET` values (such as 32766) are special selectors of unknown meaning: reported, not interpreted.
3. A layer may use a mode shift enabled in its parent action set.

Tests: `tests/unified/vdf_profile_tests.cpp` (synthetic fixtures, 20 000 deterministic mutations) in the portable ASan/UBSan matrix. Not done yet: activator timing, analog modes, layer composition, key names to scan codes, outputs. Windows, Wine, Proton and physical behaviour are untested.

## Français

`unified/vdf_profile.hpp` transforme un document lu par l'[analyseur VDF](VDF_PARSER.md) en un `Profile` en lecture seule : action sets, couches, groupe actif de chaque source physique, mode shifts activés, activators et bindings. **Aucun changement de comportement** : la DLL ne l'inclut pas, `unified/VERSION` est inchangé et rien n'est publié.

- **Contenu actif seulement :** un fichier Steam Input conserve d'anciens groupes désactivés. Seuls les groupes marqués `active` dans un preset, les mode shifts activés et les groupes auxquels ils renvoient sont compilés. Les `disabled_activators` sont ignorés.
- **Références :** un groupe de mode `reference` est suivi jusqu'à son contenu, même si la cible est elle-même marquée inactive. Les boucles et les cibles absentes sont signalées.
- **Routes :** chaque binding indique ce qu'il lui faut, pas ce qui est déjà réalisé : `output` (touche, souris, molette, bouton XInput), `internal` (mode shift, couche, action set), `nativeAction` (`game_action` de Steam Input : il faut une touche équivalente, GameInput ne peut pas l'émettre), `unresolved`.
- **Rien n'est deviné :** un contenu actif non résolu donne un diagnostic *bloquant* (code, ligne, numéro de groupe ; jamais de touche, de libellé ni de titre). Les actions natives numériques sont, elles, comptées dans `Summary`. `compile()` ne renvoie nul que pour un problème *fatal*.
- **Limites :** 64 sets, 256 sources par preset, 8192 groupes et 8192 bindings compilés.

Hypothèses tirées de fichiers observés, et non d'une documentation :

1. Dans `add_layer N`, `hold_layer N`, `remove_layer N` et `CHANGE_PRESET N`, `N` vaut l'id du preset plus un. La cible n'est acceptée que si l'id et la position dans le fichier concordent.
2. Les grandes valeurs de `CHANGE_PRESET` (comme 32766) sont des sélecteurs spéciaux de sens inconnu : signalées, pas interprétées.
3. Une couche peut utiliser un mode shift activé dans son action set parent.

Tests : `tests/unified/vdf_profile_tests.cpp` (fixtures synthétiques, 20 000 mutations déterministes) dans la matrice portable ASan/UBSan. Reste à faire : temporisation des activators, modes analogiques, composition des couches, noms de touches vers scancodes, sorties. Le comportement sous Windows, Wine, Proton et sur matériel n'est pas testé.
