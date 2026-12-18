# GameInput unifié

> 🧪 **Candidate en test : GameInput unifié 1.4.0-rc.1** (`CreateDispatcher`, enregistrements de rappels, gestion de l'arrière-plan devenue optionnelle, `GameInputInitialize` et API v2 partielle ; [notes](unified/RELEASE_NOTES_1.4.0-rc.1.md)). La version recommandée reste la **1.0.0** ci-dessous.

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

- **Ça ne marchera pas avec tous les jeux.** La lecture des manettes a été validée par le mainteneur sur un jeu (**RENNSPORT**, sous **Batocera 44 / Proton**, avec une et deux manettes), avec la RC5 (logique de la stable 0.1.0), dans un jeu à un seul joueur. La 1.0.0 conserve les principes de lecture et ajoute des diagnostics avancés. Le **18/12/2026, le mainteneur a confirmé que la recette 1.0.0 fonctionne dans RENNSPORT sur Batocera 44 / Proton**. **DreamWorks Shrek 2 Remastered est également confirmé sur 1.0.0 / Batocera 44 / Proton, vibrations et reconnexion comprises.** Les autres jeux, systèmes et configurations restent à tester. [Jeux validés et candidats](docs/compatibility/GAMES.md). En cas de problème, la [0.1.0](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/gameinput-unified-0.1.0) reste disponible.
- **Manettes uniquement** : pas de volant, clavier ni souris.
- **Jeux en ligne avec anti-triche** : abstenez-vous en cas de doute ([pourquoi](docs/FAQ.md#anti-triche)).
- Ce projet n'est **pas affilié à Microsoft ni à Valve**.

## 🤝 Aidez-nous : dites-nous si ça marche

Vous avez essayé ? **Partagez votre résultat**, même si ça n'a pas marché : c'est la meilleure façon de faire avancer le projet.
→ **[Partager votre résultat](docs/SIGNALER_UN_RESULTAT.md)**

---

<details>
<summary><strong>🇬🇧 In English</strong></summary>

**GameInput unified** is a community, open-source (GPL-3.0) drop-in `gameinput.dll` that lets Windows games using Microsoft **GameInput** see your controller under **Proton/Wine**. Back up existing files and settings; copy `gameinput.dll`, `SDL3.dll` and `gameinput.ini` next to the game's actual `.exe` (often `Binaries/Win64`; if the game already has SDL3.dll, leave it intact and select XInput only), add `WINEDLLOVERRIDES="gameinput=n,b" %command%` to the Steam launch options, and launch. A fresh `gameinput-unified-….log` in the DLL folder confirms the factory was called; absence of a log is not decisive. Recommended release: **1.0.0** ([x64](https://github.com/sebastiencoudrain-max/GameInput/releases/download/gameinput-unified-1.0.0/gameinput-unified-1.0.0-x64.zip) · [x86](https://github.com/sebastiencoudrain-max/GameInput/releases/download/gameinput-unified-1.0.0/gameinput-unified-1.0.0-x86.zip)); the archive's `INSTALL.md` is the English installation guide. Physical acceptance reported by the maintainer: RENNSPORT and DreamWorks Shrek 2 Remastered / Batocera 44 / Proton (1.0.0, 18 December 2026; RENNSPORT RC5 historical). Shrek: vibration and reconnect verified. [Tested and candidate games](docs/compatibility/GAMES.md). Gamepads only. **[Full English documentation](docs/en/README.md)** ([installation](docs/en/install/README.md) · [troubleshooting](docs/en/TROUBLESHOOTING.md) · [FAQ](docs/en/FAQ.md)) · [Short technical install guide](unified/INSTALL.md) · [Technical reference](unified/README.md) · [Community compatibility](docs/compatibility/COMMUNITY_COMPATIBILITY.md). Not affiliated with Microsoft or Valve.

</details>

<details>
<summary><strong>Autres versions et contenu du dépôt</strong> (testeurs et développeurs)</summary>

| Version | Statut |
|---|---|
| GameInput unifié **0.1.0** | Version stable précédente, validée sur RENNSPORT / Batocera 44 (logique RC5). Solution de repli. |
| GameInput2XInput **1.5.0** | Ancienne génération (XInput seul, un seul fichier), stable. [Guide séparé](https://github.com/sebastiencoudrain-max/GameInput/tree/master). Ne jamais la mélanger avec la version unifiée. |
| GameInput2XInput 1.6.0 RC1 | [Préversion indépendante](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/v1.6.0-rc1). |
| [SDL3 POC](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/sdl3-poc-0.7.0), HID, Steam Input, sonde guidée | Expériences et outils de diagnostic pour développeurs. |

**Dépôt :** [unified/](unified/README.md) code du runtime · [backends/](backends/README.md) instantanés de référence · [tools/](tools/README.md) diagnostics · [tests/](tests/README.md) tests automatiques · [reviews/](reviews/README.md) revues techniques publiques · [docs/](docs/README.md) documentation.

`main` est la branche active. `Gameinput`, `migration/monorepo`, les branches spécialisées et les tags restent des points de référence distincts. Voir [intégration](INTEGRATION.md), [branches](docs/BRANCHING.md), [changelog](CHANGELOG.md) et [manifest des sources](UPSTREAM_SOURCES.json).

Licence [GPL-3.0](LICENSE) · Projet d'origine : [andrew-ld/gameinput2xinput](https://github.com/andrew-ld/gameinput2xinput) · [Composants tiers](THIRD_PARTY_NOTICES.md) · [Sécurité](SECURITY.md) · [Contribuer](CONTRIBUTING.md)

</details>
