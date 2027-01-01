# GameInput unifié

> 🧪 **Candidate en test : GameInput unifié 1.8.0-rc.1** : clavier et souris pour les jeux qui les lisent par GameInput, **désactivés par défaut** (`[Input] Keyboard=true` / `Mouse=true` pour les activer) ; avec, de la 1.7.2, les arrêts du retour de force confirmés et le diagnostic Hybrid mixte ; les manettes reçues en HID sont inscrites dans `gameinput.ini`, avec le choix du pilote (HIDAPI ou DirectInput) manette par manette, en plus de la base de correspondances communautaire de la 1.6 et des volants, du retour de force, du bouton Xbox/Guide, de la batterie et du gyroscope de la 1.5 ([notes](unified/RELEASE_NOTES_1.8.0-rc.1.md)). La version recommandée reste la **1.0.0** ci-dessous.

### Votre manette ne fonctionne pas dans un jeu Windows sous Linux ? Ce petit fichier peut régler ça.

Certains jeux Windows récents lisent les manettes avec une technologie de Microsoft appelée **GameInput**, dont la prise en charge peut être absente ou incomplète selon la version de Proton et Wine. Résultat : le jeu démarre, mais **ignore votre manette**. GameInput unifié est un fichier à **déposer dans le dossier du jeu** : il répond au jeu à la place de Microsoft et lui transmet votre manette.

- ✅ **Gratuit et libre** (GPL-3.0), sans compte ni inscription
- ✅ **Rien à installer dans le système** : pas de pilote, pas de mot de passe
- ✅ **Réversible** : sauvegardez les fichiers et réglages existants avant installation
- 🧪 Prévu pour Steam Deck, Bazzite, CachyOS, Nobara, Mint, Ubuntu, Batocera et tout Linux avec Steam ou Wine. **La plupart de ces systèmes restent à tester** : votre essai compte.

## ⬇️ Télécharger

**Version recommandée : GameInput unifié 1.0.0**

