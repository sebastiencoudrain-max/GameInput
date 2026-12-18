# Partager votre résultat

<!-- PROPOSITION — décision de Sébastien requise : les Issues GitHub sont actuellement
désactivées sur le dépôt (has_issues=false). Cette page suppose qu'elles seront activées
(formulaire .github/ISSUE_TEMPLATE/compatibility-report.yml déjà présent), ou que les
Discussions seront ouvertes. Adapter le lien « Envoyer mon résultat » selon le choix. -->

**Que ça marche ou non, votre essai nous intéresse.** L'équipe ne possède pas tous les systèmes, tous les jeux ni toutes les manettes. Chaque retour élargit la liste des configurations connues, et un **échec bien décrit est aussi utile qu'une réussite**.

Pas besoin d'être développeur : il suffit de répondre à quelques questions.

## Comment faire

1. Il faut un **compte GitHub** (gratuit) : [créer un compte](https://github.com/signup).
2. Ouvrez le formulaire : **[✉️ Envoyer mon résultat](https://github.com/sebastiencoudrain-max/GameInput/issues/new?template=compatibility-report.yml)**.
3. Répondez aux questions, puis cliquez sur **Submit new issue**. Vous pouvez écrire en **français** ou en anglais.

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

Puis, pour chaque point, indiquez **✅ ça marche**, **🟡 en partie**, **❌ ne marche pas** ou **— pas testé** :

- le jeu démarre ;
- la manette est détectée ;
- boutons, sticks et gâchettes **en pleine partie** (pas seulement dans les menus) ;
- les vibrations, et leur arrêt ;
- débrancher puis rebrancher la manette ;
- plusieurs manettes (si vous avez essayé) ;
- quitter puis relancer le jeu.

« Pas testé » n'est pas un échec : ne testez que ce que vous voulez.

## Ce qu'il ne faut PAS publier

Les rapports sont **publics**. N'y mettez pas :

- le fichier journal **en entier** (copiez seulement les quelques lignes demandées dans [Dépannage](DEPANNAGE.md#chargee-sans-manette)) ;
- votre nom d'utilisateur, des chemins de dossiers personnels (`/home/votre-nom/…`), des numéros de série, des identifiants ;
- des fichiers du jeu.

Si un développeur a besoin du journal complet, il vous proposera un moyen privé de le transmettre.

<details>
<summary>Pour les testeurs à l'aise : le résumé automatique (facultatif, Windows ou Wine)</summary>

L'archive contient `unified-log-report.exe`, un outil **hors ligne** qui fabrique, à partir d'un journal, un résumé limité à des champs techniques sans données personnelles. Il peut être joint au rapport **après relecture**. Mode d'emploi : section « Collect diagnostics » du fichier `INSTALL.md` de l'archive.

</details>

Vous pensez avoir trouvé un **problème de sécurité** ? Ne le publiez pas : suivez la [procédure de signalement privé](https://github.com/sebastiencoudrain-max/GameInput/blob/main/SECURITY.md).

<a id="resultats"></a>
## Résultats déjà connus

| Jeu | Système / runner | Manettes | Entrées | Vibrations | Reconnexion | Version | Source |
|---|---|---|---|---|---|---|---|
| RENNSPORT | Batocera 44 / Proton | 1 puis 2 manettes | ✅ | ✅ | ✅ | 0.1.0-rc.5 (logique identique à 0.1.0) | Mainteneur |

Aucun retour communautaire relu pour le moment : **le vôtre pourrait être le premier.**

Les résultats sont ajoutés ici après relecture, avec un lien vers le rapport d'origine. Un résultat ne vaut que pour la configuration décrite : il ne garantit rien pour les autres jeux ou systèmes.

Merci pour votre aide ! 🙏
