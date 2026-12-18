# Installer avec Steam sous Linux

🇬🇧 [English version](../en/install/STEAM_LINUX.md)

Ce guide vaut pour **tous les systèmes Linux où le jeu est lancé par Steam avec Proton** : Steam Deck / SteamOS, Bazzite, CachyOS, Nobara, ChimeraOS, Linux Mint, Ubuntu, Pop!_OS, Fedora, Arch… Le principe est commun ; les menus et le runner peuvent varier selon les versions. Seule la façon d'accéder au bureau change : voir les [encadrés par système](#systemes) en bas de page.

Dans le parcours normal, aucun terminal ni changement système n'est nécessaire. Les libellés de menus ci-dessous sont indicatifs.

> ⚠️ **État des tests :** sur ces systèmes, la version 1.0.0 n'a **pas encore** été testée sur du vrai matériel par l'équipe. La méthode ci-dessous est la méthode standard de Proton. Votre retour est donc particulièrement utile : [Partager votre résultat](../SIGNALER_UN_RESULTAT.md).

---

<a id="steam-deck-et-steamos"></a>
## Étape 0 — Steam Deck et SteamOS : passer en mode bureau

- **Passer en mode bureau :** bouton **Steam** → **Alimentation** (ou Marche/Arrêt) → **Passer au bureau**.
- **Gestionnaire de fichiers :** *Dolphin* (il s'ouvre tout seul avec « Parcourir les fichiers locaux »).
- **Décompresser le ZIP :** clic droit (gâchette gauche) sur le fichier → **Extraire → Extraire l'archive ici, détecter le sous-dossier automatiquement** (voir [Préparer](PREPARER.md#telecharger)).
- **Clavier virtuel en mode bureau :** **Steam + X**.
- **Revenir en mode jeu :** icône **« Retour au mode jeu »** sur le bureau.
- Les options de lancement réglées en mode bureau **restent actives** en mode jeu.
- Jeu installé sur **carte microSD** : aucune différence, « Parcourir les fichiers locaux » ouvre le bon emplacement.

- **Navigateur pour télécharger** : en mode bureau, utilisez le navigateur déjà installé, ou installez-en un (par exemple Firefox) depuis la logithèque **Discover**.

*(Autres systèmes : l'accès au bureau est indiqué dans les [encadrés en bas de page](#systemes).)*

## Étape 1 — Préparer

Suivez [Préparer l'installation](PREPARER.md) jusqu'au bout : à la fin, les fichiers nécessaires sont **copiés à côté du vrai exécutable**. Si le jeu possède son propre SDL3, conservez-le et utilisez le mode XInput comme expliqué dans la préparation.

(Pour ouvrir ce dossier : Bibliothèque Steam → **clic droit sur le jeu → Gérer → Parcourir les fichiers locaux**.)

## Étape 2 — Dire à Proton d'utiliser nos fichiers

1. Dans la Bibliothèque Steam, **clic droit sur le jeu → Propriétés…**
2. Onglet **Général**, repérez le champ **Options de lancement**.
3. **Si le champ est vide**, collez exactement :

   ```text
   WINEDLLOVERRIDES="gameinput=n,b" %command%
   ```

4. Fermez la fenêtre (c'est enregistré automatiquement).

<details>
<summary><strong>Le champ « Options de lancement » contient déjà quelque chose ?</strong></summary>

Ne l'effacez pas. **Copiez d'abord son contenu actuel dans un fichier texte** (pour pouvoir le remettre plus tard), puis :

- S'il contient déjà `%command%` (par exemple `gamemoderun %command%` ou `mangohud %command%`) : ajoutez `WINEDLLOVERRIDES="gameinput=n,b"` **tout au début**, suivi d'un espace.
  Exemple : `WINEDLLOVERRIDES="gameinput=n,b" mangohud %command%`
- S'il contient déjà `WINEDLLOVERRIDES="…"` : **n'en créez pas un second**. Ajoutez `;gameinput=n,b` **à l'intérieur des guillemets**, à la fin, uniquement si gameinput n'y figure pas déjà ; sinon modifiez l'entrée existante.
  Exemple : `WINEDLLOVERRIDES="dinput8=n,b"` devient `WINEDLLOVERRIDES="dinput8=n,b;gameinput=n,b"`
- S'il contient d'autres options sans `%command%` (par exemple `-dx11` ou `-skipintro`) : ce sont des options du jeu. Écrivez `WINEDLLOVERRIDES="gameinput=n,b" %command% -dx11` (vos options **après** `%command%`).

</details>

## Étape 3 — Lancer et vérifier

1. Branchez ou allumez votre manette **avant** de lancer le jeu (pour le premier essai).
2. Lancez le jeu depuis Steam, comme d'habitude.
3. Testez la manette **en jeu**.
4. Quittez le jeu, puis rouvrez le dossier du jeu (**Gérer → Parcourir les fichiers locaux**).

**Un nouveau fichier `gameinput-unified-….log` est apparu ?** 🎉 Le jeu a appelé notre DLL (si c'est un journal de cette session). Il reste à vérifier que la manette répond.

| Ce que vous constatez | Que faire |
|---|---|
| Fichier `.log` présent **et** manette qui fonctionne | C'est réussi ! Pensez à [partager votre résultat](../SIGNALER_UN_RESULTAT.md). |
| Fichier `.log` présent mais manette qui ne marche pas | [Dépannage → La DLL est chargée mais la manette ne répond pas](../DEPANNAGE.md#chargee-sans-manette) |
| **Aucun** fichier `.log` | [Dépannage → Aucun fichier journal](../DEPANNAGE.md#pas-de-journal) |
| Le jeu ne démarre plus | Restaurez les options d'origine et retirez seulement les fichiers ajoutés ([Désinstaller](DESINSTALLER.md)), puis voir [Dépannage](../DEPANNAGE.md#ne-demarre-plus) |

> 💡 **Steam Input.** Steam peut « traduire » lui-même votre manette (réglage **Steam Input** dans les propriétés du jeu → Manette). Pour un premier essai, **ne changez rien**. Si vous voyez la manette en double, ou pas du tout, essayez ensuite de basculer ce réglage, **un seul changement à la fois**, et notez ce que vous avez fait.

---

<a id="systemes"></a>
## Encadrés par système

La méthode ci-dessus est la même partout. Voici seulement comment accéder au **mode bureau** et au **gestionnaire de fichiers** sur chaque système. Steam Deck : voir l'[étape 0](#steam-deck-et-steamos).

### Bazzite

- **Édition « Deck » / mode jeu :** passez au bureau depuis le menu d'alimentation de Steam, comme sur Steam Deck.
- **Édition bureau (KDE ou GNOME) :** ouvrez Steam directement.
- Système en lecture seule : **ce n'est pas un problème**, nos fichiers vont dans le dossier du jeu, pas dans le système. N'utilisez pas `sudo`.
- Si vous utilisez déjà des options comme `gamescope` ou `mangohud`, conservez-les (voir l'encadré « Le champ contient déjà quelque chose »).

### CachyOS

- Ouvrez Steam normalement (ou passez au bureau sur l'édition « Handheld »).
- Si le jeu utilise **Proton-CachyOS**, gardez-le pour le premier essai ; notez sa version dans votre retour.

### Nobara

- Ouvrez Steam normalement (ou passez au bureau sur l'édition HTPC/Deck).
- Gardez la version de Proton (ou GE-Proton) déjà choisie pour ce jeu lors du premier essai.

### ChimeraOS

- Passez au bureau depuis le menu de l'interface de jeu, puis ouvrez Steam.
- Après être revenu à l'interface de jeu, vérifiez que vos **options de lancement sont toujours présentes**.

### Linux Mint, Ubuntu, Pop!_OS, Fedora, Arch et autres

- Ouvrez Steam normalement : la méthode s'applique telle quelle.
- **Steam installé en Flatpak** (Logithèque, Flathub) : pas de différence pour vous, « Parcourir les fichiers locaux » ouvre le bon dossier.
- Aucun paquet supplémentaire n'est nécessaire.

---

## Jeu acheté ailleurs, mais ajouté dans Steam

Si vous avez ajouté un jeu « non-Steam » à votre bibliothèque et forcé Proton dans **Propriétés → Compatibilité**, la méthode est la même : copiez les 3 fichiers à côté du vrai `.exe`, puis ajoutez la ligne dans **Options de lancement**.

## Revenir en arrière

Voir [Désinstaller](DESINSTALLER.md) : retirer uniquement les fichiers ajoutés, restaurer les sauvegardes et les options d'origine.

<details>
<summary>Pour aller plus loin : vérifier le chargement dans les journaux de Proton (avancé)</summary>

Si vos options ne contiennent rien d'autre, remplacez temporairement la ligne par l'exemple ci-dessous. Sinon, ajoutez uniquement les variables de diagnostic aux options existantes et sauvegardez-les d'abord :

```text
PROTON_LOG=1 WINEDEBUG=+loaddll WINEDLLOVERRIDES="gameinput=n,b" %command%
```

Lancez puis quittez le jeu. Un fichier `steam-<numéro du jeu>.log` est créé dans votre dossier personnel (avec Steam en Flatpak : dans `~/.var/app/com.valvesoftware.Steam/`). Cherchez-y `gameinput.dll` : une ligne qui mentionne le **chemin du dossier du jeu** et `native` confirme le chargement de notre fichier. **Remettez ensuite la ligne normale** : ce journal grossit très vite.

</details>
