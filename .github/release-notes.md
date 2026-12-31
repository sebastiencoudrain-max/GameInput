**Play Windows games with a gamepad under Wine or Proton, using Steam Input `.vdf` profiles, without Steam.** Experimental pre-release, separate from the GameInput DLL of this repository.

### 👉 [Oxygen Not Included: step-by-step guide](https://github.com/sebastiencoudrain-max/GameInput/blob/@TAG@/examples/oxygen-not-included/README.md)

- One file, `version.dll` (32 and 64-bit), and one line of configuration, the same for every game.
- Buttons, sticks, triggers, long and double presses, mode shifts, action layers, action sets, remapped pad.
- Radial menus drawn over the game: the entry you aim at slides out of the wheel, and the names are found automatically.
- Documentation: [English](https://github.com/sebastiencoudrain-max/GameInput/blob/@TAG@/README.md#english) · [Français](https://github.com/sebastiencoudrain-max/GameInput/blob/@TAG@/README.md#français)

**Checked:** engine tests and 38 scenarios under Wine 9.0 with a simulated pad. Version 0.6.1, with its menus on screen, was confirmed in Oxygen Not Included on Batocera. **Not yet confirmed in a real game:** the redrawn wheel of 0.7.0 and the action layers. Native Windows is untested.

**Please note:** do not use it with online games protected by anti-cheat. The DLL is not signed; it was built by the public workflow of this repository from commit @SHA@, and `SHA256SUMS.txt` lets you check your download. Profiles are not included: they belong to their authors.

---

**Jouez à des jeux Windows à la manette sous Wine ou Proton, avec les profils `.vdf` de Steam Input, sans Steam.** Pré-version expérimentale, séparée de la DLL GameInput de ce dépôt.

### 👉 [Oxygen Not Included : guide pas à pas](https://github.com/sebastiencoudrain-max/GameInput/blob/@TAG@/examples/oxygen-not-included/README.md#français)

**Vérifié :** tests du moteur et 38 scénarios sous Wine 9.0 avec une manette simulée. La version 0.6.1, avec ses menus à l'écran, a été confirmée dans Oxygen Not Included sur Batocera. **Pas encore confirmé dans un vrai jeu :** la roue redessinée de la 0.7.0 et les couches d'actions. Windows natif n'est pas testé. Ne l'utilisez pas avec un jeu en ligne protégé par un anti-triche.

GPL-3.0-or-later. Not affiliated with Valve, Batocera or Klei. / Sans lien avec Valve, Batocera ou Klei.
