# VDF parser (internal, not wired into the DLL) / Analyseur VDF (interne, non relié à la DLL)

## English

`unified/vdf.hpp` reads Steam Input controller configurations (Valve KeyValues text, `.vdf`). It is the first building block of a planned opt-in, per-game mapper. **No runtime behaviour changes**: the DLL does not include it, `unified/VERSION` is unchanged and nothing is released.

- **Lossless for editing:** order, duplicate keys, unknown fields, `//` comments, `[$CONDITION]` suffixes and several top-level pairs are kept. Strings are stored raw (escapes are not decoded); `unescape()` decodes `\n`, `\t`, `\\` and `\"` on request. `serialize()` writes the canonical tab layout; a canonical document round-trips byte for byte.
- **Bounded:** default limits are 4 MiB per document, 64 nested blocks, 200 000 nodes and 64 KiB per key or value (`Limits`). Errors carry a code, a line and a column; a failed parse returns no partial document.
- **No file inclusion:** `#include` and `#base` are ordinary keys and are never followed. NUL bytes are refused. Case-insensitive ASCII key lookup, as in Valve's KeyValues.
- **Never logged:** values must not reach the journal.
- **Tests:** `tests/unified/vdf_tests.cpp` (synthetic fixtures only, no user profile is stored in this repository), including a deterministic 20 000-case mutation run, in the portable ASan/UBSan matrix.

Next step: the [profile compiler](VDF_PROFILE.md). Not done yet: activators, analog modes, layer stack, outputs. Windows, Wine, Proton and physical behaviour are untested.

## Français

`unified/vdf.hpp` lit les configurations de manette Steam Input (texte Valve KeyValues, `.vdf`). C'est la première brique d'un futur mappage optionnel, par jeu. **Aucun changement de comportement** : la DLL ne l'inclut pas, `unified/VERSION` est inchangé et rien n'est publié.

- **Sans perte pour l'édition :** ordre, clés en double, champs inconnus, commentaires `//`, suffixes `[$CONDITION]` et plusieurs paires de premier niveau sont conservés. Les chaînes sont gardées brutes (échappements non décodés) ; `unescape()` décode `\n`, `\t`, `\\` et `\"` à la demande. `serialize()` écrit la mise en forme canonique à tabulations ; un document canonique se relit à l'identique, octet pour octet.
- **Borné :** limites par défaut de 4 Mio par document, 64 blocs imbriqués, 200 000 nœuds et 64 Kio par clé ou valeur (`Limits`). Les erreurs donnent un code, une ligne et une colonne ; un échec ne renvoie aucun document partiel.
- **Aucune inclusion de fichier :** `#include` et `#base` sont des clés ordinaires, jamais suivies. Les octets NUL sont refusés. Recherche de clés insensible à la casse (ASCII), comme KeyValues de Valve.
- **Jamais journalisé :** aucune valeur ne doit atteindre le journal.
- **Tests :** `tests/unified/vdf_tests.cpp` (fixtures synthétiques uniquement, aucun profil d'utilisateur n'est stocké dans ce dépôt), dont 20 000 mutations déterministes, dans la matrice portable ASan/UBSan.

Étape suivante : le [compilateur de profil](VDF_PROFILE.md). Reste à faire : activators, modes analogiques, pile de couches, sorties. Le comportement sous Windows, Wine, Proton et sur matériel n'est pas testé.
