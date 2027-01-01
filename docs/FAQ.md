# Questions fréquentes

🇬🇧 [English version](en/FAQ.md)

**Sommaire :** [Généralités](#generalites) · [Sécurité](#securite) · [Compatibilité](#compatibilite) · [Utilisation](#utilisation) · [Le projet](#projet)

---

<a id="generalites"></a>
## Généralités

### C'est quoi, en une phrase ?
Un petit fichier à poser dans le dossier d'un jeu Windows pour que, sous Linux, ce jeu **reconnaisse votre manette** alors qu'il l'ignorait. Explication complète : [Comment ça marche ?](COMMENT_CA_MARCHE.md)

### Est-ce un pilote ? Faut-il un mot de passe administrateur ?
Non et non. Rien n'est installé dans le système. Les fichiers restent dans le dossier du jeu, et ne concernent que ce jeu.

### Est-ce que c'est fait par Microsoft ou par Valve ?
Non. C'est un **projet communautaire indépendant**, bénévole et libre (licence GPL-3.0). Il s'appuie sur le travail d'origine d'[andrew-ld/gameinput2xinput](https://github.com/andrew-ld/gameinput2xinput) et sur la bibliothèque libre [SDL](https://www.libsdl.org/).

### Pourquoi Proton ne règle-t-il pas ce problème lui-même ?
La prise en charge de GameInput dépend de la version de Wine/Proton et des fonctions demandées par le jeu. Si votre jeu et votre manette fonctionnent déjà sans cette DLL, ne l'installez pas.

<a id="securite"></a>
## Sécurité

<a id="anti-triche"></a>
### Puis-je me faire bannir d'un jeu en ligne ?
**Nous ne pouvons pas garantir l'absence de sanction.** Notre fichier ne triche pas : il ne donne aucun avantage et ne modifie pas le jeu. Mais certains systèmes anti-triche surveillent les fichiers présents dans le dossier du jeu, et peuvent considérer tout fichier inconnu comme suspect. Pour les jeux **en ligne et compétitifs** protégés par un anti-triche, abstenez-vous en cas de doute. Ne l'utilisez jamais pour contourner une protection.

### Le fichier est-il sûr ?
- Le **code source** est public et lisible dans ce dépôt ; cela ne constitue pas un audit de sécurité ni une garantie.
- `gameinput.dll` est **fabriqué automatiquement** sur les serveurs de GitHub (GitHub Actions) à partir de ce code source. `SDL3.dll` est la version officielle publiée par le projet SDL, dont l'intégrité est contrôlée au moment de la fabrication.
- Chaque version publie les **empreintes** de ses archives (`SHA256SUMS.txt`) pour vérifier qu'elles n'ont pas été modifiées.
- Notre journalisation est locale ; l'outil de synthèse hors ligne ne téléverse rien.
- Il n'est **pas signé** numériquement : un antivirus Windows peut s'en méfier. Vérifiez l'empreinte plutôt que de désactiver votre antivirus.

### Que contient le journal ? Puis-je le partager ?
Le journal contient des informations techniques : version, réglages, manettes détectées (fabricant et modèle), compteurs et erreurs. Il **ne contient pas** les boutons que vous appuyez, ni vos fichiers. Il peut toutefois contenir des détails sur votre configuration : **ne le publiez pas en entier publiquement** sans l'avoir relu. Voir [Partager votre résultat](SIGNALER_UN_RESULTAT.md).

<a id="compatibilite"></a>
## Compatibilité

### Mon jeu est-il compatible ?
Nous ne le savons pas encore pour la plupart des jeux. La lecture des manettes a été validée par le mainteneur sur **RENNSPORT** (Batocera 44, Proton) avec la RC5 (logique de 0.1.0). Le 18/12/2026, la recette 1.0.0 a également été confirmée par le mainteneur dans ce même périmètre. DreamWorks Shrek 2 Remastered a aussi été validé avec la 1.0.0 sur Batocera 44 / Proton, vibrations et reconnexion comprises. Kingdom Come: Deliverance II a été joué plusieurs heures sans problème avec la candidate 1.7.1-rc.1, vibrations et reconnexion comprises (Batocera / Proton, signalé par le mainteneur le 01/01/2027). Voir les [jeux validés et candidats](compatibility/GAMES.md). Tout le reste est à tester, et votre essai compte. Voir le [tableau des résultats](SIGNALER_UN_RESULTAT.md#resultats).

### Steam Deck ?
La méthode d'installation est la même que pour tout Linux avec Steam : [guide Steam](installer/STEAM_LINUX.md#steam-deck-et-steamos). Elle n'a pas encore été testée sur Steam Deck par l'équipe.

### Quelles manettes ?
Avec le réglage fourni, toute manette que Proton/Wine présente en **XInput** : c'est le cas des manettes Xbox, et souvent des autres (PlayStation, Switch Pro, 8BitDo…), selon votre système et le réglage Steam Input. Une manette que XInput ne voit pas peut être reconnue avec le réglage `Mode=SDL3` (voir [Réglages](REGLAGES.md)). La compatibilité réelle dépend de votre système et du jeu. Avec la 1.0.0, les **volants, pédaliers, joysticks de vol, claviers et souris** ne sont pas pris en charge. Les candidates 1.5 à 1.7 ajoutent les volants et joysticks (avec retour de force), encore à tester ; claviers et souris restent non pris en charge.

### Plusieurs manettes / multijoueur local ?
Plusieurs manettes peuvent être détectées (le mainteneur a testé avec deux). Le jeu à plusieurs **en même temps** n'a pas encore été vérifié.

### Et sous Windows ?
En général inutile, Microsoft fournit déjà GameInput. Voir [Windows](installer/WINDOWS.md).

### Mac ?
Non testé. Notre fichier est conçu pour les jeux Windows sous Wine/Proton (Linux) ou sous Windows. Il n'a jamais été essayé avec CrossOver ou d'autres solutions macOS.

<a id="utilisation"></a>
## Utilisation

### Dois-je refaire l'installation après une mise à jour du jeu ?
Parfois. Une mise à jour du jeu peut réorganiser son dossier ou remplacer des fichiers. Si la manette ne marche plus après une mise à jour, vérifiez que nos fichiers sont toujours à côté du programme du jeu, et que la ligne de lancement est toujours présente.

### Dois-je installer quelque chose d'autre (Visual C++, .NET…) ?
Le runtime ne nécessite pas d'installation système supplémentaire dans le parcours prévu. Le jeu et son runner conservent leurs propres prérequis.

### Pourquoi y a-t-il une trentaine de fichiers dans l'archive, alors qu'il n'en faut que 3 ?
Les autres sont les licences, les notes de version, le guide `INSTALL.md` (en anglais), un outil de rapport (`unified-log-report.exe`) et les résultats des tests automatiques, publiés par souci de transparence. Seuls `gameinput.dll`, `SDL3.dll` et `gameinput.ini` vont dans le dossier du jeu. À partir de la candidate 1.6, `gamecontrollerdb.txt` y va aussi.

### Puis-je utiliser la même installation pour plusieurs jeux ?
Il faut copier les 3 fichiers **dans le dossier de chaque jeu**, et ajouter la ligne de lancement **pour chaque jeu**. C'est volontaire : chaque jeu reste indépendant.

### Je ne veux plus de ce fichier.
[Désinstaller](installer/DESINSTALLER.md) explique comment restaurer les fichiers et réglages sauvegardés.

<a id="projet"></a>
## Le projet

### Pourquoi existe-t-il plusieurs versions (unifiée, XInput 1.5.0, SDL3…) ?
Le projet a commencé par une version qui ne parlait qu'XInput (GameInput2XInput). La **version unifiée** regroupe désormais XInput et SDL3 dans un seul fichier : c'est elle qu'il faut utiliser. Les autres sont conservées pour l'historique et les tests.

### Comment aider ?
En **testant et en partageant votre résultat**, même négatif : c'est la contribution la plus utile. Voir [Partager votre résultat](SIGNALER_UN_RESULTAT.md). Les développeurs trouveront de quoi commencer dans [la documentation technique](README.md#technique).
