# Réglages (`gameinput.ini`)

🇬🇧 [English version](en/SETTINGS.md)

**Pour la plupart des joueurs, il n'y a rien à régler.** Le fichier `gameinput.ini` fourni est déjà configuré avec les réglages recommandés. Ne le modifiez que si un guide ou la page [Dépannage](DEPANNAGE.md) vous le conseille.

## Comment modifier le fichier

1. **Fermez le jeu.** Les réglages ne sont lus qu'au lancement.
2. Ouvrez `gameinput.ini` (dans le dossier du jeu) avec un **éditeur de texte simple** : Kate, Gedit, Bloc-notes, Notepad++…
3. Changez **une seule valeur à la fois**, enregistrez, relancez le jeu.
4. En cas de doute, recopiez le `gameinput.ini` d'origine depuis l'archive téléchargée.

Une ligne qui commence par `;` est un commentaire : elle est ignorée.

> ⚠️ N'ajoutez jamais d'explication **sur la même ligne** qu'un réglage (par exemple `Mode=XInput ; test`) : la valeur serait mal lue, et notre fichier refuserait de démarrer. Seule exception : les lignes de `[SDL3Devices]` (candidate 1.7), écrites automatiquement avec le nom de la manette après `;`.

## Les réglages utiles aux joueurs

### 1. La méthode de lecture de la manette — `[Backend]` `Mode=`

