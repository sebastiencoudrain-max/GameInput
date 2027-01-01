# Recette physique courante — GameInput unifié 1.8.0-rc.1 (FR)

> Candidate, au-dessus de la stable recommandée 1.7.1. Nouveautés par rapport à la 1.0.0 : `CreateDispatcher` (1.1, section J), enregistrements de rappels acceptés (1.2, section K), politique de focus (1.3, section L, optionnelle depuis la 1.4), `GameInputInitialize` / API v2 (1.4, section M), bouton Guide, batterie, gyroscope, volants, sticks et retour de force (1.5, section N), fichier de correspondances SDL3 avec journal des appareils SDL (1.6, section O), inscription des manettes HID avec choix du pilote (1.7, section P), et indice Hybride dans le journal (1.7.1, section P). 1.7.2 : arrêts confirmés du retour de force et inventaires Hybrid mixtes (section Q). 1.8 : clavier et souris, désactivés par défaut (section R). Rejouer la non-régression 1.0 puis les sections J à R.

Document de recette vivant. Les recettes RC1–RC3 d’origine restent dans le dépôt pour traçabilité ; suivre ce fichier pour les essais de compatibilité de la version courante.

La stable 0.1.0 reste la référence historique acceptée dans RENNSPORT sous Batocera 44/Proton. Le 18/12/2026, le mainteneur a confirmé le succès global de la recette 1.0.0 dans la même combinaison jeu/système/runner ; les détails par sous-test et la version exacte du runner ne sont pas fournis. Pour les nouvelles configurations, tester indépendamment ; vérifier en particulier les reconnexions, l’historique, la présence du bon numéro de version et la conservation des journaux des sessions précédentes. Les essais suivants forment une recette progressive, non une certification des systèmes non testés. Conserver RC5, RC4 et la DLL XInput indépendante séparément, sauvegarder les réglages du jeu, fermer RENNSPORT entre essais. Copier gameinput.dll, SDL3.dll, gameinput.ini et gamecontrollerdb.txt (architecture de l'EXE). Sous Steam/Proton, utiliser exactement `WINEDLLOVERRIDES="gameinput=n,b" %command%` ; sous Batocera/UMU configurer l’environnement du runner. Voir [le guide d’installation](INSTALL.md). Garder Bluetooth Priority dans son état habituel ; noter son état dans le compte-rendu. Pas de modification du service.

Renseigner : commit/artefact, architecture du véritable EXE, version de Batocera/Proton, modèles des manettes, USB/BT, état de Bluetooth Priority, jeu, priorité et INI exact. Conserver les logs par essai et distinguer un test non effectué d’un échec.

## A — non-régression (obligatoire)

Mode=Hybrid, Correlation=Off, PairedOwner=Primary, ManualOwnership=false. D'abord Priority=XInput,SDL3 puis SDL3,XInput. Vérifier 3 visibles pour les 3 physiques, commandes, axes, vibrations, pas de sortie vers une autre manette, cycles démarrage/arrêt. Éteindre/reconnecter une manette à la fois et vérifier les événements. Refaire en Mode=XInput et Mode=SDL3 si nécessaire. Si échec, reprendre l’archive stable 1.0.0 (recommandée).

**Résultat réel :** ☐ OK ☐ KO ☐ Non testé — notes :

## B — observation (configuration fournie)

[Backend] Mode=Hybrid ; choisir chaque priorité en relançant.
[Hybrid] Correlation=Observe ; PairedOwner=Primary ; ManualOwnership=false.
Sur **une seule** manette à la fois, appuyer distinctement sur A, B, X, Y, relâcher entre chaque pression ; attendre environ une demi-seconde entre les actions. Tester aussi des axes/gâchettes dans les deux sens. Répéter séparément pour les autres manettes, jamais simultanément pendant la calibration. Vérifier dans le log correlation pair: matches>=4, distinct>=3, confirmed=1 pour des couples plausibles, aucun changement de routes (adaptive=0). Deux manettes manipulées de façon identique ou un rapport incomplet doivent rester prudents. Vérifier les correspondances après déconnexion/reconnexion : anciennes générations ne doivent jamais être réutilisées. Envoyer les logs, même sans confirmed.

**Résultat réel :** ☐ OK ☐ KO ☐ Non testé — notes :

## C — routage adaptatif (expérimental, seulement après A et B)

Sauvegarder le journal et redémarrer, Mode=Hybrid, Correlation=Adaptive, PairedOwner=Secondary, ManualOwnership=false. Refaire les actions distinctives sur **une** manette puis relâcher complètement. Après confirmation provisoire et temporisation neutre, vérifier adaptive=1, départ de l'ancien périphérique et arrivée d'une nouvelle génération, nombre visible inchangé. Tester commandes/vibrations de la manette transférée puis d'une non transférée. Déconnecter la manette transférée ou modifier la topologie : retour conservateur, aucune ancienne génération réutilisée. Si des boutons ou vibrations ne fonctionnent plus, fermer le jeu et restaurer Correlation=Observe / PairedOwner=Primary (ou beta.4). Ne pas activer Adaptive en usage courant avant recette complète. Capabilities (alternative) ne transfère que si des canaux moteurs supplémentaires sont disponibles.

**Attendues :** erreurs distinctes de no_reading à zéro sur essai normal, pas de manettes dupliquées, pas de vibration diffusée, aucun changement de propriétaire en mode Observe. Tester explicitement les deux priorités et les périphériques USB/BT. En cas d'échec, fournir le fichier gameinput-unified-PID-STARTTICK.log et la configuration exacte, transport/état du service, action effectuée. RENNSPORT valide un périmètre monojoueur, pas le multijoueur simultané.

**Résultat réel :** ☐ OK ☐ KO ☐ Non testé — notes :

## D — polling, erreurs partielles et vibrations

- En mode XInput puis Hybrid/XInput primary, tester un lancement sans manette, l'arrivée d'une manette USB puis BT, le retrait et la reconnexion. La découverte peut prendre jusqu'au prochain probe de 100 ms (+ temps d'appel). Vérifier que les manettes déjà actives restent réactives.
- Répéter avec 1, 2 et 3 manettes. Vérifier la réaction aux erreurs réelles éventuelles, aucun doublon ni bouton maintenu à tort. Les erreurs transitoires injectées et les barrières de changement de propriétaire sont couvertes en CI, pas nécessairement reproductibles physiquement.
- Tester d'abord PulseMs=250 (défaut). Si une vibration paraît coupée trop tôt, essayer 500 puis 1000 dans [Rumble], en redémarrant. Vérifier arrêt, déconnexion/reconnexion et absence de vibration persistante. Aucun réarmement automatique.
- Les logs comprennent partial_frames : comparer avec la RC1 à matériel/configuration identiques. Ne pas promouvoir sans résultat réel.

