# GameInput unifié

### Votre manette ne fonctionne pas dans un jeu Windows sous Linux ? Ce petit fichier peut régler ça.

Certains jeux Windows récents lisent les manettes avec une technologie de Microsoft appelée **GameInput**, que Proton et Wine ne savent pas encore gérer. Résultat : le jeu démarre, mais **ignore votre manette**. GameInput unifié est un fichier à **déposer dans le dossier du jeu** : il répond au jeu à la place de Microsoft et lui transmet votre manette.

- ✅ **Gratuit et libre** (GPL-3.0), sans compte ni inscription
- ✅ **Rien à installer dans le système** : pas de pilote, pas de mot de passe
- ✅ **Réversible en 2 minutes** : il suffit de supprimer les fichiers
- 🧪 Prévu pour Steam Deck, Bazzite, CachyOS, Nobara, Mint, Ubuntu, Batocera et tout Linux avec Steam ou Wine. **La plupart de ces systèmes restent à tester** : votre essai compte.

## ⬇️ Télécharger

**Version recommandée : GameInput unifié 1.0.0**

| Votre jeu est en… | Téléchargement |
|---|---|
| **64 bits** (la grande majorité des jeux récents) | [gameinput-unified-1.0.0-x64.zip](https://github.com/sebastiencoudrain-max/GameInput/releases/download/gameinput-unified-1.0.0/gameinput-unified-1.0.0-x64.zip) |
| 32 bits | [gameinput-unified-1.0.0-x86.zip](https://github.com/sebastiencoudrain-max/GameInput/releases/download/gameinput-unified-1.0.0/gameinput-unified-1.0.0-x86.zip) |

Pas sûr ? Prenez **64 bits**. [Comment vérifier](docs/installer/PREPARER.md#architecture).

## 🚀 Installer en 3 étapes

1. **Copiez** `gameinput.dll`, `SDL3.dll` et `gameinput.ini` (contenus dans l'archive) dans le dossier du jeu, à côté de son programme `.exe`. Pour beaucoup de jeux, c'est le sous-dossier `Binaries/Win64`.
2. **Sous Linux, dans Steam :** Propriétés du jeu → Options de lancement → collez :
   `WINEDLLOVERRIDES="gameinput=n,b" %command%`
3. **Lancez le jeu.** Un fichier `gameinput-unified-….log` apparaît dans le dossier ? Le jeu a bien chargé notre fichier : testez votre manette.

> ⚠️ **Suivez plutôt le guide détaillé si** le dossier du jeu contient déjà un `gameinput.dll` ou un `SDL3.dll` (à ne pas écraser), si le champ « Options de lancement » n'est pas vide, ou si vous n'êtes pas sur Steam.

👉 **Guide détaillé pour votre système : [Installer pas à pas](docs/installer/README.md)**
(Steam Deck · Bazzite · CachyOS · Nobara · Mint/Ubuntu · Batocera · Lutris · Heroic · Bottles · Windows)

## 📚 Aide

[Comment ça marche ?](docs/COMMENT_CA_MARCHE.md) · [Dépannage](docs/DEPANNAGE.md) · [Questions fréquentes](docs/FAQ.md) · [Réglages](docs/REGLAGES.md) · [Désinstaller](docs/installer/DESINSTALLER.md) · [Toute la documentation](docs/README.md)

## ⚠️ À savoir avant d'essayer

- **Ça ne marchera pas avec tous les jeux.** La lecture des manettes a été validée par le mainteneur sur un jeu (**RENNSPORT**, sous **Batocera 44 / Proton**, avec une et deux manettes), avec la version 0.1.0. La 1.0.0 conserve cette logique et ajoute des diagnostics. Elle n'a pas encore été testée sur du matériel. En cas de problème, la [0.1.0](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/gameinput-unified-0.1.0) reste disponible.
- **Manettes uniquement** : pas de volant, clavier ni souris.
- **Jeux en ligne avec anti-triche** : abstenez-vous en cas de doute ([pourquoi](docs/FAQ.md#anti-triche)).
- Ce projet n'est **pas affilié à Microsoft ni à Valve**.

## 🤝 Aidez-nous : dites-nous si ça marche

Vous avez essayé ? **Partagez votre résultat**, même si ça n'a pas marché : c'est la meilleure façon de faire avancer le projet.
→ **[Partager votre résultat](docs/SIGNALER_UN_RESULTAT.md)**

---

<details>
<summary><strong>🇬🇧 In English</strong></summary>

**GameInput unified** is a community, open-source (GPL-3.0) drop-in `gameinput.dll` that lets Windows games using Microsoft **GameInput** see your controller under **Proton/Wine**. Copy `gameinput.dll`, `SDL3.dll` and `gameinput.ini` next to the game's actual `.exe` (often `Binaries/Win64`), add `WINEDLLOVERRIDES="gameinput=n,b" %command%` to the Steam launch options, and launch. A new `gameinput-unified-….log` file in that folder means the game loaded the DLL. Recommended release: **1.0.0** ([x64](https://github.com/sebastiencoudrain-max/GameInput/releases/download/gameinput-unified-1.0.0/gameinput-unified-1.0.0-x64.zip) · [x86](https://github.com/sebastiencoudrain-max/GameInput/releases/download/gameinput-unified-1.0.0/gameinput-unified-1.0.0-x86.zip)); the archive's `INSTALL.md` is the English installation guide. Physical validation so far: RENNSPORT / Batocera 44 / Proton (0.1.0 logic). Gamepads only. Full English documentation: [docs/en](docs/en/README.md) *(planned)*. Not affiliated with Microsoft or Valve.

</details>

<details>
<summary><strong>Autres versions et contenu du dépôt</strong> (testeurs et développeurs)</summary>

| Version | Statut |
|---|---|
| GameInput unifié **0.1.0** | Version stable précédente, validée sur RENNSPORT / Batocera 44 (logique RC5). Solution de repli. |
| GameInput2XInput **1.5.0** | Ancienne génération (XInput seul, un seul fichier), stable. [Guide séparé](https://github.com/sebastiencoudrain-max/GameInput/tree/master). Ne jamais la mélanger avec la version unifiée. |
| SDL3 POC, HID, Steam Input, sonde guidée | Expériences et outils de diagnostic pour développeurs. |

**Dépôt :** [unified/](unified/) code du runtime · [backends/](backends/README.md) instantanés de référence · [tools/](tools/README.md) diagnostics · [tests/](tests/README.md) tests automatiques · [reviews/](reviews/README.md) revues techniques publiques · [docs/](docs/README.md) documentation.

Licence [GPL-3.0](LICENSE) · Projet d'origine : [andrew-ld/gameinput2xinput](https://github.com/andrew-ld/gameinput2xinput) · [Composants tiers](THIRD_PARTY_NOTICES.md) · [Sécurité](SECURITY.md) · [Contribuer](CONTRIBUTING.md)

</details>
