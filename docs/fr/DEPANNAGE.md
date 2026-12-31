# Dépannage

[English](../en/TROUBLESHOOTING.md) · [Accueil](../../README.md)

Commencez toujours par le journal : `keyb-mapping-<nombre>.log`, à côté de la DLL. Un nouveau fichier est créé à chaque lancement.

```
find /userdata/roms/windows -name 'keyb-mapping-*.log' -mmin -60
```

## Lire le journal

| Ligne | Signification |
|---|---|
| `keyB-mapping 0.4.0 64-bit exe=… loaded_as=version.dll relay=16` | La DLL est chargée, sous ce nom, et relaie 16 fonctions |
| `profile x.vdf sets=2 bindings=79 usable=81` | Profil lu ; `usable` compte les commandes et les mouvements de stick exécutés |
| `not performed: … x5` | Cinq éléments de ce type ne sont pas exécutés |
| `profile x.vdf refused: …, line 12` | Fichier abîmé ou qui n'est pas un profil Steam Input |
| `mapper active profile=… game_pad=…` | Le profil est en service ; voir [ce que voit le jeu](FONCTIONNEMENT.md#5-manette-virtuelle-ou-cachée) |
| `mapper idle: no usable profile` | Aucune commande utilisable : la DLL ne fait que relayer |
| `pad 0 found` / `pad 0 gone` | Manette vue / perdue |
| `foreground=1` / `foreground=0` | Le jeu est au premier plan ou non |
| `alive … keys=… refused=0` | Compteurs toutes les 10 secondes ; `refused` doit rester à 0 |

## Aucun journal

La DLL n'est pas chargée, ou son dossier n'est pas modifiable.

1. Est-elle à côté du **bon exécutable** ? Certains jeux ont un lanceur et un exécutable principal dans un sous-dossier.
2. Le nom dans `WINEDLLOVERRIDES` est-il celui du fichier, sans `.dll` ?
3. `autorun.cmd` contient-il **une seule** ligne `ENV=`, avec des fins de ligne Linux ?
4. L'architecture correspond-elle (`x64` ou `x86`) ? Relancez `find-dll-name.sh`.
5. Le jeu charge-t-il ce nom ? Essayez `version`, ou la commande de vérification du [guide d'installation](INSTALLATION.md#1-trouver-larchitecture-et-le-nom).

## Le jeu ne démarre plus

Retirez la DLL et son nom de la ligne `ENV=`. Si le jeu redémarre, essayez un autre nom ou l'autre architecture. Vérifiez que vous n'avez pas écrasé une DLL du jeu.

## Le journal est là, mais rien ne réagit

- **`mapper idle`** : le profil n'offre rien d'utilisable. Lisez les lignes `not performed` qui le précèdent.
- **`native Steam Input action`** : le profil utilise les actions du jeu. Complétez [`native-actions.ini`](CONFIGURATION.md#actions-natives--native-actionsini).
- **`XInput output (needs an xinput DLL name)`** : le profil commande une manette. Installez la DLL sous un nom `xinput`.
- **Pas de `pad … found`** : Wine ne voit pas la manette en XInput. Vérifiez-la dans un autre jeu.
- **`foreground=0`** : une autre fenêtre est devant le jeu.

## Une commande agit deux fois

Le jeu lit aussi la manette. Installez la DLL sous le nom `xinput` que le jeu utilise : avec un profil clavier et souris, la manette lui sera cachée. Vous pouvez aussi désactiver la manette dans les options du jeu.

Si le jeu la lit autrement (DirectInput, SDL, GameInput), keyB-mapping ne peut pas la cacher.

## Le jeu ne voit plus la manette

C'est voulu quand le profil n'utilise que le clavier et la souris (`game_pad=hidden`). Pour la laisser visible : `HidePad=0` dans `keyb-mapping.ini`.

## Mauvaise touche

- Le profil suppose les touches **par défaut** du jeu. Si vous les avez changées, modifiez le profil ou `native-actions.ini`.
- Certains jeux adaptent leurs touches à la disposition du clavier, d'autres non. Regardez dans les options du jeu quelle touche est attendue.

## Curseur trop rapide ou trop lent

Réglez `CursorSpeed` dans `keyb-mapping.ini`. Si le curseur bouge seul, augmentez `DeadZonePercent`.

## Le menu radial ne se voit pas

L'affichage à l'écran n'existe pas encore. La première entrée est en haut, puis les suivantes dans le sens horaire.

## Signaler un problème

Indiquez : le jeu, la version de Batocera ou de Wine, la manette, le nom donné à la DLL, le lien ou le numéro du profil, la ligne `ENV=` et le journal. Relisez le journal avant de le publier : il contient le nom de l'exécutable et celui des profils.