| Valeur | En clair | Quand l'utiliser |
|---|---|---|
| `Hybrid` | **Réglage fourni.** La manette est fournie au jeu par **XInput**. SDL3 démarre en parallèle, mais **seulement pour observer** et enrichir le journal (à partir des candidates 1.5, SDL3 présente aussi les volants et autres contrôleurs, voir section 5). Une manette que XInput ne voit pas (mode HID brut de Proton) n'est pas présentée au jeu : utilisez alors `Mode=SDL3`, ou gardez `Mode=Hybrid` avec `Priority=SDL3,XInput` (SDL3 présente alors les manettes, XInput observe). Nécessite `SDL3.dll`. | Par défaut. |
| `XInput` | XInput seul, la méthode la plus éprouvée sous Proton/Wine. Le jeu voit les mêmes manettes qu'en Hybride, mais **sans besoin de `SDL3.dll`**. | Si le jeu fournit déjà son propre `SDL3.dll`, ou si le journal signale un problème avec SDL3. |
| `SDL3` | SDL3 seul : c'est **SDL3 qui fournit la manette** au jeu. Il reconnaît beaucoup de modèles. Nécessite `SDL3.dll`. | Si votre manette **n'est pas détectée** avec le réglage fourni (voir [Dépannage](DEPANNAGE.md#chargee-sans-manette)). |
| `Auto` | Essaie la première méthode de la ligne `Priority=`, puis la seconde si la première **ne démarre pas** (pas si elle démarre sans trouver de manette). | Rarement utile pour un joueur. |

Exemple, pour passer en SDL3 seul :

```ini
[Backend]
Mode=SDL3
```

> **Astuce Steam, sans toucher au fichier :** pour essayer une méthode le temps d'une partie, ajoutez `GAMEINPUT_BACKEND=SDL3` (ou `XInput`, `Hybrid`, `Auto`) au début des options de lancement :
> `GAMEINPUT_BACKEND=SDL3 WINEDLLOVERRIDES="gameinput=n,b" %command%`
> Tant qu'elle est présente, cette valeur remplace celle du fichier. Une valeur mal orthographiée est **ignorée sans avertissement** : le réglage du fichier reste alors en vigueur.

<a id="vibrations"></a>
### 2. La durée des vibrations — `[Rumble]` `PulseMs=`

Chaque demande de vibration du jeu dure **250 millisecondes** (un quart de seconde) par défaut. Si les vibrations vous semblent coupées trop tôt, augmentez la valeur :

```ini
[Rumble]
PulseMs=500
```

Valeurs acceptées : de `1` à `1000`. Essayez `500`, puis `1000`. Une valeur incorrecte est remplacée par 250.

### 3. Le journal — `[Logging]`

```ini
[Logging]
Enabled=true
MaxFileMiB=64
HeartbeatMs=5000
```

- `Enabled=true` (**fourni**, et valeur par défaut) : un journal peut être créé lors de l'appel de la DLL si le dossier est accessible en écriture. C'est lui qui permet de vérifier que notre fichier est chargé et d'aider au diagnostic. `false` : aucun journal.
- `MaxFileMiB` : taille maximale **de chaque journal**, en mébioctets (Mio) (de `16` à `1024`, **64** par défaut).
- `HeartbeatMs` : fréquence des bilans écrits dans le journal, en millisecondes (de `1000` à `60000`, **5000** par défaut). À ne modifier qu'à la demande de l'équipe.

Les anciens journaux ne sont **jamais effacés automatiquement**. Vous pouvez les supprimer vous-même. Voir [Dépannage → place](DEPANNAGE.md#place).

Astuce Steam : `GAMEINPUT_LOGGING=0` (ou `1`) dans les options de lancement remplace `Enabled`.

<a id="arriere-plan"></a>
### 4. Le jeu en arrière-plan — `[Input]` `FocusPolicy=` (candidates 1.3.0-rc.1 et suivantes)

Ce réglage n'existe qu'à partir de la candidate **1.3.0-rc.1** ; la 1.0.0 l'ignore. Certains jeux demandent à ne plus recevoir la manette quand leur fenêtre n'est plus au premier plan (comme sous Windows). Depuis la **1.4.0-rc.1**, notre fichier **ignore** cette demande par défaut : la manette reste toujours transmise au jeu.

```ini
[Input]
FocusPolicy=Ignore
```

- `Ignore` (**fourni**, et valeur par défaut depuis la 1.4.0-rc.1) : toujours transmettre la manette, même quand le jeu est en arrière-plan.
- `Honor` (optionnel) : suivre la demande du jeu. Si vous passez sur une **autre** fenêtre (Alt+Tab, bureau, autre programme), le jeu voit la manette au repos et les vibrations s'arrêtent ; tout revient dès que vous revenez au jeu. En cas de doute, le jeu est considéré au premier plan. Rien ne change pour un jeu qui ne demande rien.

Avec `Honor`, si la manette ne répond plus alors que le jeu est bien visible, remettez `FocusPolicy=Ignore` et [signalez-le](SIGNALER_UN_RESULTAT.md). Voir [Dépannage → arrière-plan](DEPANNAGE.md#arriere-plan).

<a id="volant"></a>
### 5. Volants et autres contrôleurs — `[Input]` `Joysticks=` et `[Wheel]` `InvertPedals=` (candidates 1.5.0-rc.1 et suivantes)

À partir de la candidate **1.5.0-rc.1**, notre fichier présente aussi au jeu les volants, sticks arcade, joysticks de vol et autres contrôleurs que SDL3 ne reconnaît pas comme des manettes, avec leur retour de force quand il est disponible. Cela ne fonctionne qu'avec `Mode=Hybrid` (fourni) ou `Mode=SDL3`, pas avec `Mode=XInput`.

```ini
[Input]
Joysticks=true

[Wheel]
InvertPedals=false
```

- `Joysticks=true` (**fourni**, et valeur par défaut) : volants et autres contrôleurs présentés au jeu. `false` : manettes uniquement (comportement 1.4). Un jeu qui ne demande que des manettes ne voit jamais le volant.
- `InvertPedals=false` (**fourni**) : mettez `true` si, dans le jeu, l'accélérateur ou le frein semblent enfoncés alors que vous ne touchez pas les pédales.

Voir [Dépannage → volant](DEPANNAGE.md#volant).

<a id="correspondances"></a>
### 6. Manette mal reconnue (boutons mélangés) — `[SDL3]` `MappingsFile=` (candidates 1.6.0-rc.1 et suivantes)

À partir de la candidate **1.6.0-rc.1**, notre fichier utilise une liste de correspondances de manettes au format [SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB). C'est utile quand une manette est vue mais que ses boutons sont mélangés, ou quand elle n'est pas vue comme une manette, en particulier avec le mode HID brut de Proton (manette branchée en filaire). Cela ne fonctionne qu'avec `Mode=SDL3` ou `Mode=Hybrid`. Pour une manette que XInput ne voit pas (mode HID brut de Proton), utilisez `Mode=SDL3`, ou l'Hybride avec `Priority=SDL3,XInput` : avec le réglage fourni (`Priority=XInput,SDL3`), seules les manettes vues par XInput sont présentées au jeu, même si le fichier corrige leur correspondance.

1. Copiez `gamecontrollerdb.txt` (fourni dans l'archive) **à côté de `gameinput.dll`**, comme les autres fichiers.
2. Le `gameinput.ini` fourni contient déjà :

```ini
[SDL3]
MappingsFile=gamecontrollerdb.txt
```

3. Relancez le jeu. Le journal contient `sdl mappings file="gamecontrollerdb.txt" status=ok`, et la ligne `sdl device` de votre manette indique `mapping=file` si le fichier la connaît.

- `gamecontrollerdb.txt` (**fourni**, avec le fichier lui-même dans l'archive) : la base communautaire [SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB) du 17/12/2026, copiée telle quelle (874 lignes Windows, dont la manette HORI Horipad Mini 4). Pour la mettre à jour, remplacez le fichier par une version plus récente du même projet.
- Vide : seules les correspondances intégrées à SDL sont utilisées.
- Seules les lignes marquées `platform:Windows` comptent, même sous Linux : notre fichier utilise la version Windows de SDL à l'intérieur de Wine.
- Fichier ailleurs qu'à côté de la DLL : donnez un chemin Windows avec une lettre de lecteur, par exemple `Z:\userdata\gamecontrollerdb.txt` pour un dossier Linux. Enregistrez le fichier en UTF-8 (pas en « Unicode »).
- Votre manette n'est pas dans le fichier ? Le journal donne son identifiant (`guid=…` sur la ligne `sdl device`) : il permet de créer une ligne pour elle. Voir [Dépannage → boutons mélangés](DEPANNAGE.md#correspondances).

<a id="pilote-hid"></a>
### 7. Manettes reçues en HID : HIDAPI ou DirectInput — `[SDL3Devices]` (candidate 1.7.0-rc.1)

À partir de la candidate **1.7.0-rc.1**, quand une manette arrive en données brutes (mode HID brut de Proton, en filaire), notre fichier l'inscrit tout seul à la fin de `gameinput.ini`, avec le pilote que SDL a utilisé :

```ini
[SDL3Devices]
0f0d:00ee=hidapi ; HORIPAD mini4
```

- Pour que le jeu reçoive cette manette, utilisez `Mode=SDL3`, ou l'Hybride avec `Priority=SDL3,XInput` (voir section 1) : avec le réglage fourni (`Priority=XInput,SDL3`), elle est inscrite mais pas présentée au jeu. Le journal le signale par une ligne `hybrid hint` (candidate 1.7.1).

- Boutons mal placés avec `hidapi` ? Remplacez `hidapi` par `directinput`, enregistrez, relancez le jeu. SDL lit alors cette manette par DirectInput et peut utiliser sa ligne DirectInput de `gamecontrollerdb.txt`, si elle existe. Remettez `hidapi` pour revenir en arrière.
- Pas pour les manettes Xbox : le pilote DirectInput de SDL les refuse, et la manette disparaîtrait.
- Une ligne `directinput` garde la manette en DirectInput, même si HIDAPI pouvait la lire plus tard (par exemple après avoir changé un réglage de Proton) : remettez `hidapi` ou supprimez la ligne dans ce cas.
- Avec `directinput`, une manette PlayStation perd ses vibrations, son gyroscope, sa batterie et son pavé tactile : ne changez que la manette qui pose problème.
- Une ligne déjà présente n'est **jamais** réécrite : vos changements sont conservés. Supprimez une ligne pour que la manette soit de nouveau détectée.
- Les manettes présentées comme manette Xbox 360 (réglage Proton habituel, `driver=xinput`) ne sont pas inscrites.
- `RegisterDevices=false` dans `[SDL3]` arrête l'inscription ; les lignes existantes restent appliquées.
- Le dossier du jeu doit être modifiable ; sinon le journal indique `register failed` et rien d'autre ne change.

<a id="clavier-souris"></a>
### 8. Clavier et souris — `[Input]` `Keyboard=` et `Mouse=` (candidate 1.8.0-rc.1)

Certains jeux lisent le clavier ou la souris par GameInput. Pour eux, la candidate **1.8.0-rc.1** peut présenter un clavier et une souris. C'est **désactivé par défaut** : la plupart des jeux lisent le clavier et la souris autrement et n'en ont pas besoin.

```ini
[Input]
Keyboard=false
Mouse=false
```

- Mettez `Keyboard=true` et/ou `Mouse=true` seulement si le clavier ou la souris ne répondent pas dans un jeu alors que la manette fonctionne avec notre fichier. Relancez le jeu.
- Fonctionne avec tous les modes (`XInput`, `SDL3`, `Hybrid`).
- Rien n'est pris quand le jeu est en arrière-plan ; tout est relâché quand vous changez de fenêtre.
- Si le journal indique `status=registered_by_game` ou `replaced_by_game`, le jeu lit déjà lui-même le clavier ou la souris : remettez `false`.
- Le journal ne contient jamais les touches tapées ni les positions de la souris, seulement des comptes.

## Les autres réglages : ne pas y toucher

Les sections `[Hybrid]`, `[SDL3]` (sauf `MappingsFile` et `RegisterDevices`), `[SDL3Devices]` (sauf le pilote de chaque manette) et les autres clés de `[Rumble]` (`Mode=Held`, `HoldLivenessMs`, `HoldCapMs`) servent aux **essais des développeurs**. `ShareSDL=false` interdit le partage volontaire d'un module SDL déjà chargé ; `true` tente le partage expérimental du même module SDL déjà chargé, sous conditions strictes, et ne constitue pas un correctif universel. Certaines options activent des fonctions **expérimentales** qui peuvent couper les vibrations ou changer la façon dont les manettes sont présentées au jeu.

Ne les modifiez pas, sauf à la demande explicite de l'équipe. Elles sont documentées dans la [référence technique](../unified/README.md). `Adaptive` peut modifier les routes et n'est pas activé par défaut ; `Held` est expérimental et ne s'applique qu'à XInput exclusif. Aucun backend HID ou Steam Input autonome n'est inclus dans le moteur unifié.

## Le fichier fourni, expliqué

Voici le contenu du fichier fourni (version 1.0.0). Les commentaires en français commençant par `;` sont ajoutés ici pour l'explication. Le fichier réel contient à la place quelques commentaires en anglais.

```ini
[Backend]
; Méthode de lecture de la manette (voir plus haut)
Mode=Hybrid
; Ordre de préférence entre les deux méthodes
Priority=XInput,SDL3
; En mode Auto : essayer la deuxième méthode si la première ne démarre pas
Fallback=true

; Réglages avancés : ne pas modifier
[Hybrid]
ManualOwnership=false
Correlation=Observe
PairedOwner=Primary
PrimaryExclude=none
SecondaryInclude=none

; Expérimental : ne pas modifier
[SDL3]
ShareSDL=false

[Logging]
; Journal (voir plus haut)
Enabled=true
MaxFileMiB=64
HeartbeatMs=5000

[Rumble]
; Laisser Pulse
Mode=Pulse
; Durée de chaque vibration, en millisecondes (1 à 1000)
PulseMs=250
; Les deux lignes suivantes ne servent qu'au mode expérimental Held
HoldLivenessMs=300
HoldCapMs=30000
```

Les candidates ajoutent : `MappingsFile=gamecontrollerdb.txt` et `RegisterDevices=true` dans `[SDL3]`, `FocusPolicy=Ignore`, `Joysticks=true`, et depuis la 1.8 `Keyboard=false` et `Mouse=false` dans `[Input]`, `[Wheel] InvertPedals=false`, et une section `[SDL3Devices]` en fin de fichier (voir sections 4 à 8).

Sans fichier `gameinput.ini`, notre fichier utilise `Mode=XInput` et le journal activé par défaut.

<a id="diagnostics-avances"></a>
## Session longue et diagnostics avancés (1.0.0)

Pour un essai ciblé, conservez vos réglages de manettes et modifiez seulement :

```ini
[Logging]
Enabled=true
MaxFileMiB=256
HeartbeatMs=1000
```

Vérifiez la place disque avant de lancer le jeu : aucun ancien journal n'est purgé automatiquement. La dernière synthèse peut manquer si le processus est interrompu brutalement. Le journal contient notamment `runtime_info` (architecture, indication Wine, commit), `session_poll`, `session_topology`, `session_output`, `api_gap`, `correlation rejections` et `trace_health`. Ces compteurs ne mesurent ni la latence manette-écran ni la force de vibration réellement ressentie. Un appel à une API partielle n'est pas forcément un échec du jeu. L'indication Wine n'identifie pas la distribution ou Proton.

Gardez le journal brut privé et utilisez éventuellement le [rapport filtré hors ligne](SIGNALER_UN_RESULTAT.md). Pour revenir au niveau normal, restaurez 64 et 5000. Voir les [détails techniques](../unified/README.md#advanced-10-diagnostics-backward-compatible-extension-of-rc5).
