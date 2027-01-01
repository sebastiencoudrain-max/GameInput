# GameInput unified 1.8.0-rc.1 — candidate / préversion

La stable **1.7.1** est la version recommandée ; cette candidate n'est pas une certification de compatibilité physique. Stable **1.7.1** is the recommended release; this candidate is not a physical compatibility certification.

## Français

Cette candidate reprend la stable 1.7.1 et y ajoute le clavier et la souris, ainsi que les corrections du retour de force des préversions internes 1.7.2 : arrêts confirmés et retentés, délai entre répétitions respecté ([détails](https://github.com/sebastiencoudrain-max/GameInput/blob/main/unified/RELEASE_NOTES_1.7.2-rc.2.md)). Pour jouer à la manette, la 1.7.1 suffit.

- **Clavier et souris, désactivés par défaut.** `[Input] Keyboard=true` et/ou `Mouse=true` présentent au jeu un clavier et une souris lus par GameInput, dans tous les modes (XInput, SDL3, Hybride). À n'activer que pour un jeu qui lit son clavier ou sa souris par GameInput ; la plupart des jeux n'en ont pas besoin. Le `gameinput.ini` fourni garde `false`.
- Un clavier et une souris **agrégés** (tous les claviers, toutes les souris). Clavier : touches tenues (32 au plus), code de balayage avec préfixe étendu, touche virtuelle gauche/droite, caractère imprimé sur la touche (lettres en majuscules, sans Maj/AltGr, approché). Souris : boutons gauche/droit/milieu/X1/X2, déplacement relatif cumulé, molettes verticale et horizontale. Lectures v0/v1/v2, historique, rappels de lecture et de périphérique.
- Source : entrée brute Win32 (raw input) sur une fenêtre invisible du thread propriétaire ; user32 chargé dynamiquement, KERNEL32 reste la seule importation statique.
- **Premier plan seulement** : rien n'est pris quand une autre application est au premier plan ; quitter le premier plan relâche toutes les touches et boutons.
- **L'entrée brute du jeu est prioritaire** : si le jeu lit déjà lui-même le clavier ou la souris en raw input, la classe n'est pas prise (le périphérique n'apparaît pas) ; s'il la prend plus tard, la DLL la lui laisse pour toute la session.
- Journal : `input`, `kbm … status=…`, `kbm … connect`, compteurs au heartbeat ; **aucune touche, aucun caractère, aucune position n'est écrit**.
- Inchangé : manettes, volants, retour de force, vibrations, valeurs par défaut, ABI et pins. Tests : suite portable `keyboard_mouse`, DLL de fixture avec enregistrements scriptés (v0/v1, arrière-plan, rappels), inscription raw input réelle sur la CI Windows, cas désactivé. Non vérifié : Windows réel avec clavier/souris, Wine, Proton, gamescope, Batocera, jeu. Recette : [TEST_FR.md, section R](TEST_FR.md).

## English

This candidate is stable 1.7.1 plus the keyboard and mouse, and the force-feedback fixes of the unpublished 1.7.2 candidates: confirmed and retried stops, respected delay between repetitions ([details](https://github.com/sebastiencoudrain-max/GameInput/blob/main/unified/RELEASE_NOTES_1.7.2-rc.2.md)). To play with a controller, 1.7.1 is enough.

- **Keyboard and mouse, off by default.** `[Input] Keyboard=true` and/or `Mouse=true` present a keyboard and a mouse to games that read them through GameInput, in every mode. Enable only for such a game; the provided INI keeps `false`.
- One aggregate keyboard and one aggregate mouse. Held keys (at most 32) with prefixed scan code, left/right virtual key and approximate key-cap code point; mouse buttons, cumulative relative motion and wheels; v0/v1/v2 readings, history and callbacks.
- Win32 raw input on a message-only window of the owner thread, user32 loaded dynamically. Foreground only; leaving the foreground releases everything. A raw input class registered by the game is never taken, and given up for the session if the game registers it later.
- Log lines carry counts and statuses only, never key, character or position values. Gamepads, wheels, force feedback, rumble, defaults, ABI and pins unchanged. Portable suite, scripted fixture DLL, real raw input registration on Windows CI, default-off case; no physical or Wine/Proton verification.
