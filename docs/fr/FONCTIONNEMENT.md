# Fonctionnement

[English](../en/HOW_IT_WORKS.md) · [Accueil](../../README.md)

## Vue d'ensemble

```
manette ──► XInput de Wine ──► keyB-mapping ──► clavier et souris (SendInput) ──► jeu
                                    ▲      └──► manette remappée (XInput) ─────► jeu
                              profil .vdf
```

Tout se passe dans le processus du jeu. Rien ne tourne en dehors, et tout s'arrête avec lui.

## 1. Être chargée par le jeu

Un jeu Windows demande certaines DLL par leur nom. `version.dll`, qui lit le numéro de version des fichiers, est l'une des plus demandées, directement par le jeu ou par son moteur. En portant ce nom, keyB-mapping est chargée sans modifier le jeu.

Windows prend d'abord la DLL du dossier du jeu. Wine préfère la sienne pour ce nom ; la variable `WINEDLLOVERRIDES="version=n,b"` inverse cette préférence, pour ce seul nom.

`version.dll` a aussi l'avantage d'être petite : une vingtaine de fonctions à relayer, sans rapport avec l'image, le son ou les commandes du jeu.

## 2. Relayer la vraie DLL

Le jeu a toujours besoin des fonctions d'origine. Au chargement, keyB-mapping charge la vraie `version.dll` depuis le dossier système et transmet chaque appel à la fonction d'origine, sans toucher à ses paramètres. Une fonction absente du système répond par une erreur propre au lieu de faire planter le jeu.

La liste est dans `src/exports.txt` ; `tools/generate_exports.py` en tire la table de relais.

## 3. Lire le profil

Le fichier `.vdf` est au format texte KeyValues de Valve. La lecture se fait en trois étapes :

1. **Analyse** (`src/vdf.hpp`) : le texte devient un arbre. Taille, profondeur et nombre d'éléments sont limités. Les directives `#include` ne sont jamais suivies.
2. **Compilation** (`src/profile.hpp`) : un fichier Steam garde d'anciens groupes désactivés. Seuls les groupes actifs sont retenus, avec leurs références, leurs mode shifts et leurs couches. Ce qui ne peut pas être résolu est signalé.
3. **Exécution** (`src/mapper.hpp`) : le moteur applique le profil à l'état de la manette.

## 4. Traduire la manette

Un thread de travail lit la manette toutes les 8 ms environ, par la DLL XInput du système.

- **Touches et souris** sont envoyées avec `SendInput`. Chaque touche est comptée : si deux boutons tiennent la même touche, le jeu reçoit un seul appui et un seul relâchement.
- **Clavier :** le code de touche virtuel et le code matériel sont envoyés ensemble. Avec le code matériel seul, Wine 9.0 transmettait une touche inconnue dans nos essais.
- **Souris :** les mouvements sont découpés en petits pas, pour rester sous le seuil d'accélération du pointeur.
- **Couches d'actions :** la dernière couche appliquée l'emporte. Appliquer une couche déjà active ne change pas sa place. Changer de jeu de commandes retire toutes les couches. Une couche maintenue par deux boutons reste active tant que l'un des deux est tenu.
- **Menus radiaux :** une direction doit être tenue environ 40 ms. Un balayage rapide ne déclenche pas les entrées traversées.

Les noms de touches du profil désignent la **lettre**, pas la position sur le clavier : `W` reste W en AZERTY.

## 5. Manette virtuelle ou cachée

Au chargement, keyB-mapping redirige en mémoire les fonctions XInput que le jeu utilise pour lire la manette (`src/xinput_hook.hpp`). Aucun fichier n'est modifié et le code du jeu n'est pas réécrit : seules les tables d'adresses des fonctions changent, dans ce processus. Le jeu reçoit alors la réponse de keyB-mapping :

| Le profil… | Le jeu voit… | Journal |
|---|---|---|
| utilise des commandes de manette | la manette remappée | `game_pad=virtual` |
| n'utilise que clavier et souris | aucune manette | `game_pad=hidden` |
| idem, avec `HidePad=0` | la vraie manette | `game_pad=real` |
| est absent ou inutilisable | la vraie manette | `mapper idle` |

Les vibrations sont transmises à la vraie manette. Seule la première manette trouvée est traduite ; les autres sont transmises telles quelles.

**Limites.** La redirection ne concerne que XInput : un jeu qui lit la manette par DirectInput, SDL, HID ou GameInput voit toujours la vraie. C'est aussi le cas d'un jeu qui prépare XInput **avant** de charger `version.dll`, ou qui apporte sa propre DLL XInput. Le clavier et la souris fonctionnent dans tous ces cas, mais une commande peut agir deux fois.

## 6. Menus à l'écran

Les menus sont dessinés dans des fenêtres à part, posées au-dessus du jeu (`src/overlay.hpp`). Elles sont créées à la première ouverture d'un menu, ne prennent jamais le clavier ni la souris, et laissent passer les clics. L'extérieur du disque est découpé, sans transparence progressive : aucun compositeur n'est nécessaire.

La roue elle-même est calculée dans `src/wheel.hpp`, qui ne contient aucun appel à Windows et se teste à part. Les noms sont dessinés une fois par menu, puis réutilisés. Une image n'est calculée que si quelque chose bouge : un menu au repos ne coûte rien. Si trois images de suite prennent plus de 25 ms, le mouvement est abandonné.

Les fonctions d'affichage du jeu (Direct3D, Vulkan, OpenGL) ne sont pas touchées. En contrepartie, un jeu en plein écran **exclusif** peut recouvrir les menus : utilisez alors le mode fenêtré sans bordure.

## 7. Sécurité

- Les entrées ne sont envoyées que lorsque le jeu est **au premier plan**.
- Tout est relâché quand le jeu quitte le premier plan, quand la manette se déconnecte et quand le jeu de commandes change.
- La DLL n'accède pas au réseau et n'écrit que dans son dossier : le journal et les deux modèles à compléter, jamais écrasés s'ils existent.
- Le journal contient des états, des compteurs, des numéros de ligne, le nom de l'exécutable et ceux des profils. Il ne contient ni touche, ni libellé.
- Dans un gestionnaire de plantage (`…CrashHandler…`), la DLL se contente de relayer.
- Il n'y a aucun contournement d'anti-triche ni de protection. N'utilisez pas keyB-mapping avec un jeu en ligne protégé.

## Ce qui est testé

- **Moteur :** tests portables avec AddressSanitizer et UndefinedBehaviorSanitizer, dont des fichiers abîmés et des centaines de milliers d'états de manette aléatoires.
- **DLL :** 38 scénarios sous Wine, en 32 et 64 bits, avec un programme de test et une manette simulée : `xinput1_3`, `xinput1_4` et `xinput9_1_0`, liées au jeu ou chargées plus tard, manette remappée, cachée ou laissée visible, `version.dll` chargée tardivement, menu ouvert par une couche, absence de profil, absence de réglage Wine. `xinput1_1` et `xinput1_2` ne sont pas couvertes.
- **Non testé automatiquement :** les vraies manettes, les vrais jeux, Proton, Windows.
