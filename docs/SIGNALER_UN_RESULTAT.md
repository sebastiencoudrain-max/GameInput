# Partager votre résultat

🇬🇧 [English version](en/SHARE_YOUR_RESULT.md)

**Que ça marche ou non, votre essai nous intéresse.** L'équipe ne possède pas tous les systèmes, tous les jeux ni toutes les manettes. Chaque retour élargit la liste des configurations connues, et un **échec bien décrit est aussi utile qu'une réussite**.

Pas besoin d'être développeur : il suffit de répondre à quelques questions.

## Comment faire

1. Il faut un **compte GitHub** (gratuit) : [créer un compte](https://github.com/signup).
2. Ouvrez le formulaire : **[✉️ Envoyer mon résultat](https://github.com/sebastiencoudrain-max/GameInput/issues/new?template=compatibility-report.yml)**, répondez aux questions, puis cliquez sur **Create** (*Submit new issue*). Vous pouvez écrire en **français** ou en anglais.
3. Besoin d'aide ou simple question ? Utilisez les [Discussions](https://github.com/sebastiencoudrain-max/GameInput/discussions) du projet.

Alternative pour les contributeurs habitués à GitHub : copiez le [modèle de retour Markdown](compatibility/COMMUNITY_REPORT_TEMPLATE.md) dans `docs/compatibility/reports/<nom-court>.md` d'un fork, complétez-le puis proposez une pull request. Ne modifiez pas directement le registre relu.

## Les informations utiles

Préparez si possible ces informations (« je ne sais pas » est une réponse acceptée) :

| Question | Où la trouver |
|---|---|
| **Jeu** et sa version | Écran titre ou menu du jeu, page Steam |
| **Version de notre fichier** | Nom de l'archive téléchargée (ex. `gameinput-unified-1.0.0-x64.zip`), ou la ligne `GameInput unified … requested=` du journal. Attention : le journal de la 0.1.0 affiche par erreur « 0.1.0-rc.5 » ; indiquez alors le nom de l'archive. |
| **x64 ou x86** | Celle que vous avez prise |
| **Système** et sa version | Ex. « SteamOS 3.7 (Steam Deck OLED) », « Bazzite 43 », « Linux Mint 22.1 », « Batocera 44 » |
| **Proton / Wine** et sa version | Steam : Propriétés du jeu → Compatibilité |
| **Manette(s)** | Modèle, **USB ou Bluetooth**, combien |
| **Steam Input** | Activé, désactivé, ou par défaut (Propriétés du jeu → Manette) |
| **Réglages modifiés** | Avez-vous changé `gameinput.ini` ou ajouté autre chose aux options de lancement ? |
| **Sans notre fichier** | La manette marchait-elle sans ? (Normalement non, sinon le fichier n'était pas utile.) |
| **Le fichier journal est-il apparu ?** | Oui / non (voir [Dépannage](DEPANNAGE.md#dll-chargee)) |

Puis, pour chaque point, indiquez **✅ ça marche**, **🟡 en partie**, **❌ ne marche pas**, **— pas testé** ou **N/A** (par exemple une manette sans moteur) :

- le jeu démarre ;
- la manette est détectée ;
- boutons, sticks et gâchettes **en pleine partie** (pas seulement dans les menus) ;
- les vibrations, et leur arrêt (N/A pour une manette sans moteur) ;
- débrancher puis rebrancher la manette ;
- plusieurs manettes (si vous avez essayé) ;
- quitter puis relancer le jeu.

« Pas testé » n'est pas un échec : ne testez que ce que vous voulez.

## Ce qu'il ne faut PAS publier

Les rapports sont **publics**. N'y mettez pas :

- les journaux **bruts**, même en pièce jointe ; privilégiez une synthèse filtrée, relue et anonymisée ;
- votre nom d'utilisateur, des chemins de dossiers personnels (`/home/votre-nom/…`), des numéros de série, des identifiants ;
- des fichiers du jeu.

Si une trace complète est nécessaire, convenez d'un canal privé autorisé avec le mainteneur avant de la transmettre.

<details>
<summary>Pour les testeurs à l'aise : le résumé automatique (facultatif, Windows ou Wine)</summary>

L'archive contient `unified-log-report.exe`, un outil **hors ligne** qui fabrique, à partir d'un journal, un résumé limité à des champs techniques autorisés. Il peut être joint au rapport **après relecture**. Exemple depuis le répertoire de l'outil :

```powershell
.\unified-log-report.exe "gameinput-unified-1234-56789.log" testimony batocera > compatibility-report.txt
```

Choisissez le niveau de preuve approprié (`testimony`, `fixture`, `reproduction`) et la distribution exacte si connue. Ce résumé ne déduit pas le résultat du jeu. [Mode d'emploi détaillé](../unified/INSTALL.md#collect-diagnostics--collecter-les-journaux).

</details>

Vous pensez avoir trouvé un **problème de sécurité** ? Ne le publiez pas : consultez les [consignes de sécurité et de signalement](https://github.com/sebastiencoudrain-max/GameInput/blob/main/SECURITY.md).

<a id="resultats"></a>
## Résultats déjà connus

| Jeu | Système / runner | Manettes | Entrées | Vibrations | Reconnexion | Version | Source |
|---|---|---|---|---|---|---|---|
| RENNSPORT | Batocera 44 / Proton | Détail non fourni | Recette globale OK | Non détaillé | Non détaillé | 1.0.0 | Mainteneur (18/12/2026) |
| DreamWorks Shrek 2 Remastered | Batocera 44 / Proton | Détail non fourni | ✅ | ✅ | ✅ | 1.0.0 | Mainteneur (18/12/2026) |
| DreamWorks Shrek 2 Remastered | Batocera 44 / Proton | Xbox 360 (045e:028e) | ✅ | ✅ | Non détaillé | 1.4.0-rc.1 | Mainteneur (18/12/2026) |
| Kingdom Come: Deliverance II | Batocera / Proton | Détail non fourni | ✅ Plusieurs heures de jeu | Non détaillé | Non détaillé | 1.7.1-rc.1 | Mainteneur (01/01/2027) |
| RENNSPORT | Batocera 44 / Proton | 1 puis 2 manettes (dont GP2040-CE sans moteur) | ✅ | ✅ sur manette motorisée | ✅ | 0.1.0-rc.5 (logique identique à 0.1.0) | Mainteneur |

RENNSPORT est un jeu à un joueur : la détection de plusieurs manettes ne valide pas le multijoueur simultané. La recette 1.0.0 du mainteneur est positive dans ce périmètre, sans détail par fonction pour cette session. [Liste des jeux et candidats](compatibility/GAMES.md). Consultez le [registre des plateformes à tester et des résultats relus](compatibility/COMMUNITY_COMPATIBILITY.md).

Aucun retour communautaire relu pour le moment : **le vôtre pourrait être le premier.**

Les résultats communautaires sont ajoutés au registre après relecture, avec un lien vers le rapport d'origine. Un résultat ne vaut que pour la configuration décrite : il ne garantit rien pour les autres jeux ou systèmes.

Merci pour votre aide ! 🙏
