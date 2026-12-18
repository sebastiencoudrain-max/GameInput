# Réglages (`gameinput.ini`)

**Pour la plupart des joueurs, il n'y a rien à régler.** Le fichier `gameinput.ini` fourni est déjà configuré avec les réglages recommandés. Ne le modifiez que si un guide ou la page [Dépannage](DEPANNAGE.md) vous le conseille.

## Comment modifier le fichier

1. **Fermez le jeu.** Les réglages ne sont lus qu'au lancement.
2. Ouvrez `gameinput.ini` (dans le dossier du jeu) avec un **éditeur de texte simple** : Kate, Gedit, Bloc-notes, Notepad++…
3. Changez **une seule valeur à la fois**, enregistrez, relancez le jeu.
4. En cas de doute, recopiez le `gameinput.ini` d'origine depuis l'archive téléchargée.

Une ligne qui commence par `;` est un commentaire : elle est ignorée.

> ⚠️ N'ajoutez jamais d'explication **sur la même ligne** qu'un réglage (par exemple `Mode=XInput ; test`) : la valeur serait mal lue, et notre fichier refuserait de démarrer.

## Les réglages utiles aux joueurs

### 1. La méthode de lecture de la manette — `[Backend]` `Mode=`

| Valeur | En clair | Quand l'utiliser |
|---|---|---|
| `Hybrid` | **Réglage fourni.** La manette est fournie au jeu par **XInput**. SDL3 démarre en parallèle, mais **seulement pour observer** et enrichir le journal. Nécessite `SDL3.dll`. | Par défaut. |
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

- `Enabled=true` (**fourni**, et valeur par défaut) : un journal est créé à chaque lancement. C'est lui qui permet de vérifier que notre fichier est chargé et d'aider au diagnostic. `false` : aucun journal.
- `MaxFileMiB` : taille maximale **de chaque journal**, en mégaoctets (de `16` à `1024`, **64** par défaut).
- `HeartbeatMs` : fréquence des bilans écrits dans le journal, en millisecondes (de `1000` à `60000`, **5000** par défaut). À ne modifier qu'à la demande de l'équipe.

Les anciens journaux ne sont **jamais effacés automatiquement**. Vous pouvez les supprimer vous-même. Voir [Dépannage → place](DEPANNAGE.md#place).

Astuce Steam : `GAMEINPUT_LOGGING=0` (ou `1`) dans les options de lancement remplace `Enabled`.

## Les autres réglages : ne pas y toucher

Les sections `[Hybrid]`, `[SDL3]` et les autres clés de `[Rumble]` (`Mode=Held`, `HoldLivenessMs`, `HoldCapMs`) servent aux **essais des développeurs**. Certaines activent des fonctions **expérimentales** qui peuvent couper les vibrations ou changer la façon dont les manettes sont présentées au jeu.

Ne les modifiez pas, sauf à la demande explicite de l'équipe. Elles sont documentées dans la [référence technique](reference/RUNTIME.md).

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

Sans fichier `gameinput.ini`, notre fichier utilise `Mode=XInput` et le journal activé par défaut.