| Votre jeu est en… | Téléchargement |
|---|---|
| **64 bits** (la grande majorité des jeux récents) | [gameinput-unified-1.0.0-x64.zip](https://github.com/sebastiencoudrain-max/GameInput/releases/download/gameinput-unified-1.0.0/gameinput-unified-1.0.0-x64.zip) |
| 32 bits | [gameinput-unified-1.0.0-x86.zip](https://github.com/sebastiencoudrain-max/GameInput/releases/download/gameinput-unified-1.0.0/gameinput-unified-1.0.0-x86.zip) |

Pas sûr ? Vérifiez l'architecture du vrai exécutable. [Comment vérifier](docs/installer/PREPARER.md#architecture).

## 🚀 Installer en 3 étapes

1. **Sauvegardez** les fichiers existants, puis **copiez** `gameinput.dll`, `SDL3.dll` et `gameinput.ini` (contenus dans l'archive) dans le dossier du jeu, à côté de son programme `.exe`. Pour beaucoup de jeux, c'est le sous-dossier `Binaries/Win64`.
2. **Sous Linux, dans Steam :** Propriétés du jeu → Options de lancement → collez :
   ```sh
   WINEDLLOVERRIDES="gameinput=n,b" %command%
   ```
3. **Lancez le jeu.** Un nouveau fichier `gameinput-unified-….log` apparaît dans le dossier de la DLL ? Notre DLL a été appelée : testez votre manette. L'absence de journal ne prouve pas à elle seule une absence de chargement.

> ⚠️ **Suivez plutôt le guide détaillé si** le dossier du jeu contient déjà un `gameinput.dll` ou un `SDL3.dll` (à ne pas écraser), si le champ « Options de lancement » n'est pas vide, ou si vous n'êtes pas sur Steam.

👉 **Guide détaillé pour votre système : [Installer pas à pas](docs/installer/README.md)**
(Steam Deck · Bazzite · CachyOS · Nobara · Mint/Ubuntu · Batocera · Lutris · Heroic · Bottles · Windows)

## 📚 Aide

[Comment ça marche ?](docs/COMMENT_CA_MARCHE.md) · [Dépannage](docs/DEPANNAGE.md) · [Questions fréquentes](docs/FAQ.md) · [Réglages](docs/REGLAGES.md) · [Désinstaller](docs/installer/DESINSTALLER.md) · [Toute la documentation](docs/README.md)

## ⚠️ À savoir avant d'essayer

- **Ça ne marchera pas avec tous les jeux.** La lecture des manettes a été validée par le mainteneur sur un jeu (**RENNSPORT**, sous **Batocera 44 / Proton**, avec une et deux manettes), avec la RC5 (logique de la stable 0.1.0), dans un jeu à un seul joueur. La 1.0.0 conserve les principes de lecture et ajoute des diagnostics avancés. Le **18/12/2026, le mainteneur a confirmé que la recette 1.0.0 fonctionne dans RENNSPORT sur Batocera 44 / Proton**. **DreamWorks Shrek 2 Remastered est également confirmé sur 1.0.0 / Batocera 44 / Proton, vibrations et reconnexion comprises.** **Kingdom Come: Deliverance II** a été joué plusieurs heures sans problème avec la candidate **1.7.1-rc.1**, vibrations et reconnexion comprises (Batocera / Proton, signalé le 01/01/2027). Les autres jeux, systèmes et configurations restent à tester. [Jeux validés et candidats](docs/compatibility/GAMES.md). En cas de problème, la [0.1.0](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/gameinput-unified-0.1.0) reste disponible.
- **Manettes uniquement** avec la 1.0.0 : pas de volant, clavier ni souris. Les candidates 1.5 à 1.7 ajoutent les volants et le retour de force, la 1.8 le clavier et la souris (désactivés par défaut), encore à tester.
- **Jeux en ligne avec anti-triche** : abstenez-vous en cas de doute ([pourquoi](docs/FAQ.md#anti-triche)).
- Ce projet n'est **pas affilié à Microsoft ni à Valve**.

## 🤝 Aidez-nous : dites-nous si ça marche

Vous avez essayé ? **Partagez votre résultat**, même si ça n'a pas marché : c'est la meilleure façon de faire avancer le projet.
→ **[Partager votre résultat](docs/SIGNALER_UN_RESULTAT.md)**

---

<details>
<summary><strong>🇬🇧 In English</strong></summary>

> 🧪 **Candidate under test: GameInput unified 1.8.0-rc.1**: keyboard and mouse for games that read them through GameInput, **off by default** (`[Input] Keyboard=true` / `Mouse=true` to turn them on); with, from 1.7.2, confirmed force-feedback stops and mixed Hybrid diagnostics; controllers received as HID are written to `gameinput.ini`, with a per-controller choice of driver (HIDAPI or DirectInput), on top of the 1.6 community mapping database and the 1.5 racing wheels, force feedback, Xbox/Guide button, battery and gyroscope ([notes](unified/RELEASE_NOTES_1.8.0-rc.1.md)). The recommended release is still **1.0.0** below.

### Your controller doesn't work in a Windows game on Linux? This small file may fix it.

Some recent Windows games read controllers through a Microsoft technology called **GameInput**, whose support may be missing or incomplete depending on your Proton and Wine version. The result: the game starts but **ignores your controller**. GameInput unified is a file you **drop into the game's folder**: it answers the game in Microsoft's place and passes your controller on to it.

- ✅ **Free and open source** (GPL-3.0), no account or sign-up
- ✅ **Nothing to install on the system**: no driver, no password
- ✅ **Reversible**: back up the existing files and settings before installing
- 🧪 Intended for Steam Deck, Bazzite, CachyOS, Nobara, Mint, Ubuntu, Batocera and any Linux with Steam or Wine. **Most of these systems are still untested**: your try counts.

#### ⬇️ Download

**Recommended release: GameInput unified 1.0.0**

| Your game is… | Download |
|---|---|
| **64-bit** (the vast majority of recent games) | [gameinput-unified-1.0.0-x64.zip](https://github.com/sebastiencoudrain-max/GameInput/releases/download/gameinput-unified-1.0.0/gameinput-unified-1.0.0-x64.zip) |
| 32-bit | [gameinput-unified-1.0.0-x86.zip](https://github.com/sebastiencoudrain-max/GameInput/releases/download/gameinput-unified-1.0.0/gameinput-unified-1.0.0-x86.zip) |

Not sure? Check the architecture of the actual executable. [How to check](docs/en/install/PREPARE.md#architecture).

#### 🚀 Install in 3 steps

1. **Back up** the existing files, then **copy** `gameinput.dll`, `SDL3.dll` and `gameinput.ini` (from the archive) into the game's folder, next to its `.exe` program. For many games, this is the `Binaries/Win64` subfolder.
2. **On Linux, in Steam:** game Properties → Launch Options → paste:
   ```sh
   WINEDLLOVERRIDES="gameinput=n,b" %command%
   ```
3. **Launch the game.** A new `gameinput-unified-….log` file appears in the DLL's folder? Our DLL was called: test your controller. The absence of a log does not, on its own, prove that the DLL was not loaded.

> ⚠️ **Follow the detailed guide instead if** the game's folder already contains a `gameinput.dll` or an `SDL3.dll` (do not overwrite them), if the "Launch Options" field is not empty, or if you are not on Steam.

👉 **Detailed guide for your system: [Step-by-step installation](docs/en/install/README.md)**
(Steam Deck · Bazzite · CachyOS · Nobara · Mint/Ubuntu · Batocera · Lutris · Heroic · Bottles · Windows)

#### 📚 Help

[How does it work?](docs/en/HOW_IT_WORKS.md) · [Troubleshooting](docs/en/TROUBLESHOOTING.md) · [FAQ](docs/en/FAQ.md) · [Settings](docs/en/SETTINGS.md) · [Uninstall](docs/en/install/UNINSTALL.md) · [All the documentation](docs/en/README.md)

#### ⚠️ Good to know before trying

- **It won't work with every game.** Controller input was validated by the maintainer on one game (**RENNSPORT**, on **Batocera 44 / Proton**, with one and two controllers), with RC5 (the logic of stable 0.1.0), in a single-player game. 1.0.0 keeps the same input principles and adds advanced diagnostics. On **18/12/2026, the maintainer confirmed that the 1.0.0 test run works in RENNSPORT on Batocera 44 / Proton**. **DreamWorks Shrek 2 Remastered is also confirmed on 1.0.0 / Batocera 44 / Proton, including vibration and reconnection.** **Kingdom Come: Deliverance II** was played for several hours without any problem with the **1.7.1-rc.1** candidate, including vibration and reconnection (Batocera / Proton, reported on 01/01/2027). Other games, systems and configurations remain to be tested. [Validated and candidate games](docs/compatibility/GAMES.md). If you run into trouble, [0.1.0](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/gameinput-unified-0.1.0) remains available.
- **Controllers only** with 1.0.0: no wheel, keyboard or mouse. The 1.5 to 1.7 candidates add racing wheels and force feedback, 1.8 the keyboard and mouse (off by default), still to be tested.
- **Online games with anti-cheat**: if in doubt, don't ([why](docs/en/FAQ.md#anti-cheat)).
- This project is **not affiliated with Microsoft or Valve**.

#### 🤝 Help us: tell us whether it works

Tried it? **Share your result**, even if it didn't work: it's the best way to move the project forward.
→ **[Share your result](docs/en/SHARE_YOUR_RESULT.md)**

Developers: [technical reference](unified/README.md) · [short technical install guide](unified/INSTALL.md) · [community compatibility](docs/compatibility/COMMUNITY_COMPATIBILITY.md).

</details>

<details>
<summary><strong>Autres versions et contenu du dépôt</strong> (testeurs et développeurs)</summary>

| Version | Statut |
|---|---|
| GameInput unifié **1.8.0-rc.1** | Candidate en test (préversion, inclut 1.1 à 1.8). Nouveautés 1.5 à 1.8 sans recette physique. [Notes](unified/RELEASE_NOTES_1.8.0-rc.1.md) |
| GameInput unifié **0.1.0** | Version stable précédente, validée sur RENNSPORT / Batocera 44 (logique RC5). Solution de repli. |
| GameInput2XInput **1.5.0** | Ancienne génération (XInput seul, un seul fichier), stable. [Guide séparé](https://github.com/sebastiencoudrain-max/GameInput/tree/master). Ne jamais la mélanger avec la version unifiée. |
| GameInput2XInput 1.6.0 RC1 | [Préversion indépendante](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/v1.6.0-rc1). |
| [SDL3 POC](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/sdl3-poc-0.7.0), HID, Steam Input, sonde guidée | Expériences et outils de diagnostic pour développeurs. |

**Dépôt :** [unified/](unified/README.md) code du runtime · [backends/](backends/README.md) instantanés de référence · [tools/](tools/README.md) diagnostics · [tests/](tests/README.md) tests automatiques · [reviews/](reviews/README.md) revues techniques publiques · [docs/](docs/README.md) documentation.

`main` est la branche active. `Gameinput`, `migration/monorepo`, les branches spécialisées et les tags restent des points de référence distincts. Voir [intégration](INTEGRATION.md), [branches](docs/BRANCHING.md), [changelog](CHANGELOG.md) et [manifest des sources](UPSTREAM_SOURCES.json).

Licence [GPL-3.0](LICENSE) · Projet d'origine : [andrew-ld/gameinput2xinput](https://github.com/andrew-ld/gameinput2xinput) · [Composants tiers](THIRD_PARTY_NOTICES.md) · [Sécurité](SECURITY.md) · [Contribuer](CONTRIBUTING.md)

</details>
