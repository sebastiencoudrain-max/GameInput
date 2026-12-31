# Configuration

[English](../en/CONFIGURATION.md) · [Accueil](../../README.md)

Quatre fichiers, tous placés à côté de la DLL. Seul le premier est nécessaire.

| Fichier | Rôle |
|---|---|
| `*.vdf` | Le profil Steam Input : c'est lui qui définit les commandes |
| `keyb-mapping.ini` | Options (facultatif) |
| `native-actions.ini` | Ce que font les touches du jeu : fait fonctionner les profils officiels et donne leur nom aux menus (facultatif) |
| `menu-labels.ini` | D'autres noms pour les menus radiaux, si vous en voulez (facultatif) |

## Trouver un profil

**Sur [SteamInputDB](https://www.steaminputdb.com/) :** cherchez le jeu, ouvrez une configuration, puis cliquez sur **Download .vdf**. L'adresse d'une page a la forme `https://www.steaminputdb.com/config/<numéro>`.

**Depuis votre Steam :** une configuration que vous avez créée ou enregistrée est aussi un fichier `.vdf`, dans les dossiers de Steam.

Pour bien choisir :

- Prenez un profil pour manette **Xbox 360, Xbox One ou générique**. Ceux du Steam Deck, du Steam Controller ou de la DualSense utilisent des pavés tactiles, un gyroscope ou des boutons arrière qu'une manette XInput n'a pas.
- Les profils « Keyboard Inputs » et « Mouse Inputs » conviennent aux jeux sans prise en charge de la manette.
- Les profils « Gamepad » conviennent aux jeux qui lisent la manette par XInput.
- Les profils **officiels** utilisent souvent des actions propres au jeu : voir plus bas.

Un profil appartient à son auteur : ne le redistribuez pas sans son accord.

## Quel profil est utilisé

1. Celui indiqué par `Profile=` dans `keyb-mapping.ini` ;
2. sinon `keyb-mapping.vdf` ;
3. sinon, parmi tous les `.vdf` du dossier, celui qui offre le plus de commandes utilisables.

Le journal indique le choix et, pour chaque fichier, ce qui n'est pas exécuté.

## `keyb-mapping.ini`

```ini
[KeyBMapping]
; Nom du profil à utiliser (nom de fichier seul, sans dossier)
;Profile=mon_profil.vdf
; Vitesse du curseur, stick à fond, en pixels par seconde (50 à 10000)
CursorSpeed=1100
; Zone morte du stick utilisé comme souris, en pour cent (0 à 90)
DeadZonePercent=24
; 1 cache la vraie manette au jeu quand le profil n'utilise que le clavier et
; la souris, 0 la laisse visible
HidePad=1
; Menus radiaux à l'écran : 1 oui, 0 non
MenuOverlay=1
; Taille d'un menu, en pour cent de la hauteur du jeu (20 à 90)
MenuSize=50
; Couleur de l'entrée visée, comme sur le web (rouge, vert, bleu)
MenuColor=FFB938
; 1 : les parts bougent, 0 : elles changent d'un coup
MenuAnimation=1
```

`CursorSpeed` est multiplié par la sensibilité écrite dans le profil (100 = inchangé).

## Actions natives : `native-actions.ini`

Certains jeux sont conçus pour Steam Input. Leurs profils officiels ne disent pas « touche G », mais « creuser ». Seul Steam peut transmettre ces actions au jeu. keyB-mapping les remplace par la touche ou la souris que **vous** indiquez.

1. Lancez le jeu une fois avec le profil. Si des actions n'ont pas d'équivalent, la DLL écrit `native-actions.template.ini`, avec la liste des actions et leur titre.
2. Complétez la partie droite avec les touches du jeu (menu Options du jeu, ou son manuel).
3. Enregistrez le fichier sous le nom `native-actions.ini`.

```ini
[NativeActions]
; une touche
dig_tool = key_press G
; une combinaison
radiation_overlay = key_press LEFT_SHIFT + key_press F4
; la souris ; hold_repeats répète tant que le bouton est maintenu
select = mouse_button LEFT
zoom_in = mouse_wheel SCROLL_UP hold_repeats
; un stick : quatre touches (haut bas gauche droite) ou le curseur (pixels par seconde)
Camera = keys W S A D
Cursor = cursor 1100
; laissé vide : action volontairement ignorée
photo_mode =
```

Une action sans équivalent reste inactive. Rien n'est deviné.

Vous pouvez ajouter des lignes pour des touches que le profil n'appelle pas par leur action, par exemple `base = key_press 1` : elles servent à nommer les [menus radiaux](#menus-radiaux).

**Noms des touches :** `A` à `Z`, `0` à `9`, `F1` à `F12`, `SPACE`, `RETURN`, `ESCAPE`, `TAB`, `BACKSPACE`, `INSERT`, `DELETE`, `HOME`, `END`, `PAGE_UP`, `PAGE_DOWN`, `UP_ARROW`, `DOWN_ARROW`, `LEFT_ARROW`, `RIGHT_ARROW`, `LEFT_SHIFT`, `RIGHT_SHIFT`, `LEFT_CONTROL`, `RIGHT_CONTROL`, `LEFT_ALT`, `RIGHT_ALT`, `DASH`, `EQUALS`, `COMMA`, `PERIOD`, `SEMICOLON`, `FORWARD_SLASH`, `BACKSLASH`, `LEFT_BRACKET`, `RIGHT_BRACKET`, `SINGLE_QUOTE`, `BACK_TICK`, `KEYPAD_0` à `KEYPAD_9`, `KEYPAD_PLUS`, `KEYPAD_DASH`, `KEYPAD_ENTER`. **Souris :** `LEFT`, `RIGHT`, `MIDDLE`, `BACK`, `FORWARD`. **Molette :** `SCROLL_UP`, `SCROLL_DOWN`, `SCROLL_LEFT`, `SCROLL_RIGHT`.

## Menus radiaux

Un menu s'affiche tant que vous tenez le bouton qui l'ouvre. L'entrée visée se détache de la roue et s'éclaire ; son nom est repris au centre. Un menu placé directement sur un stick s'affiche dès que vous poussez le stick. Quand les deux sticks ont un menu, ils s'affichent côte à côte.

### Les noms sont trouvés automatiquement

Beaucoup de profils n'indiquent qu'une touche, sans nom. keyB-mapping cherche alors ce que fait cette touche. Pour chaque entrée, elle prend le premier nom trouvé dans cet ordre :

1. le libellé de l'entrée dans le profil, ou le titre de l'action native ;
2. le libellé de la même touche ailleurs dans le profil ;
3. l'action qui utilise cette touche dans `native-actions.ini` : `oxygen_overlay = key_press F1` donne « Oxygen overlay » à l'entrée F1 ;
4. le libellé de la même touche dans un autre profil `.vdf` du dossier ;
5. à défaut, la touche elle-même.

Un mot répété par la plupart des entrées d'un menu (« overlay », « tool »…) est retiré. Les noms sont dans la langue du profil, le plus souvent l'anglais. La ligne `menu names` du journal indique leur origine.

Un jeu sans libellés, sans `native-actions.ini` et sans autre profil montrera donc ses touches : un petit `native-actions.ini` suffit alors à nommer les menus de tous les profils de ce jeu.

### Choisir d'autres noms (facultatif)

`menu-labels.ini` passe avant tout le reste, par exemple pour traduire. S'il manque des noms, la DLL écrit `menu-labels.template.ini`, qui peut servir de point de départ.

```ini
; numéro du groupe dans le profil
[19]
1 = Base
2 = Oxygène
```

## Ce qui est pris en charge

| Élément du profil | État |
|---|---|
| Boutons, croix, sticks, gâchettes (appui léger et complet), bord du stick | Oui |
| Touches, combinaisons, boutons et molette de la souris | Oui |
| Stick en souris, stick en croix | Oui |
| Appuis normal, léger, long, double, au début, au relâchement ; répétition ; cycle | Oui |
| Mode shifts, changement de jeu de commandes (action set), groupes de référence | Oui |
| Couches d'actions : appliquer, maintenir, retirer | Oui |
| Menus radiaux sur un stick, quatre styles d'activation, affichage à l'écran | Oui |
| Boutons, sticks et gâchettes de manette (`xinput_button`…) | Oui, si le jeu lit la manette par XInput |
| Actions natives du jeu | Oui, avec `native-actions.ini` |
| Fichiers de version 2 et 3 | Oui |
| Accords (chords), menus tactiles | Pas encore |
| Pavés tactiles, gyroscope, boutons arrière | Non : absents d'une manette XInput |
| Commandes propres à Steam (capture, clavier virtuel…) | Non |

Ce qui n'est pas exécuté est compté dans le journal, jamais remplacé par autre chose.

## Points déduits de fichiers réels

Valve ne documente pas tout le format. Ces règles viennent de l'observation de profils et peuvent se révéler fausses dans certains cas :

- les entrées d'un menu radial tournent dans le sens horaire, la première en haut ;
- les styles d'activation des menus sont numérotés de 0 à 3 dans l'ordre de la documentation de Valve ;
- dans une couche, un groupe marqué `layer` ne remplace que les commandes qu'il définit ; sans cette marque, il remplace tout le groupe ;
- une commande déjà tenue quand une couche s'applique garde son action jusqu'au relâchement ;
- `CHANGE_PRESET 32766` désigne l'autre jeu de commandes quand il y en a exactement deux ;
- l'appui normal attend la fin d'un appui long ou double possible, sauf si le profil le déclare non interruptible ; durées par défaut : 0,5 s et 0,3 s.

Si un profil se comporte autrement dans Steam, signalez-le avec le numéro du profil.
