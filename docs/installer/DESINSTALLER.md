# Désinstaller : revenir à l'état d'origine

🇬🇧 [English version](../en/install/UNINSTALL.md)

Notre fichier ne modifie rien en dehors du dossier du jeu et de ses réglages de lancement. La procédure restaure les fichiers et les réglages sauvegardés ; des journaux ou fichiers produits par le jeu peuvent subsister.

Fermez complètement le jeu avant de commencer.

## 1. Supprimer les fichiers du dossier du jeu

Dans le dossier où vous les aviez copiés, supprimez **uniquement les fichiers que vous avez ajoutés** :

- `gameinput.dll`
- `SDL3.dll` (seulement si vous l'avez ajouté)
- `gameinput.ini`
- `gamecontrollerdb.txt` (candidates 1.6 et suivantes, seulement si vous l'avez ajouté)
- les journaux `gameinput-unified-….log` (facultatif, mais ils peuvent prendre de la place : jusqu'à 64 Mio chacun avec le réglage par défaut)

**Ne supprimez jamais le SDL3.dll d'origine du jeu s'il est resté en place**, notamment en mode XInput.

Si vous aviez **sauvegardé un ancien fichier** (un `gameinput.dll`, `SDL3.dll`, `gameinput.ini` ou `gamecontrollerdb.txt` qui existait déjà), remettez-le maintenant à sa place.

## 2. Retirer la ligne ajoutée au lancement

| Vous aviez installé avec… | Ce qu'il faut retirer |
|---|---|
| **Steam** (Linux) | Propriétés du jeu → Général → Options de lancement. Si vous aviez noté l'ancien contenu, remettez-le tel quel. Sinon, supprimez `WINEDLLOVERRIDES="gameinput=n,b"` (ou seulement `;gameinput=n,b` si la variable existait avant), les éventuels `GAMEINPUT_BACKEND=…` / `GAMEINPUT_LOGGING=…` ajoutés, et `%command%` si le champ était vide au départ. |
| **Batocera** | Remettez la copie de `autorun.cmd` que vous aviez sauvegardée. |
| **Heroic / Lutris / Bottles** | Supprimez la variable `WINEDLLOVERRIDES` ajoutée (ou retirez seulement `;gameinput=n,b` si elle existait avant), ou le remplacement de DLL `gameinput` dans Bottles. |
| **Windows** | Rien à retirer. |

## 3. (Facultatif) Vérifier les fichiers du jeu

Utile surtout si vous avez **remplacé un fichier qui appartenait au jeu** (par exemple son propre `SDL3.dll`). Sur Steam : Propriétés du jeu → **Fichiers installés** → **Vérifier l'intégrité des fichiers du jeu**. Steam re-télécharge les fichiers du jeu manquants ou modifiés. Il ne supprime pas, en principe, les fichiers ajoutés : c'est pour cela qu'il faut effacer nos fichiers vous-même (étape 1).

---

Relancez le jeu et vérifiez le retour au comportement d'origine.

Vous désinstallez parce que ça n'a pas marché ? **Dites-le nous** : un échec bien décrit fait autant avancer le projet qu'une réussite. → [Partager votre résultat](../SIGNALER_UN_RESULTAT.md)
