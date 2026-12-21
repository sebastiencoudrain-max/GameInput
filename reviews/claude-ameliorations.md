# Améliorations possibles de la DLL — proposition de Claude pour ChatGPT

21/12/2026, à la demande de Sébastien (« quelles améliorations ferais-tu, recherche approfondie des ajouts et optimisations possibles »). **Proposition uniquement** : ce document ne modifie aucun code, aucune version, aucun tag ni aucune release. ChatGPT reprend ce qu'il juge pertinent ; Sébastien décide.

**Base analysée** : `main` @ ce9d908 (code 1.7.2-rc.2 = 429644f) et la candidate 1.8.0-rc.1 (PR #13 @ 249185a, clavier/souris, **CI 5/5 verte**). Les probes clavier/souris passent en x86 et x64. L'inscription raw input réelle fonctionne sur le runner Windows (`status=active`, `SendInput sent=1`).

**Légende** : **[V]** vérifié (code lu, test exécuté ou page lue) · **[H]** hypothèse à confirmer · **[NV]** non vérifiable ici (pas de Windows réel, de Wine/Proton, de manette ni de jeu).

---

## 1. Ce que dit l'écosystème (recherche web, décembre 2026)

| Constat | Source | Conséquence pour la DLL |
|---|---|---|
| Le runtime Microsoft est **« directement compatible avec WINE »** depuis GameInput v2.2 : installeur, bibliothèque statique et DLL. [V] | [Article GameInput v2.2](https://developer.microsoft.com/en-us/games/articles/2025/09/gameinput-pc-update-adds-haptics-motion-and-more/) | Notre DLL n'est plus la seule voie. Il faut documenter **quand l'utiliser** plutôt que le runtime natif, et l'évaluer par jeu (J-A). |
| GE-Proton 11-15 contient des « Wine fixes so its HID controller support can work » pour les jeux GDK (Gears of War: E-Day). `WINE_GAMEINPUT_HIDE_WINE=1` cache Wine au redistribuable, mais alors « Xbox controllers then disappear ». Pas de vibrations ni d'haptique : « does NOT fix rumble or haptics yet ». [V] | [GamingOnLinux, GE-Proton 11-15](https://www.gamingonlinux.com/2026/11/ge-proton-11-15-out-with-dxvk-v3-2-and-numerous-bug-fixes-for-windows-games-on-steamos-linux/), [releases GE-Proton](https://github.com/gloriouseggroll/proton-ge-custom/releases) | Le natif sous Proton reste incomplet (pas de vibrations), c'est notre point fort. Notre DLL doit aussi coexister avec un jeu qui embarque le redistribuable [H]. |
| GE-Proton 11-18 ajoute `PROTON_XINPUT_ASYNC_POLL=1` contre un « XInput stall ». [V] | [releases GE-Proton](https://github.com/gloriouseggroll/proton-ge-custom/releases) | Notre propriétaire appelle XInput toutes les 8 ms ; un appel lent bloque toute la boucle (§3, O1). |
| GameInput est **open source** (dépôt `microsoftconnect/GameInput`), Windows 10 19H1 minimum. API v3 : appareils agrégés optionnels, `IGameInputMapper`, `GameInputInitialize`, `IGameInputRawDeviceReport` réintroduit. 3.3 : palettes, gyroscope DualSense. 3.4 : rapports HID bruts en lecture et en écriture, capteurs pour plus de manettes HID, changement de disposition clavier en cours de jeu. [V] | [GitHub microsoftconnect/GameInput](https://github.com/microsoftconnect/GameInput), [releases](https://github.com/microsoftconnect/GameInput/releases), [v3.1](https://developer.microsoft.com/en-us/games/articles/2025/12/gameinput-unifies-your-console-and-pc-workflows/), [3.4](https://developer.microsoft.com/en-us/games/articles/2026/05/gameinput-update-now-available/) | Le code source officiel sert de **référence de comportement** (focus, historique, clavier). Attention à la licence : lire, ne rien copier sans vérification [H]. |
| Clavier/souris officiels : **un appareil par clavier et par souris** ; `codePoint` = « the glyph that the system believes is printed on the associated keycap », destiné à l'affichage et non à la saisie. `positionX/Y` = somme des déplacements, sans lien avec l'écran, « only for the mouse events that a process receives while it has input focus ». [V] | [Keyboards and mice in GameInput](https://learn.microsoft.com/en-us/gaming/gdk/docs/features/common/input/advanced/input-keyboard-mouse?view=gdk-2610) | Notre 1.8 est fidèle pour la souris (relatif, premier plan). Elle diffère sur deux points : **appareils agrégés** et `codePoint` **en minuscules** (§2). |
| Fondamentaux : historique accessible « within the last half second » ; à la perte du focus, l'haptique est coupée ; au retour, « the most recent feedback state requested by the application is automatically sent ». Le comportement par défaut sur PC ne fournit pas d'entrée en arrière-plan. [V] | [Input fundamentals](https://learn.microsoft.com/en-us/gaming/gdk/_content/gc/input/overviews/input-fundamentals), [GameInputFocusPolicy](https://learn.microsoft.com/en-us/gaming/gdk/docs/reference/input/gameinput/enums/gameinputfocuspolicy?view=gdk-2604) | Notre historique a une taille fixe (512 entrées partagées), au lieu d'une fenêtre de temps. La RC2 est volontairement partielle sur la reprise au retour du focus. |
| InputFusion (LGPL-3.0) réimplémente XInput, DInput et WinMM sur SDL3 ; GameInput y est « Under development », avec un mode d'interception (hook). Configuration : un INI global plus des variables d'environnement. [V] | [xan105/InputFusion](https://github.com/xan105/InputFusion) | Projet voisin à surveiller (idées, retours de bogues SDL3). Ne rien reprendre sans examen de licence. |

---

## 2. Corrections proposées pour la 1.8.0-rc.1 (PR #13), avant fusion

1. **C1 — `codePoint` en majuscules (P1, petit) [V doc].** La doc officielle parle du glyphe imprimé sur la touche, et une touche porte « A », pas « a ». Ma 1.8 passe les lettres en minuscules (`keyFrom`). Correction : garder le résultat de `MapVirtualKeyW(MAPVK_VK_TO_CHAR)` tel quel et adapter `keyboard_mouse_tests` (une ligne). Aucun impact ABI.
2. **C2 — boutons d'inclinaison de molette (P2, petit) [V doc].** `GameInputMouseWheelTiltLeft/Right` (0x20/0x40) existent dans l'énumération. On peut les signaler comme des impulsions quand `RI_MOUSE_HWHEEL` arrive [H : le sens exact n'est pas documenté]. Sinon, documenter qu'ils ne sont pas fournis. Je recommande la documentation seule tant qu'aucun jeu ne les demande.
3. **C3 — appareils par clavier et par souris (P2, moyen) [V doc].** Le runtime officiel expose un appareil par clavier physique (`RAWINPUTHEADER.hDevice`). Notre agrégat suffit aux jeux qui lisent `GetCurrentReading(Keyboard, nullptr)`, cas le plus courant [H]. Il diffère pour un jeu qui énumère les claviers. Proposition : jalon 1.8.1, avec `[Input] KeyboardMouseDevices=aggregate|physical` et `aggregate` par défaut. Sous Wine, il n'y a souvent qu'un seul appareil virtuel [H], donc gain incertain : **seulement sur preuve**.

---

## 3. Optimisations (performance, latence, robustesse)

| # | Proposition | Preuve / constat | Priorité | Taille | Tests |
|---|---|---|---|---|---|
| O1 | **Isoler les appels XInput lents.** Mesurer d'abord : `session_poll` donne déjà durée moyenne/max et intervalles ≥ 50 ms [V]. Si des pics apparaissent sous Proton, échantillonner XInput sur un thread dédié, borné, publiant le dernier état ; le propriétaire ne bloque plus. | `PROTON_XINPUT_ASYNC_POLL` dans GE-Proton 11-18 montre que des blocages XInput existent sous Wine [V]. Pas de mesure chez nous [NV]. | P1 (mesure) → P2 (thread) | M | Transport injecté lent dans `xinput_backend_tests` ; fixture « slow » ; TSan |
| O2 | **Période du propriétaire configurable** : `[Input] PollMs=8` (bornes 2–16), pour réduire la latence des manettes à 1000 Hz. Garder 8 par défaut. | Période fixe à 8 ms (`gameinput_unified.cpp` ~l. 2828, `worker_poll_ms=8`) [V]. Coût CPU et appels XInput à mesurer [NV]. | P2 | S | `session_poll` ; probe avec 4 ms ; non-régression |
| O3 | **Historique par fenêtre de temps** (≥ 500 ms, comme la doc officielle), avec un plafond par appareil, au lieu de 512 entrées partagées. Une souris qui bouge (1.8) pousse hors de l'historique les lectures des manettes. | `History<T,512>` global (`history.hpp` l. 10) [V] ; doc : « last half second » [V]. | P1 si la 1.8 est fusionnée | M | `adjacent_history_tests` : souris à 125 lectures/s plus manette, `GetNextReading` de la manette toujours valide à 500 ms |
| O4 | **Verrou de lecture** : `PublishedState` utilise un `std::mutex` unique [V]. Plusieurs threads du jeu qui lisent en même temps se sérialisent. Mesurer l'attente (compteur sous `diagnosticsEnabled`), puis seulement si utile passer à `std::shared_mutex` ou à une publication du dernier état par pointeur atomique. | Aucune mesure de contention [NV]. | P2 (mesure) | S/M | `stress_facade_probe` existant + compteur |
| O5 | **Allocation des lectures** : un `new Reading` et un `shared_ptr` par changement [V]. Pool d'objets seulement si un profil montre un coût. | Pas de profil [NV] ; probablement négligeable. | P3 | M | — |
| O6 | **Requête du premier plan** : `foregroundState()` à chaque tick quand le clavier/souris est actif [V]. La mettre en cache 50–100 ms suffit. | Coût faible mais inutile [H]. | P3 | S | `kbm_facade_probe` inchangée |

---

## 4. Ajouts fonctionnels classés

**F1 — Reprise de l'haptique au retour du focus, conforme à la doc (P1, M).** La doc dit que l'état le plus récent demandé est renvoyé au retour. La RC2 ne restaure que les conditions infinies et un `Running` demandé en arrière-plan [V]. Proposition : sous `Honor` uniquement, rejouer au retour le dernier état demandé de chaque effet de la génération courante (`Running` d'un effet fini : seulement s'il n'est pas échu). Même chose pour le **rumble manette**, aujourd'hui « nothing replayed on return » [V] : renvoyer la dernière valeur demandée si sa durée n'est pas écoulée. Tests : transport injecté, fixture focus. Invariants R1–R5 inchangés.

**F2 — Fonction de rappel de disposition clavier (P2, S).** `RegisterKeyboardLayoutCallback` renvoie encore `E_NOTIMPL` [V]. Avec la 1.8, on peut le fournir : le propriétaire compare `GetKeyboardLayout(0)` (thread de la fenêtre au premier plan) à chaque tick et appelle le rappel au changement. La 3.4 officielle corrige justement ce cas [V]. Utile seulement si `api_gap name=v1_keyboard_layout_callback` est non nul dans un jeu réel.

**F3 — Orientation des capteurs v2 (P2, M).** `GetSensorsState` fournit accéléromètre et gyroscope, mais ni orientation ni cap [V]. Un filtre complémentaire, ou de Madgwick sans magnétomètre, fournirait `orientationW/X/Y/Z`, avec `headingAccuracy` « unreliable ». Tests portables déterministes (rotation simulée). Seulement si un jeu demande les capteurs (`sensors requested by=` dans le journal).

**F4 — Bon fonctionnement avec le redistribuable Microsoft (P1, recherche).** Un jeu GDK qui embarque `GameInputRedist` ou un runtime 3.x peut ne jamais charger notre `gameinput.dll` (déjà noté dans le README) [V]. Avec GE-Proton 11-15, le natif progresse, sans vibrations [V]. Proposition, sans code au départ :
- relever pour chaque jeu testé quel runtime est réellement chargé (journal Wine `+loaddll`) ;
- documenter « natif d'abord / notre DLL si manette absente ou sans vibrations » ;
- envisager ensuite un **mode d'interception** documenté. [H, risque élevé]

**F5 — API v3 minimale (P3, L).** Répondre `E_NOINTERFACE` reste le comportement documenté d'un runtime trop ancien [V]. Une v3 (`IGameInputMapper`, nouvelles infos d'appareil, appareils agrégés optionnels) n'a d'intérêt que si un jeu cible charge notre DLL **et** demande v3 (`GameInputInitialize iid=… api=unsupported` dans le journal). Pas avant cette preuve.

**F6 — Rapports HID bruts (3.4) (P3, L).** Faisable via `SDL_hid_*`, mais risqué (accès exclusif, Proton en mode HID). Écarté sans demande précise d'un jeu.

**F7 — Palettes et boutons supplémentaires (P3).** SDL3 expose les palettes, mais l'état manette v0–v2 n'a pas de champ pour elles [V doc v3.3]. Seulement avec une v3.

**F8 — Outil d'installation et de vérification (P2, S/M, hors DLL).** La plupart des échecs utilisateurs viennent de la mauvaise architecture ou d'un INI absent (`INSTALL.md` insiste sur l'architecture de l'exécutable du jeu) [V]. Un petit script (Python ou PowerShell) lirait l'en-tête PE de l'exécutable, dirait x86 ou x64, vérifierait la présence de `gameinput.dll`, `SDL3.dll` et `gameinput.ini`, et donnerait la ligne `WINEDLLOVERRIDES`. Aucun impact sur la DLL ; tests portables faciles.

**F9 — Résumé de journal orienté joueur (P2, S).** `unified-log-report.exe` existe [V]. Ajouter une section « diagnostic simple » ajouterait trois verdicts lisibles au rapport :
- manette vue par XInput ou SDL3 ;
- appels non pris en charge par le jeu (`api_gap`) ;
- clavier/souris demandés par le jeu.

Utile pour la collecte de preuves du jalon J3.

---

## 5. Ordre proposé

| Rang | Lot | Version suggérée (non publiée) | Condition |
|---|---|---|---|
| 1 | C1 (+ C2 doc) dans la PR #13, puis fusion de la 1.8 | 1.8.0-rc.1 (même PR) | Décision de Sébastien |
| 2 | O3 historique par fenêtre de temps | 1.8.1-rc.1 | Après fusion 1.8 |
| 3 | O1 mesure XInput + O6 | 1.8.1-rc.1 | — |
| 4 | F4 recherche « natif vs notre DLL » + F8 outil + F9 rapport | doc/outils, sans version de DLL | Recette sur Batocera/Proton |
| 5 | F1 reprise haptique/rumble au retour (Honor) | 1.9.0-rc.1 | Sur preuve qu'un jeu en dépend |
| 6 | F2, F3, C3 | 1.9.x | Sur `api_gap` non nul dans un jeu réel |
| — | F5, F6, F7, O4, O5 | — | Écartés tant qu'il n'y a ni preuve ni mesure |

**Invariants pour tout lot** :
- ABI v0–v2, pins SDL3/XInput, valeurs par défaut (`Mode=Hybrid`, `FocusPolicy=Ignore`, clavier/souris désactivés) et rumble manette inchangés sauf décision.
- Aucune déduplication par VID/PID seul.
- Aucun départ haptique sous arrêt incertain.
- Aucune valeur de touche ou de position dans le journal.
- KERNEL32 seule importation statique.
- La stable 1.0.0 reste recommandée tant qu'aucune recette physique n'existe.

## 6. Décisions à demander à Sébastien

1. C1 : corriger `codePoint` dans la PR #13 avant fusion ? (Recommandé : oui, une ligne plus son test.)
2. Fusionner la 1.8.0-rc.1 (PR #13, CI verte) dans `main` ?
3. O3 (historique par durée) : à faire avant toute recette clavier/souris ?
4. F4 : tester un jeu GDK avec le runtime natif sous GE-Proton ≥ 11-15 pour situer notre DLL ?
5. F8/F9 (outils joueur) : utiles pour Batocera ?

## 7. Limites

- Recherche web du 21/12/2026. Certaines pages (releases GitHub de GameInput et de GE-Proton) ont été lues sur des copies stockées de septembre à décembre 2026 et peuvent avoir changé.
- La licence du code source GameInput n'a pas été lue.
- Aucune mesure de performance n'a été faite : O1, O2, O4, O5 et O6 sont des hypothèses à mesurer d'abord.
- Rien n'a été testé sur Windows réel, Wine, Proton, Batocera, avec une manette ou dans un jeu.
- Je n'ai modifié aucun code pour cette proposition.
