# Comment ça marche ? (sans jargon)

🇬🇧 [English version](en/HOW_IT_WORKS.md)

Cette page explique, sans connaissances techniques, **pourquoi votre manette ne fonctionne pas dans certains jeux Windows sous Linux**, et **ce que fait notre petit fichier** pour corriger ça. Comptez 5 minutes de lecture. Vous n'avez rien à installer pour la lire.

> Pressé ? Passez directement à l'[installation](installer/README.md). Vous pourrez revenir ici plus tard.

---

## 1. Le problème, en une image

Imaginez que votre jeu est un **touriste qui ne parle qu'une seule langue**. Pour savoir ce que vous faites avec la manette, il pose sa question dans une langue récente inventée par Microsoft : **GameInput**.

- **Sous Windows**, Microsoft fournit un « guichet » qui comprend GameInput. Le jeu pose sa question, le guichet répond (« le bouton A est appuyé »), tout va bien.
- **Sous Linux**, votre jeu Windows tourne grâce à un **traducteur** appelé **Proton** (dans Steam) ou **Wine** (ailleurs). Ce traducteur connaît très bien les anciennes langues des manettes, mais selon sa version, sa prise en charge de **GameInput** peut être absente ou insuffisante pour ce jeu.

Résultat : le jeu démarre, l'image s'affiche, mais **il ne « voit » aucune manette**. La même manette fonctionne pourtant très bien dans vos autres jeux.

```mermaid
flowchart LR
    J["🎮 Votre jeu Windows<br/>« Quelle manette ? »<br/>(langue : GameInput)"]
    P["Proton / Wine<br/>(le traducteur)"]
    X["❌ Pancarte<br/>« service indisponible »"]
    J -->|demande en GameInput| P --> X
    X -. aucune réponse utile .-> J
```

## 2. Notre solution : un interprète posé à côté du jeu

Notre projet fournit un **interprète** : un fichier nommé `gameinput.dll`, que vous déposez **dans le dossier du jeu**, à côté de son programme.

- Il **comprend la question** du jeu (en GameInput).
- Il **va chercher la réponse** auprès de quelque chose que Linux sait déjà très bien faire : lire les manettes.
- Il **répond au jeu dans sa langue**.

Le jeu croit parler au guichet Microsoft. En réalité, c'est notre interprète qui lui répond.

```mermaid
flowchart LR
    J["🎮 Votre jeu Windows"]
    D["📄 gameinput.dll<br/>(notre interprète,<br/>dans le dossier du jeu)"]
    X1["XInput<br/>(langue classique des manettes,<br/>bien connue de Proton/Wine)"]
    M["🕹️ Votre manette"]
    J -->|question en GameInput| D
    D -->|demande| X1
    X1 --> M
    M -. boutons, sticks .-> X1
    X1 -. état de la manette .-> D
    D -. réponse en GameInput .-> J
```

### Les trois fichiers à copier

| Fichier | Son rôle, en clair |
|---|---|
| `gameinput.dll` | L'interprète lui-même. **Indispensable.** |
| `gameinput.ini` | Un petit fichier texte de réglages. Celui fourni est déjà réglé correctement : **vous n'avez pas besoin de le modifier**. |
| `SDL3.dll` | Une boîte à outils libre et très répandue (projet SDL), qui reconnaît un grand nombre de modèles de manettes. Avec le réglage fourni, l'interprète s'en sert comme **témoin**, et ce fichier est alors **obligatoire** : sans lui, l'interprète refuse de démarrer. |

Les trois fichiers vont **ensemble**, dans le **même dossier**. À partir de la candidate 1.6, l'archive contient aussi `gamecontrollerdb.txt` (liste communautaire de correspondances de manettes), à copier au même endroit.

## 3. « XInput », « SDL3 », « Hybride » : de quoi parle-t-on ?

Notre interprète sait obtenir l'état de la manette de **deux façons** :

- **XInput** : c'est l'ancienne langue des manettes sous Windows (celle de la manette Xbox 360). Proton et Wine la parlent couramment depuis des années. C'est la voie la plus éprouvée.
- **SDL3** : c'est une boîte à outils utilisée par beaucoup de jeux et d'émulateurs, qui reconnaît un très grand nombre de modèles de manettes.

Le réglage fourni s'appelle **Hybride** (`Mode=Hybrid`). Dans ce mode :

- **c'est XInput qui fournit la manette au jeu** ;
- **SDL3 démarre en parallèle, mais seulement pour observer** : il note dans le journal ce qu'il voit, ce qui aide au diagnostic. Il n'ajoute aucune manette, ce qui évite de montrer deux fois la même au jeu. (Avec les candidates 1.5 et suivantes, SDL3 présente en plus les volants, sticks arcade et joysticks de vol.)

Vous n'avez rien à choisir pour commencer.

> Votre manette n'est pas vue par XInput ? Il existe un réglage `Mode=SDL3`, où c'est SDL3 qui fournit la manette. C'est expliqué dans [Réglages](REGLAGES.md) et dans [Dépannage](DEPANNAGE.md).

