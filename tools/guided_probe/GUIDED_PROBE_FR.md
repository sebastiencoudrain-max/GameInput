# Sonde guidée GameInput (`gameinput_guided_probe.exe`)

Outil de diagnostic **guidé par une personne** : il demande d'appuyer sur les
boutons, de bouger les sticks, de sentir les vibrations, de débrancher la
manette, et enregistre ce que l'implémentation GameInput chargée a rapporté.
Il sert à produire des **observations réelles** (surtout sur du matériel que le
développeur n'a pas) et à **comparer** cette DLL au runtime Microsoft.

> État : ce n'est **pas** une DLL et **pas** une version candidate. Il ne
> modifie aucune DLL, aucune release stable, ne se connecte à aucun réseau et
> n'injecte rien dans un jeu. Il charge la DLL dont vous donnez le chemin, dans
> son propre processus.
>
> Non vérifié à ce jour sur matériel : la compilation est contrôlée par la CI
> (`guided-probe.yml`), le cœur portable est testé sous Linux, mais le
> comportement sur manette réelle reste à constater. Les tests de latence
> humaine ne sont pas significatifs et ne sont pas comparés.

## Obtenir l'exécutable

- Artefacts de la CI : workflow **Guided probe**, artefacts `guided-probe-x64`
  et `guided-probe-x86` (contiennent l'exe, cette doc, le script de comparaison
  et `SHA256SUMS.txt`).
- Pré-release : créée uniquement sur lancement manuel du workflow avec
  `publish=true`. C'est toujours une **pré-release jamais « Latest »**, nommée
  `guided-probe-<commit>`. Les binaires ne sont pas signés : vérifiez le SHA-256.

Choisissez l'architecture **du processus qui charge la DLL** : un exe x64 ne
charge qu'une DLL x64, un exe x86 qu'une DLL x86.

## Utilisation

```text
gameinput_guided_probe.exe C:\chemin\gameinput.dll [options]
  --out journal.jsonl     fichier de sortie (défaut : guided_probe_AAAAMMJJ_HHMMSS.jsonl)
  --only inventory,inputs,hold,rumble,hotplug,callbacks
  --timeout 10            secondes par étape d'entrée (1-120)
  --no-rumble             saute les vibrations
  --selftest              contrôle interne sans manette ni DLL
```

- Branchez **une seule** manette, du type à tester (une manette = une session).
- Pendant une étape : touche `s` = passer. `Ctrl+C` = arrêt propre, vibration coupée.
- Pour vibrations : tenez la manette et répondez `o` (oui), `n` (non) ou `s`.
- Code de retour : 0 = aucun échec, 3 = au moins un échec, 1/2 = erreur de chargement ou d'arguments.

### Tester la DLL du projet

Placez-vous dans un dossier de test contenant la `gameinput.dll` du projet
(archive de release ou artefact CI), puis lancez l'exe avec son chemin complet.

### Tester le runtime Microsoft (comparaison)

1. Installez le runtime GameInput Microsoft **vous-même**, depuis la source
   officielle Microsoft, et lisez sa licence. Cet outil ne le télécharge pas et
   ne le redistribue pas.
2. Repérez la DLL installée et passez son chemin à l'exe. Sur certains systèmes
   le runtime est un service/redistribuable plutôt qu'une DLL libre : dans ce
   cas la sonde ne pourra pas le charger par chemin, et il faudra adapter
   (voir « Limites »).
3. Faites **les deux passes avec la même manette, dans le même état** (même
   mode de connexion, piles, firmware), puis comparez.

```text
python tools\guided_probe\compare_guided_logs.py reference_microsoft.jsonl candidat_projet.jsonl --md comparaison.md
```

Le script compare les **faits** (verdicts, boutons vus, codes de retour,
statut après débranchement, comportement de `UnregisterCallback`) et ignore les
temps de réaction humains. Un écart ne dit pas qui a raison ; il désigne ce
qu'il faut regarder. Sortie : 0 aucune différence, 1 différences.

## Ce que la sonde fait

| Section | Contenu | Ce qu'elle apprend |
|---|---|---|
| `inventory` | appareils annoncés, VID/PID, famille, moteurs de vibration annoncés, état, première lecture | identification correcte, appareil listé mais sans données |
| `inputs` | chaque bouton, croix, sticks (4 directions chacun), gâchettes à fond et à moitié | mapping, inversions d'axes, plage de valeurs |
| `hold` | maintien de A 3 s, lecture à ~2 ms | stabilité, numéro de séquence et horodatage monotones, lecture temporelle |
| `rumble` | chaque moteur annoncé à 30 % 1,5 s, puis vibration constante réglée **une seule fois** 3 s | moteurs réellement ressentis ; durée réelle d'une commande non renouvelée (cas `PulseMs`) |
| `hotplug` | débranchement puis rebranchement | délai de détection, code de retour des lectures, statut, même objet appareil |
| `callbacks` | callback d'appareil bloqué 3 s, puis `UnregisterCallback` avec délai 0 et 5 s | durée de la désinscription, thread du callback, callback terminé ou non au retour |

La section `callbacks` ne nécessite pas d'action humaine. Elle est **informative** :
ses résultats sont des mesures à comparer au runtime Microsoft, pas un verdict.

## Journal

Un fichier JSONL, un objet par ligne : un enregistrement `session`, des
`result` / `note`, et un `summary` final. Données consignées : nom de fichier
de la DLL (sans dossier), SHA-256 et taille, nombre de bits du processus,
version Windows (numéros), indicateur Wine, date UTC, VID/PID, famille, valeurs
des entrées et durées. **Non consignés** : nom d'utilisateur, nom de machine,
chemins complets, identifiants d'appareil, numéros de série. **Relisez quand
même le fichier avant de le partager** : il est en clair.

## Limites connues

- Le temps de réaction mesuré est humain, donc non comparé.
- Un résultat « ok » à la vibration repose sur votre ressenti.
- Le runtime Microsoft n'est pas toujours chargeable comme une simple DLL par
  chemin ; la comparaison suppose que c'est possible sur votre système.
- Le journal est écrit au fil de l'eau : une interruption brutale laisse un fichier sans `summary`.
- Si `UnregisterCallback` ne se termine pas proprement, la DLL n'est pas déchargée
  et le processus se termine sans libérer ce contexte (volontaire, pour ne pas
  laisser un callback en cours accéder à de la mémoire libérée).
- Seule l'ABI GameInput v0 du projet (`gameinput.h`) est utilisée.

## Tests de l'outil lui-même

- `tests/tools/guided_probe/guided_probe_core_tests.cpp` : SHA-256 (vecteurs FIPS), JSONL, lecture des réponses. Sous g++ avec ASan/UBSan.
- `tests/tools/guided_probe/test_compare_guided_logs.py` : script de comparaison.
- CI : compilation MSVC x86/x64, `--help` et `--selftest`.

Le comportement avec une vraie manette n'est testé par aucune CI : c'est précisément
l'objet de cet outil.
