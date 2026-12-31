# Fonctionnement

[English](../en/HOW_IT_WORKS.md) · [Accueil](../../README.md)

## Vue d'ensemble

```
manette ──► XInput de Wine ──► keyB-mapping ──► clavier et souris (SendInput) ──► jeu
                                    ▲      └──► manette remappée (nom xinput) ──► jeu
                              profil .vdf
```

Tout se passe dans le processus du jeu. Rien ne tourne en dehors, et tout s'arrête avec lui.

## 1. Être chargée par le jeu

Un jeu Windows demande certaines DLL par leur nom, par exemple `version.dll`. Windows et Wine cherchent d'abord dans le dossier du jeu. En portant ce nom, keyB-mapping est chargée sans modifier le jeu.

Wine préfère toutefois ses propres DLL pour les noms système. La variable `WINEDLLOVERRIDES="version=n,b"` inverse cette préférence pour ce seul nom.

## 2. Relayer la vraie DLL

Le jeu a toujours besoin des fonctions d'origine. Au chargement, keyB-mapping :

1. regarde sous quel nom elle a été chargée ;
2. charge la DLL du même nom depuis le dossier système de Wine ;
3. transmet chaque appel à la fonction d'origine, sans toucher à ses paramètres.

Un même fichier contient les 333 fonctions des neuf DLL possibles. Il suffit donc de le renommer. Une fonction absente du système répond par une erreur propre au lieu de faire planter le jeu.

La liste est dans `src/exports.txt` ; `tools/generate_exports.py` en tire la table de relais.

## 3. Lire le profil

Le fichier `.vdf` est au format texte KeyValues de Valve. La lecture se fait en trois étapes :

1. **Analyse** (`src/vdf.hpp`) : le texte devient un arbre. Taille, profondeur et nombre d'éléments sont limités. Les directives `#include` ne sont jamais suivies.
2. **Compilation** (`src/profile.hpp`) : un fichier Steam garde d'anciens groupes désactivés. Seuls les groupes actifs sont retenus, avec leurs références et leurs mode shifts. Ce qui ne peut pas être résolu est signalé.
3. **Exécution** (`src/mapper.hpp`) : le moteur applique le profil à l'état de la manette.

## 4. Traduire la manette

Un thread de travail lit la manette toutes les 8 ms environ, par la DLL XInput du système.

- **Touches et souris** sont envoyées avec `SendInput`. Chaque touche est comptée : si deux boutons tiennent la même touche, le jeu reçoit un seul appui et un seul relâchement.
- **Clavier :** le code de touche virtuel et le code matériel sont envoyés ensemble. Avec le code matériel seul, Wine 9.0 transmettait une touche inconnue dans nos essais.
- **Souris :** les mouvements sont découpés en petits pas, pour rester sous le seuil d'accélération du pointeur.
- **Menus radiaux :** une direction doit être tenue environ 40 ms. Un balayage rapide ne déclenche pas les entrées traversées.

Les noms de touches du profil désignent la **lettre**, pas la position sur le clavier : `W` reste W en AZERTY.

## 5. Manette virtuelle ou cachée

Sous un nom `xinput`, keyB-mapping répond elle-même quand le jeu demande l'état de la manette :

| Le profil… | Le jeu voit… | Journal |
|---|---|---|
| utilise des commandes de manette | la manette remappée | `game_pad=virtual` |
| n'utilise que clavier et souris | aucune manette | `game_pad=hidden` |
| idem, avec `HidePad=0` | la vraie manette | `game_pad=real` |
| est absent ou inutilisable | la vraie manette | `mapper idle` |

Les vibrations sont transmises à la vraie manette. Seule la première manette trouvée est traduite ; les autres sont transmises telles quelles.

Sous un autre nom (`version`, `winmm`…), le jeu voit toujours la vraie manette. S'il la gère lui-même, une commande peut agir deux fois.

**Plusieurs copies.** Un jeu peut charger la DLL sous plusieurs noms. La première copie fait le mappage ; les autres relaient et lisent le même état.

## 6. Sécurité

- Les entrées ne sont envoyées que lorsque le jeu est **au premier plan**.
- Tout est relâché quand le jeu quitte le premier plan, quand la manette se déconnecte et quand le jeu de commandes change.
- La DLL n'accède pas au réseau et n'écrit que dans son dossier : le journal et le modèle d'actions.
- Le journal contient des états, des compteurs, des numéros de ligne, le nom de l'exécutable et ceux des profils. Il ne contient ni touche, ni libellé.
- Dans un gestionnaire de plantage (`…CrashHandler…`), la DLL se contente de relayer.
- Il n'y a aucun contournement d'anti-triche ni de protection. N'utilisez pas keyB-mapping avec un jeu en ligne protégé.

## Ce qui est testé

- **Moteur :** tests portables avec AddressSanitizer et UndefinedBehaviorSanitizer, dont des fichiers abîmés et des centaines de milliers d'états de manette aléatoires.
- **DLL :** 22 scénarios sous Wine, en 32 et 64 bits, sous sept noms (`version`, `winmm`, `winhttp`, `dinput8`, `xinput1_3`, `xinput1_4`, `xinput9_1_0`), avec un programme de test et une manette simulée. `xinput1_1` et `xinput1_2` ne sont pas couverts.
- **Non testé automatiquement :** les vraies manettes, les vrais jeux, Proton, Windows.