**Résultat réel :** ☐ OK ☐ KO ☐ Non testé — notes :

## E — non-régression des callbacks (RC3)

En configuration habituelle, lancer puis fermer le jeu plusieurs fois, tester la déconnexion/reconnexion USB et BT ainsi que les changements de topologie avec les deux priorités. Vérifier absence de blocage en jeu, à l'énumération ou à la fermeture, sans dégrader commandes et vibrations. Ne pas modifier Bluetooth Priority. Si blocage, noter phase exacte et conserver le journal ; restaurer RC2. La simulation CI vérifie séparément les contrats de désinscription v0/v1, les délais de plus d'une seconde, Stop suivi d'Unregister, le rejet réentrant et la fermeture du scope. Elle ne constitue pas une preuve de compatibilité physique. La RC3 ne change pas les modes de routage. Dans une sonde dédiée (pas une action à reproduire dans RENNSPORT), tester la désinscription v1 depuis un autre thread pendant un callback volontairement lent ; elle reste en attente jusqu’à la fin du callback, avec avertissement à partir de 5 s. Pour v0, vérifier le timeout demandé. Ne jamais provoquer un blocage délibéré dans le jeu.

**Résultat réel :** ☐ OK ☐ KO ☐ Non testé — notes :

## F — fraîcheur temporelle et arrêt des vibrations (RC3, complément)

- Tester un bouton maintenu plus de 500 ms **pendant** le retrait puis la reconnexion d’une autre manette : les entrées actuelles restent valides pour la manette lue, aucune réutilisation de l’ancienne génération de la manette reconnectée. La sonde SDK v0 automatisée vérifie aussi la lecture temporelle après une erreur partielle injectée et l'accès à une lecture historique réelle antérieure à l'erreur.
- Tester les vibrations avec les deux priorités Hybrid et en XInput exclusif. Relâcher/arrêter l'effet, déconnecter et reconnecter ; vérifier absence de vibration persistante et d'effet sur une autre manette. Les suites portables injectent un échec d'arrêt explicite avant échéance, un échec de démarrage, une nouvelle commande dans la même frame et les retries ; elles ne reproduisent pas un blocage du pilote ou la terminaison brutale du processus. Le PulseMs par défaut reste 250.
- Un slot durablement indisponible reste une incertitude, non un retrait physique attesté. Documenter les anomalies réelles avec le log et les étapes ; ne pas forcer une réaffectation automatique des routes. `observation unavailable` apparaît après 2 s d’absence de lecture publiée par génération ; `observation recovered` au retour d’une lecture. Ce diagnostic ne prouve pas une déconnexion physique et ne change aucun statut ni événement.

