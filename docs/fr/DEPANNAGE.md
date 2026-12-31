# Dépannage

[English](../en/TROUBLESHOOTING.md) · [Accueil](../../README.md)

Commencez toujours par le journal : `keyb-mapping-<nombre>.log`, à côté de la DLL. Un nouveau fichier est créé à chaque lancement.

```
find /userdata/roms/windows -name 'keyb-mapping-*.log' -mmin -60
```

## Lire le journal

| Ligne | Signification |
|---|---|
| `keyB-mapping 0.7.0 64-bit exe=… relay=16/19 xinput_hooks=14` | La DLL est chargée, relaie 16 des 19 fonctions (les autres n'existent pas dans ce Wine) et a redirigé XInput |
| `profile x.vdf sets=2 bindings=79 usable=81` | Profil lu ; `usable` compte les commandes et les mouvements de stick exécutés |
| `not performed: … x5` | Cinq éléments de ce type ne sont pas exécutés |
| `profile x.vdf refused: …, line 12` | Fichier abîmé ou qui n'est pas un profil Steam Input |
| `mapper active profile=… game_pad=…` | Le profil est en service ; voir [ce que voit le jeu](FONCTIONNEMENT.md#5-manette-virtuelle-ou-cachée) |
| `mapper idle: no usable profile` | Aucune commande utilisable : la DLL ne fait que relayer |
| `pad 0 found` / `pad 0 gone` | Manette vue / perdue |
| `foreground=1` / `foreground=0` | Le jeu est au premier plan ou non |
| `alive … keys=… refused=0 menus=3` | Compteurs toutes les 10 secondes ; `refused` et `menu_failures` doivent rester à 0 ; `menus` compte les menus affichés ; `menu_slowest_us` est le dessin le plus long, en microsecondes |
| `menu names: … game_actions=36 … keys_only=1` | Origine des noms des menus ; `keys_only` compte les entrées sans nom connu |

## Aucun journal

La DLL n'est pas chargée, ou son dossier n'est pas modifiable.

1. Est-elle à côté du **bon exécutable** ? Certains jeux ont un lanceur et un exécutable principal dans un sous-dossier.
2. La ligne `ENV=` contient-elle `version=n,b` ?
3. `autorun.cmd` contient-il **une seule** ligne `ENV=`, avec des fins de ligne Linux ?
4. L'architecture correspond-elle (`x64` ou `x86`) ? Relancez `check-game.sh`.
5. Le jeu utilise-t-il `version.dll` ? Lancez-le, puis tapez, avec le nom de son exécutable :

   ```
   for p in $(pgrep -f MonJeu.exe); do grep -o -i '[^ ]*version\.dll' /proc/$p/maps; done | sort -u
   ```

   Aucun résultat : ce jeu ne la charge pas, et keyB-mapping ne peut pas fonctionner avec lui. Un seul chemin, dans `system32` ou dans le dossier de Wine : c'est la DLL de Wine qui est utilisée, vérifiez la ligne `ENV=`.

## Le jeu ne démarre plus

Retirez `version.dll` et `;version=n,b`. Si le jeu redémarre, vérifiez l'architecture, et que vous n'avez pas écrasé une `version.dll` du jeu ou d'un autre mod.

## Le journal est là, mais rien ne réagit

- **`mapper idle`** : le profil n'offre rien d'utilisable. Lisez les lignes `not performed` qui le précèdent.
- **`native Steam Input action`** : le profil utilise les actions du jeu. Complétez [`native-actions.ini`](CONFIGURATION.md#actions-natives--native-actionsini).
- **`XInput output`** et `xinput_hooks=0` : le profil commande une manette, mais XInput n'a pas pu être redirigé.
- **Pas de `pad … found`** : Wine ne voit pas la manette en XInput. Vérifiez-la dans un autre jeu.
- **`foreground=0`** : une autre fenêtre est devant le jeu.

## Une commande agit deux fois

Le jeu lit aussi la manette, par un chemin que keyB-mapping ne redirige pas : DirectInput, SDL, HID ou GameInput (voir les [limites](FONCTIONNEMENT.md#5-manette-virtuelle-ou-cachée)). Désactivez la manette dans les options du jeu, si elles le permettent.

Vérifiez aussi que `keyb-mapping.ini` ne contient pas `HidePad=0`.

## Le jeu ne voit plus la manette

C'est voulu quand le profil n'utilise que le clavier et la souris (`game_pad=hidden`). Pour la laisser visible : `HidePad=0` dans `keyb-mapping.ini`.

## Mauvaise touche

- Le profil suppose les touches **par défaut** du jeu. Si vous les avez changées, modifiez le profil ou `native-actions.ini`.
- Certains jeux adaptent leurs touches à la disposition du clavier, d'autres non. Regardez dans les options du jeu quelle touche est attendue.

## Curseur trop rapide ou trop lent

Réglez `CursorSpeed` dans `keyb-mapping.ini`. Si le curseur bouge seul, augmentez `DeadZonePercent`.

## Le menu radial ne se voit pas

- **`menus=0` dans le journal :** aucun menu n'a été ouvert, ou `MenuOverlay=0` dans `keyb-mapping.ini`. Vérifiez que le profil contient un menu radial sur un stick.
- **`menus` augmente, mais rien à l'écran :** le jeu recouvre le menu. Passez-le en fenêtré sans bordure plutôt qu'en plein écran exclusif.
- **`menu_failures` augmente :** la fenêtre n'a pas pu être créée. Signalez-le.
- **Une trace reste un instant derrière une part qui bouge :** le jeu n'a pas encore redessiné cet endroit. Si cela vous gêne, mettez `MenuAnimation=0`.

Les commandes du menu fonctionnent même sans affichage : la première entrée est en haut, les suivantes dans le sens horaire.

## Le menu affiche des touches au lieu de noms

Ni le profil, ni `native-actions.ini`, ni un autre profil du dossier ne disent ce que font ces touches. Ajoutez-les à `native-actions.ini`, par exemple `map = key_press M` : voir [Menus radiaux](CONFIGURATION.md#menus-radiaux).

## Signaler un problème

Indiquez : le jeu, la version de Batocera ou de Wine, la manette, le lien ou le numéro du profil, la ligne `ENV=` et le journal. Relisez le journal avant de le publier : il contient le nom de l'exécutable et celui des profils.
