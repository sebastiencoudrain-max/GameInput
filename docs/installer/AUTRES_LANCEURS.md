# Installer avec Lutris, Heroic, Bottles ou Wine

🇬🇧 [English version](../en/install/OTHER_LAUNCHERS.md)

Ce guide concerne les jeux Windows lancés **hors de Steam** : jeux Epic, GOG, Amazon (souvent via **Heroic**), jeux installés avec **Lutris** ou **Bottles**, ou lancés directement avec **Wine**.

Le principe est le même que pour Steam : **copier les fichiers nécessaires à côté du vrai exécutable**, puis définir **une variable** pour ce jeu :

- **Nom :** `WINEDLLOVERRIDES`
- **Valeur :** `gameinput=n,b`

⚠️ Contrairement à Steam, on **n'écrit pas** `%command%` ici, et en général **pas de guillemets** dans la case « Valeur ».

> Les noms exacts des menus changent d'une version à l'autre de ces logiciels. Si vous ne trouvez pas un menu, cherchez « variables d'environnement » (*environment variables*) dans les réglages **du jeu**.

---

## Étape 1 — Préparer

Suivez [Préparer l'installation](PREPARER.md). Pour trouver le dossier du jeu :

- **Heroic** : page du jeu → icône de réglages ou menu ⋮ → l'emplacement d'installation y est indiqué (« Installé dans… » / *Install path*).
- **Lutris** : clic droit sur le jeu → **Parcourir les fichiers** (*Browse files*).
- **Bottles** : ouvrez la bouteille → **Parcourir les fichiers** (*Browse Files*) → `drive_c` → dossier du jeu.

Copiez ensuite les fichiers selon le guide Préparer ; si le jeu fournit son SDL3, conservez-le et utilisez XInput.

## Étape 2 — Ajouter la variable pour ce jeu

### Heroic Games Launcher

1. Page du jeu → **Réglages** (icône d'engrenage) → onglet **Avancé** (*Advanced*).
2. Section **Variables d'environnement** : cliquez sur **Ajouter** (*Add*).
3. Nom : `WINEDLLOVERRIDES` — Valeur : `gameinput=n,b`
4. Enregistrez, fermez, lancez le jeu depuis Heroic.

### Lutris

1. Clic droit sur le jeu → **Configurer** (*Configure*).
2. Onglet **Options système** (*System options*) → section **Variables d'environnement**.
3. **Ajouter** : clé `WINEDLLOVERRIDES`, valeur `gameinput=n,b`.
4. **Enregistrer**, puis lancez le jeu depuis Lutris.

### Bottles

Bottles propose deux possibilités :

- **Recommandé :** ouvrez la bouteille → **Paramètres** → **Remplacements de DLL** (*DLL Overrides*) → ajoutez `gameinput` et choisissez **Native, puis Builtin** (*Native, Builtin*).
- Ou bien, dans les variables d'environnement de la bouteille : `WINEDLLOVERRIDES` = `gameinput=n,b`.

Utilisez de préférence **une bouteille par jeu** : le réglage s'applique à tous les programmes de la bouteille.

### Wine, en ligne de commande

Pour ceux qui lancent déjà leur jeu ainsi, depuis le dossier du jeu, avec **le même préfixe que d'habitude** :

```sh
WINEPREFIX="/chemin/vers/votre/prefixe" WINEDLLOVERRIDES="gameinput=n,b" wine MonJeu.exe
```

Ne mélangez pas un préfixe Proton (Steam) avec le Wine du système.

### Le jeu a déjà une variable `WINEDLLOVERRIDES` ?

N'en créez pas une seconde : modifiez la valeur existante en ajoutant `;gameinput=n,b` à la fin si aucune entrée gameinput n'existe déjà ; sinon ajustez celle qui est présente. Exemple : `dxgi=n` devient `dxgi=n;gameinput=n,b`.

## Étape 3 — Lancer et vérifier

Lancez le jeu depuis le même lanceur, testez la manette **en jeu**, quittez. Cherchez un nouveau fichier **`gameinput-unified-….log`** dans le dossier de la DLL. L'absence de fichier ne prouve pas l'absence de chargement.

- Présent et manette OK → réussi ! [Partagez votre résultat](../SIGNALER_UN_RESULTAT.md).
- Présent mais manette inactive → [Dépannage](../DEPANNAGE.md#chargee-sans-manette).
- Absent → [Dépannage](../DEPANNAGE.md#pas-de-journal).

> ⚠️ **État des tests :** ces lanceurs n'ont pas encore été testés par l'équipe avec la version 1.0.0.

## Revenir en arrière

Restaurez la variable ou le réglage DLL précédent, retirez uniquement les fichiers ajoutés et restaurez les sauvegardes. Voir [Désinstaller](DESINSTALLER.md).