**Résultat réel :** ☐ OK ☐ KO ☐ Non testé — notes :

## G — diagnostic XInput et Release (complément de revue RC3)

- Sous XInput puis Hybrid, garder le journal activé ; reproduire une anomalie USB/BT et consulter `xinput result` (code numérique natif, slot logique, nombre de sondes, plage monotone et longest_run/longest_span_ms). Conserver le journal dès la reproduction : le plafond de 64 Mio peut masquer les derniers rapports. Les codes 0 et 1167 sont distincts, les autres restent des erreurs incertaines. Aucun seuil ne transforme une erreur en déconnexion. Les sondes intermittentes ne prouvent pas une panne continue.
- Si `hybrid stop barrier pending` apparaît après 2 s observées, vérifier que les nouveaux démarrages de moteur restent refusés jusqu'à récupération ; noter `hybrid stop barrier recovered` et les conditions réelles. Ne pas forcer de vibration en défaut.
- La sonde Windows synthétique enregistre une énumération asynchrone, bloque volontairement son premier callback, libère la dernière référence COM d'un scope indépendant depuis un autre thread, attend un retour non bloquant, puis libère le callback avec contexte encore valide. Le test exige une seule invocation et la trace de Release en vol. Comparaison avec la DLL Microsoft native : non réalisée.
- Held n’était pas exposé dans la RC3 ; voir la recette expérimentale H pour RC4.

**Résultat réel :** ☐ OK ☐ KO ☐ Non testé — notes :

## H — RC4, protection SDL et Held expérimental

- Rejouer A–G avec `Rumble.Mode=Pulse` en XInput, SDL3 et Hybrid dans les deux priorités. Vérifier `rumble requested=pulse effective=pulse`. Aucune régression des vibrations, du hotplug et des callbacks.
- SDL3/Hybrid : relancer avec `SDL_JOYSTICK_GAMEINPUT=1 SDL_JOYSTICK_GAMEINPUT_RAW=1` dans les options de lancement. Vérifier `SDL GameInput hints guarded gameinput=0 raw=0`, pas d’appel récursif ni de perte de manette. Ne pas modifier le SDL d’un jeu déjà initialisé ; ShareSDL reste expérimental.
- Vérifier les surcharges explicites `GAMEINPUT_BACKEND=XInput GAMEINPUT_LOGGING=1` et retrouver la trace de configuration effective. Ne pas activer Held par variable d’environnement.
- **Uniquement en XInput exclusif**, tester avec une manette, puis deux, `[Rumble] Mode=Held, PulseMs=250, HoldLivenessMs=300, HoldCapMs=30000` (une clé par ligne). Vérifier que l’effet se prolonge sur une lecture actuelle du bon bail, s’arrête si les lectures cessent, et ne redémarre pas après expiration même si le jeu envoie des valeurs non nulles. Arrêt nul explicite puis nouvelle commande autorisée. Avec une seconde manette, vérifier qu’elle ne prolonge pas l’effet de la première. Comparaison Pulse 250/1000 avec le même jeu. Déconnexion/reconnexion et fermeture normale : vérifier absence d’effet sur la nouvelle génération, arrêt des moteurs. Ne pas tester volontairement un moteur bloqué ou une fermeture brutale ; aucune garantie physique dans ces cas.
- Si le jeu reste verrouillé après une expiration faute de commande nulle, restaurer Pulse : c’est la politique de sécurité volontaire de cette expérience. SDL3/Hybrid doivent journaliser `requested=held effective=pulse` si Held est demandé. Aucun renouvellement SDL expérimental dans cette candidate.

**Résultat réel :** ☐ OK ☐ KO ☐ Non testé — notes :

## I — compatibilité GameInput v1 sous Wine/Proton (cas externe, non testé)

