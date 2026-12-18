# Utiliser GameInput unifié sous Windows

## D'abord : en avez-vous besoin ?

**Probablement pas.** Sous Windows, Microsoft fournit déjà GameInput, et les jeux s'en servent directement. Notre projet est surtout utile **sous Linux** (voir [Comment ça marche ?](../COMMENT_CA_MARCHE.md)).

Utiliser notre fichier sous Windows peut avoir du sens si :

- vous voulez **comparer** le comportement de notre fichier à celui de Microsoft, sur le même jeu et la même manette (c'est très utile au projet) ;
- vous avez un problème de manette **précis** avec un jeu GameInput, et vous voulez essayer une autre approche (XInput ou SDL3).

> ⚠️ **État des tests :** sous Windows, la version 1.0.0 n'a **pas encore** été testée sur du vrai matériel. Votre retour est le bienvenu : [Partager votre résultat](../SIGNALER_UN_RESULTAT.md).

## Installer

1. Suivez [Préparer l'installation](PREPARER.md) : choisir x64/x86, télécharger, décompresser, trouver le dossier du vrai `.exe`, sauvegarder un éventuel `gameinput.dll` existant.
2. Copiez `gameinput.dll`, `SDL3.dll` et `gameinput.ini` **à côté du `.exe` du jeu**.
3. C'est tout. Sous Windows, **il n'y a ni ligne à ajouter ni variable** (`WINEDLLOVERRIDES` ne concerne que Linux).

**Ne copiez jamais ces fichiers dans `C:\Windows\System32` ou `SysWOW64`** : vous remplaceriez GameInput pour tout l'ordinateur. Notre fichier doit rester propre à un seul jeu.

**Aucun logiciel supplémentaire n'est nécessaire** (pas de « Visual C++ Redistributable » à installer pour notre fichier).

<a id="verifier"></a>
## Vérifier

Lancez le jeu, testez la manette, quittez. Si un fichier **`gameinput-unified-….log`** est apparu dans le dossier du jeu, le jeu a chargé notre fichier. Dans ce journal, la ligne `runtime_info` doit indiquer `wine=0`.

Si le jeu **ne démarre plus**, vérifiez d'abord la version 64/32 bits : sous Windows, un fichier de la mauvaise version peut empêcher le jeu de démarrer. Retirez nos fichiers pour revenir à la normale.

**Aucun fichier `.log` ?** Il est possible que le jeu aille chercher GameInput directement dans Windows et **ignore** un fichier posé dans son dossier. Dans ce cas, notre fichier n'est simplement pas utilisé : supprimez les 3 fichiers, le jeu continue de fonctionner avec la version de Microsoft. Il n'existe pas de solution sûre pour forcer le contraire, et nous la déconseillons.

## Antivirus et Windows Defender

Notre fichier n'est pas signé numériquement (cela coûte cher pour un projet bénévole). Un antivirus peut donc s'en méfier. Pour être sûr que votre fichier est bien l'original, vérifiez son empreinte (voir la partie « Vérifier que le téléchargement est intact » dans [Préparer](PREPARER.md#telecharger)). Ne désactivez pas votre antivirus pour l'installer.

## Revenir en arrière

Supprimez les 3 fichiers du dossier du jeu, et remettez votre éventuel ancien `gameinput.dll`. Voir [Désinstaller](DESINSTALLER.md).