## 4. Pourquoi faut-il ajouter une ligne dans Steam (ou dans son lanceur) ?

Certaines versions de Proton et de Wine incluent leur propre `gameinput.dll`. Pour demander explicitement la priorité à notre DLL locale, configurez l'override, même si les fichiers ont déjà été copiés.

La ligne à ajouter :

```text
WINEDLLOVERRIDES="gameinput=n,b" %command%
```

veut simplement dire, en français : **« Pour gameinput, préfère une DLL Windows (n = native), et utilise ta version intégrée en repli (b = builtin). » La DLL doit être trouvée par le chargeur.**

- `%command%` est un mot magique de Steam qui signifie « et maintenant, lance le jeu normalement ».
- Cette ligne ne concerne **que ce jeu-là**. Elle ne change rien d'autre sur votre ordinateur.

## 5. Ce que notre fichier fait… et ne fait pas

**Il fait :**

- ✅ Faire voir vos **manettes** (boutons, sticks, gâchettes) aux jeux qui utilisent GameInput.
- ✅ Gérer le **débranchement et rebranchement** d'une manette en cours de partie.
- ✅ Transmettre les **vibrations** principales (par courtes impulsions, réglables).
- ✅ Écrire un **journal** (un fichier `.log` à côté du jeu) qui permet de vérifier qu'il a bien été chargé et d'aider au diagnostic.

**Il ne fait pas :**

- ❌ Ce n'est **pas un pilote** : il ne s'installe pas dans Linux, ne demande pas de mot de passe administrateur et ne modifie pas votre système.
- ❌ Il ne corrige **pas les autres problèmes** d'un jeu (graphismes, son, plantage au lancement, anti-triche, connexion en ligne).
- ❌ Avec la 1.0.0, il ne gère **que les manettes** : claviers, souris, volants, pédaliers et joysticks de vol ne sont pas pris en charge en tant que tels. Les candidates 1.5 à 1.7 ajoutent les volants, joysticks et le retour de force, encore à tester ; claviers et souris restent absents.
- ❌ Il **n'imite pas tout** GameInput : seules les fonctions utiles aux manettes sont présentes. Un jeu qui exige une fonction absente peut quand même refuser de fonctionner.
- ❌ Ce n'est **pas un produit Microsoft**. C'est un projet communautaire, libre (licence GPL-3.0), sans lien avec Microsoft ni Valve.

## 6. Est-ce que ça marchera avec mon jeu ?

Honnêtement : **on ne peut pas le promettre**. Historiquement, le mainteneur a validé la logique de lecture des manettes sur **un jeu** (RENNSPORT, jeu à un seul joueur), sur **un système** (Batocera 44 avec Proton), avec une et deux manettes : c'était la RC5, dont la logique a été conservée dans la stable 0.1.0. La version 1.0.0 conserve cette logique et ajoute surtout des diagnostics. Le 18/12/2026, le mainteneur a confirmé que la recette 1.0.0 fonctionne dans RENNSPORT sous Batocera 44 / Proton. DreamWorks Shrek 2 Remastered fonctionne également avec la 1.0.0 sur Batocera 44 / Proton (vibrations et reconnexion confirmées). Kingdom Come: Deliverance II a été joué plusieurs heures sans problème avec la candidate 1.7.1-rc.1, vibrations et reconnexion comprises (Batocera / Proton, signalé par le mainteneur le 01/01/2027). Voir le [registre des jeux](compatibility/GAMES.md). Tout le reste (Steam Deck, Bazzite, Mint, autres jeux…) est **à découvrir, avec votre aide**.

Votre jeu peut être concerné si :

- il est **récent** et édité pour Windows ;
- il **démarre** sous Linux, mais **ignore complètement la manette** alors qu'elle fonctionne ailleurs ;
- la manette **ne marche pas mieux** en changeant de version de Proton.

Votre jeu n'est **pas** concerné si la manette y fonctionne déjà : dans ce cas, **n'installez rien**.

Que ça marche ou non, **votre retour est précieux** : voir [Partager votre résultat](SIGNALER_UN_RESULTAT.md).

## 7. Est-ce risqué ?

L'installation est locale au jeu et **prévue pour être réversible** ; sauvegardez l'état d'origine :

- Les fichiers sont copiés **uniquement dans le dossier du jeu**. Pour revenir en arrière, supprimez uniquement les fichiers ajoutés et restaurez les fichiers sauvegardés et les options de lancement. Voir [Désinstaller](installer/DESINSTALLER.md).
- Rien n'est envoyé sur Internet. Le journal reste sur votre disque.
- **Prudence avec les jeux en ligne protégés par un anti-triche** : remplacer un fichier d'un jeu peut être mal interprété par certains systèmes anti-triche. En cas de doute, ne l'utilisez pas sur ces jeux. Plus de détails dans la [FAQ](FAQ.md).

---

**Et maintenant ?** → [Installer, étape par étape](installer/README.md) · [Questions fréquentes](FAQ.md) · [Petit lexique](GLOSSAIRE.md)
