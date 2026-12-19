# Dépannage

🇬🇧 [English version](en/TROUBLESHOOTING.md)

Les problèmes sont classés **par ce que vous constatez**. Commencez toujours par la section 1 : elle dit si notre fichier est réellement utilisé par le jeu.

**Sommaire :**
1. [Notre fichier est-il bien utilisé ?](#dll-chargee)
2. [Aucun fichier journal n'apparaît](#pas-de-journal)
3. [Le journal existe, mais la manette ne répond pas](#chargee-sans-manette)
   - *Candidates :* [arrière-plan / Alt+Tab](#arriere-plan) · [volant](#volant) · [boutons mélangés](#correspondances)
4. [Le jeu ne démarre plus](#ne-demarre-plus)
5. [Manette en double, ou mauvaise manette](#doublons)
6. [Vibrations absentes, trop courtes ou qui ne s'arrêtent pas](#vibrations)
7. [La manette ne revient pas après un débranchement](#reconnexion)
8. [Les journaux prennent de la place](#place)
9. [Toujours bloqué ?](#bloque)

---

<a id="dll-chargee"></a>
## 1. Notre fichier est-il bien utilisé ?

Notre fichier écrit un **journal** lorsque sa fabrique (point d'entrée GameInput) est appelée, si la journalisation est activée et le dossier accessible en écriture. Vérifiez la date du fichier : un ancien journal n'est pas une preuve. Après avoir lancé puis quitté le jeu, regardez dans le dossier où vous avez copié `gameinput.dll` :

- **Un fichier `gameinput-unified-<nombres>.log` est apparu** → le jeu a bien chargé notre fichier et lui a demandé la manette. Cela ne prouve pas encore que tout fonctionne : si la manette ne marche pas, passez à la section 3.
- **Aucun fichier récent de ce type** → le chargement ou l'appel de la DLL n'est pas confirmé. Voir la section 2.

Le journal est un simple fichier texte : vous pouvez l'ouvrir avec n'importe quel éditeur. Les lignes utiles pour vous sont expliquées plus bas. Dans les premières lignes, vous trouverez notamment :

- `GameInput unified 1.0.0 requested=…` : la version de notre fichier ;
- `runtime_info … arch=x64 wine=1 …` : `arch` indique la version 64 ou 32 bits utilisée, et `wine=1` indique que le jeu tourne sous Wine/Proton (`wine=0` sous Windows).

> Le journal est créé sauf si vous l'avez désactivé (`Enabled=false` dans `gameinput.ini`, ou `GAMEINPUT_LOGGING=0` dans les options de lancement). Il faut aussi que le dossier soit accessible en écriture.

<a id="pas-de-journal"></a>
## 2. Aucun fichier journal n'apparaît

Vérifiez dans l'ordre :

1. **Les 3 fichiers sont-ils dans le bon dossier ?** Ils doivent être à côté du **vrai** programme du jeu, pas du lanceur. Pour les jeux Unreal Engine, c'est souvent `Binaries/Win64/`. Voir [Préparer → trouver le bon sous-dossier](installer/PREPARER.md#dossier).
2. **La ligne de lancement est-elle bien en place ?** (Linux uniquement.) Dans Steam : `WINEDLLOVERRIDES="gameinput=n,b" %command%`, avec les guillemets droits `"` (pas `« »` ni `“ ”`), et `%command%` à la fin. Sur Batocera : la ligne `ENV=` d'`autorun.cmd`. Dans Heroic/Lutris : la variable du **jeu** (pas les réglages généraux).
3. **Bonne version, 64 ou 32 bits ?** <a id="mauvaise-architecture"></a>Vérifiez l'architecture réelle de l'exécutable avant de changer d'archive. Une mauvaise architecture peut provoquer un échec de chargement, un repli vers builtin ou empêcher le démarrage. Voir [Préparer → 64 ou 32 bits](installer/PREPARER.md#architecture).
4. **Les fichiers ont-ils été renommés ?** Ils doivent s'appeler exactement `gameinput.dll`, `SDL3.dll`, `gameinput.ini`. Attention à Windows qui peut masquer les extensions : un fichier affiché `gameinput.dll` peut en réalité s'appeler `gameinput.dll.dll`.
5. **Le dossier est-il accessible en écriture ?** Sur certains formats (jeu compressé en lecture seule sur Batocera, dossier protégé), le journal ne peut pas être créé. Le fichier peut alors fonctionner sans journal : testez la manette.
6. **Le jeu utilise-t-il vraiment GameInput ?** Si la manette ne fonctionnait pas déjà pour une autre raison, notre fichier n'y peut rien. Sous Windows, un jeu peut charger GameInput depuis le système et ignorer un fichier posé dans son dossier (voir [Windows](installer/WINDOWS.md#verifier)).

<a id="chargee-sans-manette"></a>
## 3. Le journal existe, mais la manette ne répond pas

Ouvrez le fichier `gameinput-unified-….log` et cherchez les mots suivants (Ctrl+F) :

| Vous trouvez… | Ce que ça veut dire | Que faire |
|---|---|---|
| `backend selected=` | Notre fichier a démarré correctement. | Regardez s'il y a aussi des lignes `connect id=` (ci-dessous). |
| `connect id=` | Une manette a été publiée par le runtime. Les identifiants de périphérique éventuels ne prouvent pas son identité physique ni que le jeu utilise la lecture. | Notre fichier fournit bien la manette. Si le jeu ne réagit toujours pas, essayez `Mode=SDL3` (voir [Réglages](REGLAGES.md)) et changez le réglage **Steam Input** du jeu, un seul changement à la fois. |
| `backend selected=` mais **aucun** `connect id=` | Notre fichier fonctionne, mais ne présente **aucune** manette au jeu. | Branchez la manette **avant** de lancer le jeu. Vérifiez qu'elle fonctionne dans un autre jeu sous le même Proton. Changez le réglage **Steam Input**. Regardez la ligne suivante du tableau. |
| `hybrid candidate provider=sdl3` (mode Hybride), **sans** ligne `connect id=` | SDL3 voit votre manette, mais XInput ne la voit pas. En mode Hybride, seul XInput fournit la manette au jeu. | Passez en **`Mode=SDL3`** (c'est exactement le cas prévu pour ce réglage), ou gardez l'Hybride avec `Priority=SDL3,XInput`. |
| `SDL local load failed hr=8007007e` | `SDL3.dll` est introuvable : il n'est pas dans le même dossier que `gameinput.dll`. | Copiez `SDL3.dll` depuis **la même archive**, ou passez en `Mode=XInput`, qui n'en a pas besoin. |
| `SDL local load failed hr=800700c1` | `SDL3.dll` n'est pas de la bonne version (32/64 bits). | Recopiez `SDL3.dll` depuis **la même archive** que `gameinput.dll`. |
| `SDL local load failed hr=800700aa` | Le jeu utilise **déjà son propre SDL3**, chargé depuis un autre endroit. | Passez en **`Mode=XInput`**. |
| `backend failed=… hr=8007051a` | Un `SDL3.dll` d'une **autre version** que celle fournie a été trouvé (souvent celui du jeu). | Si vous aviez remplacé le `SDL3.dll` du jeu, remettez l'original et passez en `Mode=XInput`. Sinon, recopiez celui de l'archive. |
| `backend selection failed` | Aucune méthode n'a pu démarrer. | Regardez les lignes juste au-dessus (souvent l'un des cas SDL ci-dessus). En dernier recours, essayez `Mode=XInput`, puis [partagez le résultat](SIGNALER_UN_RESULTAT.md). |
| `invalid Backend/Hybrid configuration` | Le fichier `gameinput.ini` contient une valeur incorrecte. | Remettez le `gameinput.ini` d'origine de l'archive, puis refaites un seul changement à la fois. |

> Les codes HRESULT sont des indices, pas des diagnostics exclusifs (par exemple une dépendance SDL3 manquante peut aussi empêcher son chargement). Les autres lignes du journal (`heartbeat`, `history_device`, `adjacent`, `correlation`…) sont destinées aux développeurs. Vous n'avez pas besoin de les comprendre.

<a id="arriere-plan"></a>
### La manette ne répond plus après un Alt+Tab, ou alors que le jeu est visible (candidates 1.3.0-rc.1 et suivantes)

Avec la **1.3.0-rc.1**, ou avec `FocusPolicy=Honor` à partir de la 1.4.0-rc.1, la manette est mise au repos, si le jeu le demande, quand une **autre** fenêtre passe au premier plan : c'est voulu, elle revient quand vous revenez au jeu (cliquez dans sa fenêtre si besoin). Le journal contient alors `focus background` puis `focus foreground`. Si la manette reste muette alors que le jeu est au premier plan, ou si `focus background` apparaît sans que vous ayez changé de fenêtre, mettez `FocusPolicy=Ignore` dans la section `[Input]` de `gameinput.ini` (valeur par défaut depuis la 1.4.0-rc.1, voir [Réglages](REGLAGES.md#arriere-plan)) et [signalez-le](SIGNALER_UN_RESULTAT.md).

<a id="volant"></a>
### Le volant n'est pas reconnu, ou les pédales sont inversées (candidate 1.5.0-rc.1)

1. Vérifiez `Mode=Hybrid` ou `Mode=SDL3` dans `gameinput.ini` (pas `XInput`) et `Joysticks=true` dans la section `[Input]`.
2. Cherchez `joystick connect` dans le journal. Absente : Wine/Proton ne montre pas le volant à SDL3 ; vérifiez qu'il fonctionne dans un autre jeu sous le même Proton. Présente avec `family=generic` : le volant est vu comme un contrôleur générique ; ses axes et boutons restent disponibles pour les jeux qui proposent leur propre configuration des commandes.
3. Accélérateur ou frein « enfoncés » au repos : mettez `InvertPedals=true` dans la section `[Wheel]`.
4. Pas de retour de force : la ligne `joystick connect` se termine par `ffb=0x0` quand Wine n'expose pas le retour de force du volant. [Signalez-le](SIGNALER_UN_RESULTAT.md) avec le modèle du volant.

<a id="correspondances"></a>
### Boutons mélangés, ou manette vue comme « joystick » (candidate 1.6.0-rc.1)

1. Avec `Mode=SDL3` ou `Mode=Hybrid`, cherchez `sdl device` dans le journal : une ligne par appareil vu par SDL. `driver=xinput` et `PID=028e` : Wine présente la manette comme une manette Xbox 360 (réglage Proton habituel). `driver=hidapi` ou `directinput` avec le vrai `VID`/`PID` : la manette arrive en données brutes (mode HID brut de Proton).
2. `role=joystick` et `mapping=none` : SDL ne sait pas que c'est une manette. `role=gamepad` mais boutons mélangés : la correspondance utilisée est fausse.
3. Dans les deux cas, vérifiez que `gamecontrollerdb.txt` (fourni) est bien à côté de `gameinput.dll` et que `gameinput.ini` contient `MappingsFile=gamecontrollerdb.txt` (voir [Réglages → manette mal reconnue](REGLAGES.md#correspondances)), relancez et vérifiez `mapping=file`. Manette en `driver=hidapi` ou `directinput` (mode HID brut) : passez en `Mode=SDL3`, ou mettez `Priority=SDL3,XInput` en Hybride. Avec le réglage fourni (`Priority=XInput,SDL3`), une manette que XInput ne voit pas n'est jamais présentée au jeu, même avec `mapping=file` ; à partir de la candidate 1.7.1, le journal l'indique par une ligne `hybrid hint`.
4. Toujours rien : copiez la valeur `guid=` de la ligne `sdl device` et créez une ligne `guid,Nom de la manette,a:b0,b:b1,…,platform:Windows,` en fin de fichier (l'outil SDL2 Gamepad Tool aide à trouver les numéros des boutons). Une ligne du fichier communautaire ne s'applique que si son GUID correspond exactement, y compris le pilote : une ligne écrite pour `directinput` ne sert pas si la manette arrive par `hidapi`. Ou [signalez-le](SIGNALER_UN_RESULTAT.md) avec cette ligne du journal.
5. `sdl mappings … status=missing` : le fichier n'est pas à côté de `gameinput.dll`, ou son nom ne correspond pas à `MappingsFile`.
6. Candidate 1.7.0-rc.1 : manette en `driver=hidapi` avec des boutons mal placés → dans `gameinput.ini`, section `[SDL3Devices]`, remplacez `hidapi` par `directinput` sur la ligne de cette manette et relancez (voir [Réglages → HIDAPI ou DirectInput](REGLAGES.md#pilote-hid)).

Les manettes Bluetooth ne passent pas en mode HID brut sous Proton : gardez le réglage Proton habituel (SDL activé) pour elles.

<a id="ne-demarre-plus"></a>
## 4. Le jeu ne démarre plus

1. **Retirez notre fichier** ([Désinstaller](installer/DESINSTALLER.md)) et vérifiez que le jeu redémarre comme avant. Si ce n'est pas le cas, le problème vient d'ailleurs (mise à jour du jeu ou de Proton…).
2. S'il redémarre sans notre fichier, réessayez en vérifiant **64/32 bits** et le **dossier**.
3. Vérifiez que vous n'avez **pas remplacé un `SDL3.dll` qui appartenait au jeu**. Si c'est le cas, remettez l'original (ou utilisez **Vérifier l'intégrité des fichiers** dans Steam) et suivez la consigne `Mode=XInput` de [Préparer](installer/PREPARER.md#dossier).
4. Toujours en échec ? C'est une information précieuse : [partagez le résultat](SIGNALER_UN_RESULTAT.md) en précisant le jeu, le système et la version de Proton.

<a id="doublons"></a>
## 5. Manette en double, ou mauvaise manette

- Le réglage fourni ne présente au jeu que les manettes vues par XInput : SDL3 ne fait qu'observer, il n'ajoute pas de doublon. (À partir des candidates 1.5, SDL3 présente aussi les volants et autres contrôleurs qui ne sont pas des manettes ; un jeu qui ne demande que des manettes ne les voit pas.)
- Un doublon peut venir de **Steam Input**, qui peut présenter une manette virtuelle en plus de la vraie. Changez le réglage **Steam Input** du jeu (Propriétés → Manette), un seul changement à la fois.
- Plusieurs manettes branchées : pour un premier essai, n'en branchez **qu'une seule**.
- Si vous aviez passé le réglage à `Mode=SDL3`, revenez au réglage fourni (`Mode=Hybrid`) pour comparer.

<a id="vibrations"></a>
## 6. Vibrations absentes, trop courtes ou qui ne s'arrêtent pas

- **Trop courtes :** par défaut, chaque demande de vibration du jeu dure **250 millisecondes**. Certains jeux demandent une vibration longue une seule fois : elle paraît alors coupée trop tôt. Essayez `PulseMs=500`, puis `PulseMs=1000` dans `gameinput.ini` (voir [Réglages](REGLAGES.md#vibrations)).
- **Absentes :** vérifiez que votre manette vibre dans un autre jeu sous Linux. Certaines manettes (ou certains modes Bluetooth) ne transmettent pas les vibrations.
- **Qui ne s'arrêtent pas :** ce n'est pas le comportement attendu. Quittez le jeu, éteignez la manette, et [signalez-le](SIGNALER_UN_RESULTAT.md) en précisant ce que vous faisiez.
- Les vibrations des **gâchettes** (manettes Xbox One/Series) ne sont pas garanties.

<a id="reconnexion"></a>
## 7. La manette ne revient pas après un débranchement

Après un rebranchement, la manette peut mettre **un court instant** à réapparaître. Certains jeux affichent un message « manette déconnectée » et demandent d'appuyer sur un bouton : faites-le. Si elle ne revient jamais, notez **USB ou Bluetooth** et [signalez-le](SIGNALER_UN_RESULTAT.md).

<a id="place"></a>
## 8. Les journaux prennent de la place

Chaque processus qui appelle notre DLL avec journalisation activée peut créer **un nouveau** fichier `gameinput-unified-….log`, de **64 Mio au maximum** par défaut (réglable avec `MaxFileMiB`, voir [Réglages](REGLAGES.md)). Un plafond atteint ou une erreur d'écriture peut interrompre les diagnostics ; la taille n'est pas un quota global. Les anciens fichiers **ne sont jamais supprimés automatiquement** (pour ne jamais effacer une information utile au diagnostic).

- Vous pouvez **supprimer sans risque** les anciens journaux dont vous n'avez plus besoin.
- Pour ne plus en créer du tout : dans `gameinput.ini`, mettez `Enabled=false` sous `[Logging]`. Vous perdrez alors le moyen de vérifier que tout fonctionne.

<a id="bloque"></a>
## 9. Toujours bloqué ?

[Partagez votre résultat](SIGNALER_UN_RESULTAT.md), même incomplet. Indiquez au minimum : le jeu, votre système, la version de Proton, le modèle de manette (USB ou Bluetooth), ce que vous avez essayé, et les informations techniques pertinentes, après relecture. Ne publiez aucun journal brut. Pour de longues sessions, voir [diagnostics avancés](REGLAGES.md#diagnostics-avances).
