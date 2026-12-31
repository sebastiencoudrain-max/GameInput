# keyB-mapping

**Play Windows games with a gamepad under Wine or Proton, using Steam Input `.vdf` profiles, without Steam.**
**Jouez à des jeux Windows à la manette sous Wine ou Proton, avec les profils `.vdf` de Steam Input, sans Steam.**

[English](#english) · [Français](#français)

## English

keyB-mapping is a `version.dll` placed in the game folder. It reads your pad, applies a Steam Input profile (`.vdf`) and sends the game keyboard and mouse input, or a remapped pad. It was made for Batocera and Proton, and uses nothing specific to them, so it can be used in other Wine environments.

- **General:** nothing in the DLL is specific to a game. The profile decides everything.
- **Always the same installation:** one file name, one line in `autorun.cmd`, for every game. 32 and 64-bit.
- **Independent:** no Steam, no service, no driver, no change to the system. It is not part of the GameInput DLL.
- **Radial menus on screen**, over the game: the entry you aim at slides out of the wheel, and the names are found automatically.
- **No double input:** the game sees the remapped pad, or no pad when the profile is keyboard and mouse only.

**Download:** [keyB-mapping 0.7.0](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/keyb-mapping-0.7.0) (experimental)

**Quick start on Batocera**

1. `sh check-game.sh "/userdata/roms/windows/My Game.pc"` tells whether the game is `x64` or `x86`, and whether it uses `version.dll`.
2. Copy `x64/version.dll` or `x86/version.dll` next to the game executable.
3. Put a Steam Input `.vdf` next to it.
4. In `autorun.cmd`, one single `ENV=` line:

   ```
   ENV=env WINEDLLOVERRIDES="${WINEDLLOVERRIDES};version=n,b"
   ```

| Guide | Content |
|---|---|
| [Installation](docs/en/INSTALLATION.md) | Batocera step by step, Proton, Lutris, Heroic, plain Wine, removal |
| [Configuration](docs/en/CONFIGURATION.md) | Finding and choosing a `.vdf`, options, native actions, what is supported |
| [How it works](docs/en/HOW_IT_WORKS.md) | Loading, relay, mapping engine, virtual pad, safety |
| [Troubleshooting](docs/en/TROUBLESHOOTING.md) | Reading the journal, common problems |
| [Example: Oxygen Not Included](examples/oxygen-not-included/README.md) | A complete setup with the profile download links |

**Status: experimental, 0.7.0.** Automated tests cover the engine, and 38 scenarios under Wine 9.0 with a scripted pad. Version 0.6.1, with its menus on screen, was confirmed in one game on Batocera by the maintainer; the redrawn wheel of 0.7.0 and the action layers have not been played yet. Native Windows is untested.

**Do not use it with online games protected by anti-cheat:** a replaced DLL and simulated input can be taken for cheating.

## Français

keyB-mapping est une `version.dll` placée dans le dossier du jeu. Elle lit votre manette, applique un profil Steam Input (`.vdf`) et envoie au jeu du clavier et de la souris, ou une manette remappée. Elle a été faite pour Batocera et Proton, sans rien utiliser qui leur soit propre : elle est donc utilisable dans d'autres environnements Wine.

- **Générale :** rien dans la DLL n'est propre à un jeu. C'est le profil qui décide de tout.
- **Toujours la même installation :** un seul nom de fichier et une seule ligne dans `autorun.cmd`, pour tous les jeux. 32 et 64 bits.
- **Indépendante :** ni Steam, ni service, ni pilote, ni modification du système. Elle ne fait pas partie de la DLL GameInput.
- **Menus radiaux affichés à l'écran**, par-dessus le jeu : l'entrée visée se détache de la roue, et les noms sont trouvés automatiquement.
- **Pas de double commande :** le jeu voit la manette remappée, ou aucune manette si le profil n'utilise que le clavier et la souris.

**Téléchargement :** [keyB-mapping 0.7.0](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/keyb-mapping-0.7.0) (expérimental)

**Démarrage rapide sur Batocera**

1. `sh check-game.sh "/userdata/roms/windows/Mon Jeu.pc"` indique si le jeu est en `x64` ou `x86`, et s'il utilise `version.dll`.
2. Copiez `x64/version.dll` ou `x86/version.dll` à côté de l'exécutable du jeu.
3. Placez un `.vdf` de Steam Input à côté.
4. Dans `autorun.cmd`, une seule ligne `ENV=` :

   ```
   ENV=env WINEDLLOVERRIDES="${WINEDLLOVERRIDES};version=n,b"
   ```

| Guide | Contenu |
|---|---|
| [Installation](docs/fr/INSTALLATION.md) | Batocera pas à pas, Proton, Lutris, Heroic, Wine seul, retrait |
| [Configuration](docs/fr/CONFIGURATION.md) | Trouver et choisir un `.vdf`, options, actions natives, ce qui est pris en charge |
| [Fonctionnement](docs/fr/FONCTIONNEMENT.md) | Chargement, relais, moteur de mappage, manette virtuelle, sécurité |
| [Dépannage](docs/fr/DEPANNAGE.md) | Lire le journal, problèmes courants |
| [Exemple : Oxygen Not Included](examples/oxygen-not-included/README.md) | Une installation complète avec les liens de téléchargement du profil |

**État : expérimental, 0.7.0.** Des tests automatiques couvrent le moteur, ainsi que 38 scénarios sous Wine 9.0 avec une manette simulée. La version 0.6.1, avec ses menus à l'écran, a été confirmée dans un jeu sur Batocera par le mainteneur ; la roue redessinée de la 0.7.0 et les couches d'actions n'ont pas encore été jouées. Windows natif n'est pas testé.

**Ne l'utilisez pas avec un jeu en ligne protégé par un anti-triche :** une DLL remplacée et des entrées simulées peuvent être prises pour de la triche.

## Build / Compilation

MinGW-w64 (`x86_64` and/et `i686`), Python 3: `tools/build.sh` → `dist/`. Tests: `g++ -std=c++17 tests/mapper_tests.cpp && ./a.out`, `tests/wine/run.sh dist`.

## Licence

[GPL-3.0-or-later](LICENSE). Steam and Steam Input are trademarks of Valve; this project is not affiliated with Valve, Batocera or Klei. Profiles (`.vdf`) belong to their authors and are not distributed here. / Steam et Steam Input sont des marques de Valve ; ce projet n'est affilié ni à Valve, ni à Batocera, ni à Klei. Les profils (`.vdf`) appartiennent à leurs auteurs et ne sont pas distribués ici.