Piste prioritaire distincte de RENNSPORT : [Proton #10366, DreamWorks Shrek 2 Remastered](https://github.com/ValveSoftware/Proton/issues/10366). Le rapporteur attribue le plantage au démarrage à un import de `GameInputCreate` par ordinal 1 et à une interface GameInput v1 manquante dans son environnement. Ce diagnostic et le contournement du rapporteur ne démontrent pas la compatibilité de notre DLL. Les fichiers `EXPORTS.txt` des deux distributions RC4 vérifiées montrent `GameInputCreate` à l'ordinal 1 ; la CI vérifie aussi la QueryInterface v1 et les lectures/callbacks sur transport synthétique.

- Si ce jeu est disponible légalement, ou sur un autre titre exigeant explicitement v1, relever version du jeu, architecture de l'EXE, runner et version, mode Steam Input, manette et transport. Conserver un préfixe et les fichiers du jeu sauvegardés. Comparer à configuration identique le lancement sans DLL de remplacement puis avec la version courante et l'override local `WINEDLLOVERRIDES="gameinput=n,b"` (sur Steam, ajouter `%command%` ; sous Batocera, adapter au lanceur). Commencer avec XInput exclusif, Pulse et une seule manette ; ne pas installer dans un dossier système.
- Vérifier lancement, menu et commandes, axes/gâchettes, vibration/arrêt, hotplug et fermeture normale. Relever les erreurs du jeu et du runtime, et le comportement de la version de référence. Aucun résultat de jeu n'est supposé.
- Pour démontrer le contrat ABI, prévoir une **sonde distincte v1** compilée contre les en-têtes SDK v1 épinglés, en séparant les retours du chargement, de la factory nom/ordinal (même adresse attendue), de `QueryInterface(IGameInput v1)`, du callback d'arrivée, de `GetDeviceInfo`, de la première `GetCurrentReading` et de `GetGamepadState`, puis une commande de vibration bornée et un arrêt zéro. Distinguer une lecture absente sans manette d'une erreur de factory/QI. Comparer Windows et le même runner Proton sur la DLL exacte ; le test CI `tests/unified/facade_probe_v1.cpp` couvre déjà une partie du contrat sur fixture.
- La sonde guidée actuelle utilise l'en-tête GameInput v0 local : son résultat est utile pour la comparaison de périphériques mais ne suffit pas à valider v1. Ne pas annoncer la compatibilité du jeu sur sa seule réussite. Conserver les traces réelles dans le journal privé.

**Résultat réel :** ☐ OK ☐ KO ☒ Non testé — notes : sonde v1 physique à préparer.

## Sections à rejouer selon la candidate

| Version | Changements associés | Sections |
|---|---|---|
| RC1 | Corrélation, routage conservateur/adaptatif | A–C |
| RC2 | Lectures partielles, polling, impulsions | A–D |
| RC3 | Annulation callbacks, fraîcheur temporelle, arrêt moteur prioritaire et diagnostics | A–G |
| RC4 | Hints SDL, environnement, Held XInput opt-in | A–H ; I pour un jeu exigeant v1 |
| 1.0.0 | Diagnostics avancés | A–I, RC5, 1.0 |
| 1.1.0-rc.1 à 1.8.0-rc.1 | Voir l'en-tête | 1.0 puis J–R |

Pour la candidate courante, suivre la non-régression 1.0 puis les sections J à P. Un succès des simulations CI n’est pas une recette physique. Ne pas promouvoir sans décision explicite.

## RC5 — session longue et historique multi-manettes

- Conserver `[Logging] Enabled=true` ; noter la priorité, la durée de session et les phases. Les journaux incluent PID et tick de création, avec plafond de 64 Mio et marqueur explicite de saturation. Aucun envoi automatique.
- Commencer avec deux manettes, laisser A au repos, jouer avec B assez longtemps pour saturer le journal, réutiliser A sans déconnexion si possible puis répéter après retrait/réveil ; vérifier commandes et vibrations du matériel motorisé. Faire une session longue en configuration habituelle, sans activer Adaptive ou Held par inadvertance.
- Examiner `history_device` (sequence, latest_in_ring, readable, age_ms), `adjacent direction=next` (quiet_current_end), previous/global/other et vraies erreurs, `api_reads` (v0 core incluant v1, v1 entry séparé), et heartbeat. Les compteurs cumulatifs ne sont pas un taux de perte de commandes.
- Noter les anomalies ressenties et la fermeture ; l'absence de rapport final peut correspondre à un arrêt sans appel explicite de shutdown. Ne pas modifier le service Bluetooth Priority pour cet essai.


## 1.0 — session prolongée et validation des diagnostics

- Démarrer avec le mode conservateur fourni. Vérifier `runtime_info`, le numéro de version de la DLL testée (1.8.0-rc.1 pour cette candidate), l'architecture et `backend selected`.
- Si besoin utiliser `[Logging] MaxFileMiB=256`, `HeartbeatMs=1000` ; conserver tous les fichiers, confirmer que deux lancements produisent deux journaux sans écrasement.
- Sur une session longue : activité simultanée, inactivité/réveil GP2040-CE, manette motorisée et tests de reconnexion. Relever les erreurs et anomalies observées, sans assimiler absence de moteur à une panne.
- Vérifier le rapport local `unified-log-report.exe` et transmettre les journaux bruts uniquement dans le canal privé. Un jeu peut quitter sans `final=1`. Les métriques polling/rumble ne prouvent pas la perception physique.


## J — 1.1.0-rc.1 : dispatcher (CreateDispatcher)

- **Non-régression d'abord** : RENNSPORT / Batocera 44 / Proton, configuration habituelle, commandes, vibrations, reconnexion, fermeture. RENNSPORT ne crée probablement pas de dispatcher : vérifier qu'aucune ligne `dispatcher` n'apparaît, ou noter laquelle.
- **Jeu demandant un dispatcher** (piste : Baldur's Gate 3, version Microsoft Store, d'après le [rapport tiers](https://github.com/domsvoboda/nexus-launcher/issues/540) ; non testé avec notre DLL). Relever la plateforme d'achat, la version du jeu, le runner exact. Vérifier dans le journal `dispatcher created api=v0` (ou v1) puis la ligne `dispatcher … dispatch_calls=… wait_handles=…` : elle prouve que le jeu a obtenu et utilise le dispatcher. Tester menu, commandes en jeu, reconnexion et fermeture.
- **Limites connues** : les rappels restent sur le thread propriétaire (pas sur le thread qui appelle `Dispatch`). Un gel, un plantage après la création du dispatcher ou des rappels manquants doivent être rapportés avec le journal (gardé privé). Le rapport tiers cite d'autres blocages sans rapport avec GameInput (Crashpad, sauvegardes XGameRuntime) : les distinguer d'un échec de notre DLL.

**Résultat réel :** ☐ OK ☐ KO ☐ Non testé — notes :


## K — 1.2.0-rc.1 : enregistrements de rappels acceptés

- **Non-régression** : RENNSPORT / Batocera 44 / Proton, configuration habituelle ; commandes, vibrations, reconnexion, fermeture. Vérifier qu'aucune réactivité ne change (seuil 0 = comportement 1.1 inchangé).
- **Journal** : chercher `reading callback registered … analog_threshold=` (un jeu demande-t-il un seuil ?), `device callback registered … gamepad=0` (enregistrement pour clavier, souris ou contrôleur générique), `guide button callback registered token=… filter=…` / `system button callback registered token=… filter=…`, et les lignes `api_gap` correspondantes. Leur présence prouve qu'un jeu utilise ces voies ; les rapporter (journal privé).
- **Jeu qui échouait** : si un jeu ne détectait pas la manette en 1.0/1.1 et que le journal montrait `api_gap name=v0_reading_callback_threshold`, `v0_device_callback_non_gamepad` ou `v0_guide_button_callback`, le retester en 1.2 à configuration identique.
- **Limites (1.2)** : le bouton Guide/Xbox, les boutons système et les volants n'étaient pas transmis ; ils le sont depuis la 1.5 (section N). Clavier et souris : section R (1.8, optionnels).

**Résultat réel :** ☐ OK ☐ KO ☐ Non testé — notes :

## L — 1.3.0-rc.1 : politique de focus (SetFocusPolicy)

- **Non-régression** : RENNSPORT / Batocera 44 / Proton, configuration habituelle, sans changer de fenêtre ; commandes, vibrations, reconnexion, fermeture. Si le journal ne contient aucune ligne `focus policy requested`, le jeu ne demande pas de politique : rien ne change par rapport à la 1.2.
- **Alt-tab (jeu qui demande une politique, par ex. Shrek 2 Remastered)** : en jeu, manette en main, passer sur une autre fenêtre (Alt+Tab, bureau, overlay d'un autre programme). Attendu : le jeu ne réagit plus à la manette, une vibration en cours s'arrête ; au retour, la manette répond immédiatement. Journal : `focus background policy=… neutral_input=1` puis `focus foreground …`.
- **Pas de faux arrière-plan** : jeu au premier plan pendant toute la session (plein écran, gamescope, Batocera) : aucune ligne `focus background`, et dans le bilan final `background_transitions=0`. Une manette qui ne répond pas alors que le jeu est visible est un **KO** : noter le contexte, puis vérifier que `[Input] FocusPolicy=Ignore` rétablit la manette.
- **Overlay Steam** (Maj+Tab) : noter si une ligne `focus background` apparaît (l'overlay peut appartenir au même processus ou non).
- **Limites** : `ExclusiveForeground` et les drapeaux Guide/Share n'ont aucun effet ; pas de reprise automatique d'une vibration interrompue.

**Résultat réel :** ☐ OK ☐ KO ☐ Non testé — notes :

## M — 1.4.0-rc.1 : focus optionnel, GameInputInitialize et API v2 partielle

- **Focus désactivé par défaut** : avec le `gameinput.ini` fourni (`FocusPolicy=Ignore`), Shrek 2 Remastered et RENNSPORT : Alt+Tab vers une autre fenêtre, la manette continue d'agir sur le jeu (comportement 1.2). Journal : `focus policy requested=… mode=ignore`, aucune ligne `focus background`.
- **Focus activé** : mettre `[Input] FocusPolicy=Honor` et rejouer la section L (comportement 1.3 attendu à l'identique).
- **Non-régression** : RENNSPORT / Batocera 44 / Proton, configuration habituelle ; commandes, vibrations, reconnexion, fermeture.
- **Journal, nouvelles preuves** : chercher `GameInputInitialize iid=` (le jeu passe par l'entrée des SDK récents : noter `api=` et `hr=`) et `api v2 interface acquired` (le jeu utilise l'API v2). Une ligne `api=unsupported` signale un jeu qui demande la v3/v4 : la rapporter (journal privé), c'est la preuve qui décidera d'une éventuelle prise en charge.
- **Jeu qui échouait** : un jeu dont le journal 1.0–1.3 montrait `QueryInterface unsupported IID=bbaa66d2-…` (v2) est à retester.
- **Limites (1.4)** : capteurs (fournis depuis la 1.5, section N), haptique avancée et `DirectInputEscape` signalés absents ; API v3/v4 non fournies ; un jeu qui embarque son propre runtime GameInput peut ne pas charger notre DLL.

**Résultat réel :** ☐ OK ☐ KO ☐ Non testé — notes :

## N — 1.5.0-rc.1 : Guide, batterie, gyroscope, volants, sticks et retour de force

Matériel du mainteneur : manette Xbox 360, manette Xbox One/Series, manette PlayStation/Switch, volant. Garder le `gameinput.ini` fourni (Hybride, `Joysticks=true`) sauf indication.

- **Non-régression** : RENNSPORT et Shrek 2 Remastered avec la manette Xbox 360 : commandes, vibrations, reconnexion, fermeture ; aucune ligne `joystick connect` si aucun volant n'est branché.
- **Bouton Xbox/Guide** : appuyer en jeu. Journal : bilan `extras … system_edges=` > 0 si le jeu a enregistré un rappel système (sinon 0, c'est normal). Vérifier que le Guide n'ouvre rien d'inattendu dans le jeu.
- **Batterie** : manette Xbox One/Series sans fil et manette PlayStation ; bilan `extras … battery_updates=` > 0. Si un jeu affiche la batterie, noter la valeur.
- **Gyroscope** (manette PlayStation/Switch, `Mode=SDL3`) : seulement pour un jeu qui utilise les capteurs de l'API v2. Journal : `sensors requested by=` puis `sensors enabled sdl_id=`. Sinon, rien ne doit changer.
- **Volant** (Hybride ou `Mode=SDL3`) : journal `joystick connect … family=wheel axes=… buttons=… hats=… ffb=0x…` ; noter `family` (wheel attendu ; generic possible selon Wine) et `ffb` (non nul si Wine expose le retour de force).
  - En jeu (RENNSPORT ou autre jeu de course GameInput) : direction, accélérateur, frein, embrayage, palettes et boutons. Si les pédales sont « enfoncées » au repos, mettre `[Wheel] InvertPedals=true` et rejouer.
  - Retour de force : sensation de route, ressort de centrage, chocs. Journal : `ffb effect created … hr=00000000`. Un `hr` non nul ou l'absence de lignes `ffb` avec un volant à retour de force est à rapporter.
  - Débrancher/rebrancher le volant en jeu : `joystick disconnect` puis nouveau `joystick connect`.
- **Manette ne doit pas changer** : avec volant ET manette branchés, la manette reste la manette du jeu (un jeu qui ne demande que des manettes ne voit pas le volant).
- **Désactivation** : `[Input] Joysticks=false` → plus aucune ligne `joystick`, comportement 1.4.
- **Limites** : pas de clavier/souris ; levier de vitesses en H et frein à main non mappés en champs dédiés (disponibles en axes/boutons génériques) ; la pause d'un effet l'arrête ; comportement réel sous Wine/Proton non vérifié.

**Résultat réel :** ☐ OK ☐ KO ☐ Non testé — notes :

## O — 1.6.0-rc.1 : fichier de correspondances SDL3 (MappingsFile) et journal des appareils SDL

But : faire fonctionner le mode HID brut de Proton (hidraw, SDL de Proton désactivé) au moins en filaire. Le Bluetooth ne passe pas en mode brut sous Proton : hors du champ de cette version.

- **Non-régression** (réglage Proton habituel, `gameinput.ini` et `gamecontrollerdb.txt` fournis) : RENNSPORT et Shrek 2 comme en 1.5. Nouveau dans le journal : `sdl mappings file="gamecontrollerdb.txt" status=ok … windows=874 …` et une ligne `sdl device … driver=xinput …` par manette (en Hybride ou `Mode=SDL3`), sans autre changement. Puis la même chose avec `MappingsFile=` vide, pour comparer.
- **Diagnostic du mode brut** (Proton : HID brut activé, SDL désactivé ; `Mode=SDL3`) : brancher en filaire la manette HORI puis la manette Xbox One. Pour chaque appareil, noter la ligne `sdl device` : `driver` (`hidapi`, `directinput`, `xinput`…), `VID`/`PID`, `mapping` et `guid`. Si la même manette apparaît plusieurs fois ou alterne entre `028e` et son vrai PID, garder tout le journal : c'est l'information qui manque pour la manette Xbox One « chaotique ».
- **Fichier de correspondances** (fourni : base [SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB) du 17/12/2026, déjà activée par le `gameinput.ini` fourni) : la manette HORI Horipad Mini 4 (`0f0d:00ee`) y figure pour Windows avec un GUID DirectInput. Elle doit afficher `mapping=file` si elle arrive par `driver=directinput` ; par `hidapi`, SDL utilise son propre décodage et la ligne du fichier ne s'applique pas. Vérifier en jeu que les boutons sont aux bons endroits.
- **Correspondance faite à la main** (si la HORI reste mal mappée) : copier son `guid` du journal et créer une ligne `guid,Nom,a:b1,b:b2,…,platform:Windows,` (outil conseillé : SDL2 Gamepad Tool, ou noter les numéros de boutons) ; l'ajouter en fin de fichier, relancer, vérifier `mapping=file`.
- **Erreurs à rapporter** : `status=missing` (mauvais nom ou dossier), `status=too_large`, `status=sdl_failed` et la ligne `sdl mappings error:` qui suit.
- **Désactivation** : `MappingsFile=` vide → plus de ligne `sdl mappings` ; les lignes `sdl device` et l'inscription `[SDL3Devices]` restent actives.
- **Limites** : seules les lignes `platform:Windows` comptent (la DLL utilise le SDL Windows, même sous Wine) ; pas de Bluetooth en mode brut sous Proton ; le fichier n'est pas appliqué si `ShareSDL=true` avec un SDL déjà initialisé par le jeu.

**Résultat réel :** ☐ OK ☐ KO ☐ Non testé — notes :

## P — 1.7.0-rc.1 : inscription des manettes HID et choix du pilote (HIDAPI ou DirectInput)

Mode HID brut de Proton (hidraw activé, SDL de Proton désactivé), `Mode=SDL3`, manettes en filaire. Garder le `gameinput.ini` fourni (`RegisterDevices=true`).

- **Inscription** : lancer le jeu avec la manette HORI branchée, puis quitter. `gameinput.ini` contient sous `[SDL3Devices]` une ligne `0f0d:00ee=hidapi ; …` (ou `=directinput`), et le journal `sdl device registered key=0f0d:00ee driver=…`. Même chose avec la manette Xbox One. Vérifier que les commentaires du fichier sont toujours là après l'écriture (comportement de Wine non vérifié).
- **Réglage normal de Proton** : les manettes Xbox vues par `driver=xinput` ne sont pas inscrites (`[SDL3Devices]` reste vide).
- **Changement de pilote** : si la HORI est inscrite `hidapi` et que ses boutons sont mal placés, remplacer `hidapi` par `directinput`, relancer. Journal : `sdl hidapi ignore count=1 devices=0x0f0d/0x00ee`, puis `sdl device … driver=directinput … mapping=file`. Vérifier les boutons en jeu. Revenir à `hidapi` doit rendre le comportement précédent.
- **Ligne modifiée conservée** : après le changement, relancer : la ligne reste telle que vous l'avez écrite (journal : pas de nouveau `registered` pour cette manette).
- **Désactivation** : `RegisterDevices=false` → plus rien n'est écrit ; les lignes existantes restent appliquées.
- **Indice Hybride (1.7.1)** : en mode HID brut, garder une fois `Mode=Hybrid` avec `Priority=XInput,SDL3` (réglage fourni). Le jeu ne voit pas la manette, et le journal doit contenir, après quelques secondes, `hybrid hint sdl3_only_hid_gamepads=1 xinput_devices=0 …`. Puis mettre `Priority=SDL3,XInput` : la manette doit arriver au jeu, sans ligne `hybrid hint`.
- **Limites** : un pilote ne s'applique qu'au démarrage ; une manette que HIDAPI ne gère pas reste en DirectInput quoi qu'on écrive ; en `directinput`, une manette PlayStation perd vibrations, gyroscope, batterie et pavé tactile ; pas de Bluetooth en mode HID brut sous Proton.

**Résultat réel :** ☐ OK ☐ KO ☐ Non testé — notes :


## Q — 1.7.2-rc.2 : arrêt du retour de force et inventaires mixtes

Ne pas provoquer d'échec de stop sur un volant réel ; les injections sont réservées aux fixtures. Pour la recette autorisée, vérifier d'abord la stable et les commandes de base, gain faible, puis tester le démarrage/arrêt normal du retour de force, pause, fermeture et reconnexion. Avec `FocusPolicy=Honor`, vérifier à gain faible une perte/reprise du focus : arrêt confirmé avant restauration éventuelle d’une condition infinie de la même génération ou d’un nouveau Running demandé en arrière-plan. Un effet fini antérieur n’est pas rejoué. Tester pause/arrêt explicite avant retour, sans reprise. Les réglages hors focus sont mémorisés sans sortie native. Les répétitions temporisées sont testées en fixture : pas de relance avant délai et stop confirmé, annulation lors d’une perte du focus, d’une erreur ou d’un retrait. Sur matériel, ne pas injecter d’échec et ne pas forcer de mouvement. Arrêter l'essai si le comportement du volant est inattendu. Noter le jeu, le modèle, le runner, le mode et les lignes `ffb lifecycle` éventuelles. `GetState` est un état logique, pas une mesure du couple. Le journal d'un stop non confirmé doit être traité comme une anomalie.

En Hybrid XInput prioritaire : brancher une manette XInput et une manette reçue en HID ; vérifier qu'une ligne `hybrid hint mixed_inventory … identity=uncertain evidence_only=1` apparaît après 3 s si les inventaires complets coexistent (logging activé, routes conservatrices). Le même pad peut normalement être vu des deux API sous Proton ; ce n’est pas une erreur. Elle ne prouve pas l'identité des deux vues ; ne pas se fier aux seuls VID/PID. Vérifier que le jeu ne reçoit aucune nouvelle manette du fait du diagnostic ; comparer séparément `Mode=SDL3` et `Mode=XInput`. Contrôle sans XInput : ancien hint masqué conservé ; pas d'affirmation en inventaire partiel. Aucune certification physique de la candidate à ce stade.

**Résultat réel :** ☐ OK ☐ KO ☐ Non testé — notes :


## R — 1.8.0-rc.1 : clavier et souris (désactivés par défaut)

Préalable : la non-régression 1.0 et la section Q avec le `gameinput.ini` fourni (`Keyboard=false`, `Mouse=false`) : le journal doit indiquer `input keyboard=0 mouse=0` et aucune ligne `kbm`. Le comportement manette doit être identique à la 1.7.2-rc.2.

À n'activer que pour un jeu qui lit le clavier ou la souris par GameInput (indice : `api_gap name=v0_non_gamepad_reading` ou `reading_non_gamepad_state` non nuls dans le journal, ou commandes clavier/souris absentes alors que la manette fonctionne). Dans `[Input]`, mettre `Keyboard=true` et/ou `Mouse=true`, relancer le jeu, puis :

- [ ] Journal : `input keyboard=1 mouse=1`, puis `kbm keyboard status=active source=raw_input` (et `mouse`), puis `kbm keyboard connect` / `kbm mouse connect`. Si `status=registered_by_game` : le jeu lit lui-même le clavier ou la souris ; remettre `false`, rien à gagner. Si `status=replaced_by_game` : idem, le jeu a repris la main pendant la partie (normal).
- [ ] Le jeu réagit aux touches et à la souris (déplacement, clics, molette) ; aucune touche ne reste « collée ».
- [ ] Alt-Tab vers une autre fenêtre puis retour : rien n'est tapé dans le jeu pendant qu'il est en arrière-plan, aucune touche ou bouton ne reste enfoncé au retour ; le heartbeat compte `background_releases`.
- [ ] Taper dans une autre application pendant que le jeu est en arrière-plan : le jeu ne reçoit rien (`ignored_background` augmente).
- [ ] Manette en même temps que clavier/souris : la manette fonctionne toujours, vibrations comprises.
- [ ] Sous gamescope (Batocera) : vérifier que le jeu est bien considéré au premier plan (le clavier fonctionne). S'il ne réagit pas et que `ignored_background` augmente, le noter : la détection du premier plan sous ce compositeur est en cause.
- [ ] Noter : jeu, version, runner (Proton/Wine), mode, clavier/souris utilisés, lignes `kbm` du journal (comptes seulement : le journal ne contient aucune touche ni position).

Limites : un seul clavier et une seule souris agrégés ; caractère (`codePoint`) approché, sans Maj/AltGr ; position souris relative seulement ; pas de rappel de disposition clavier.

**Résultat réel :** ☐ OK ☐ KO ☐ Non testé — notes :
