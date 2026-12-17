# Recette physique — GameInput unifié 0.1.0-rc.3 (FR)

Cette version candidate doit passer la CI x64/x86 et les simulations ; ne pas promouvoir avant recette réelle. Conserver RC2, RC1, beta.4 et la DLL stable séparément, sauvegarder les réglages du jeu, fermer RENNSPORT entre essais. Copier gameinput.dll, SDL3.dll et gameinput.ini (architecture de l'EXE). Garder Bluetooth Priority dans son état habituel ; noter son état dans le compte-rendu. Pas de modification du service.

## A — non-régression (obligatoire)

Mode=Hybrid, Correlation=Off, PairedOwner=Primary, ManualOwnership=false. D'abord Priority=XInput,SDL3 puis SDL3,XInput. Vérifier 3 visibles pour les 3 physiques, commandes, axes, vibrations, pas de sortie vers une autre manette, cycles démarrage/arrêt. Éteindre/reconnecter une manette à la fois et vérifier les événements. Refaire en Mode=XInput et Mode=SDL3 si nécessaire. Si échec, reprendre l'archive beta.4.

## B — observation (configuration fournie)

[Backend] Mode=Hybrid ; choisir chaque priorité en relançant.
[Hybrid] Correlation=Observe ; PairedOwner=Primary ; ManualOwnership=false.
Sur **une seule** manette à la fois, appuyer distinctement sur A, B, X, Y, relâcher entre chaque pression ; attendre environ une demi-seconde entre les actions. Tester aussi des axes/gâchettes dans les deux sens. Répéter séparément pour les autres manettes, jamais simultanément pendant la calibration. Vérifier dans le log correlation pair: matches>=4, distinct>=3, confirmed=1 pour des couples plausibles, aucun changement de routes (adaptive=0). Deux manettes manipulées de façon identique ou un rapport incomplet doivent rester prudents. Vérifier les correspondances après déconnexion/reconnexion : anciennes générations ne doivent jamais être réutilisées. Envoyer les logs, même sans confirmed.

## C — routage adaptatif (expérimental, seulement après A et B)

Sauvegarder le journal et redémarrer, Mode=Hybrid, Correlation=Adaptive, PairedOwner=Secondary, ManualOwnership=false. Refaire les actions distinctives sur **une** manette puis relâcher complètement. Après confirmation provisoire et temporisation neutre, vérifier adaptive=1, départ de l'ancien périphérique et arrivée d'une nouvelle génération, nombre visible inchangé. Tester commandes/vibrations de la manette transférée puis d'une non transférée. Déconnecter la manette transférée ou modifier la topologie : retour conservateur, aucune ancienne génération réutilisée. Si des boutons ou vibrations ne fonctionnent plus, fermer le jeu et restaurer Correlation=Observe / PairedOwner=Primary (ou beta.4). Ne pas activer Adaptive en usage courant avant recette complète. Capabilities (alternative) ne transfère que si des canaux moteurs supplémentaires sont disponibles.

**Attendues :** erreurs distinctes de no_reading à zéro sur essai normal, pas de manettes dupliquées, pas de vibration diffusée, aucun changement de propriétaire en mode Observe. Tester explicitement les deux priorités et les périphériques USB/BT. En cas d'échec, fournir le fichier gameinput-unified-PID.log et la configuration exacte, transport/état du service, action effectuée. RENNSPORT valide un périmètre monojoueur, pas le multijoueur simultané.

## D — correctifs RC2

- En mode XInput puis Hybrid/XInput primary, tester un lancement sans manette, l'arrivée d'une manette USB puis BT, le retrait et la reconnexion. La découverte peut prendre jusqu'au prochain probe de 100 ms (+ temps d'appel). Vérifier que les manettes déjà actives restent réactives.
- Répéter avec 1, 2 et 3 manettes. Vérifier la réaction aux erreurs réelles éventuelles, aucun doublon ni bouton maintenu à tort. Les erreurs transitoires injectées et les barrières de changement de propriétaire sont couvertes en CI, pas nécessairement reproductibles physiquement.
- Tester d'abord PulseMs=250 (défaut). Si une vibration paraît coupée trop tôt, essayer 500 puis 1000 dans [Rumble], en redémarrant. Vérifier arrêt, déconnexion/reconnexion et absence de vibration persistante. Aucun réarmement automatique.
- Les logs comprennent partial_frames : comparer avec la RC1 à matériel/configuration identiques. Ne pas promouvoir sans résultat réel.

## E — non-régression des callbacks (RC3)

En configuration habituelle, lancer puis fermer le jeu plusieurs fois, tester la déconnexion/reconnexion USB et BT ainsi que les changements de topologie avec les deux priorités. Vérifier absence de blocage en jeu, à l'énumération ou à la fermeture, sans dégrader commandes et vibrations. Ne pas modifier Bluetooth Priority. Si blocage, noter phase exacte et conserver le journal ; restaurer RC2. La simulation CI vérifie séparément les contrats de désinscription v0/v1, les délais de plus d'une seconde, Stop suivi d'Unregister, le rejet réentrant et la fermeture du scope. Elle ne constitue pas une preuve de compatibilité physique. La RC3 ne change pas les modes de routage.

## F — fraîcheur temporelle et arrêt des vibrations (RC3, complément)

- Tester un bouton maintenu plus de 500 ms : les entrées actuelles restent valides tant que la manette est lue. Déconnecter/reconnecter une manette pendant qu'une autre reste active : aucune réutilisation de son ancienne génération. La sonde SDK v0 automatisée vérifie aussi la lecture temporelle après une erreur partielle injectée et l'accès à une lecture historique réelle antérieure à l'erreur.
- Tester les vibrations avec les deux priorités Hybrid et en XInput exclusif. Relâcher/arrêter l'effet, déconnecter et reconnecter ; vérifier absence de vibration persistante et d'effet sur une autre manette. Les suites portables injectent un échec d'arrêt explicite avant échéance, un échec de démarrage, une nouvelle commande dans la même frame et les retries ; elles ne reproduisent pas un blocage du pilote ou la terminaison brutale du processus. Le PulseMs par défaut reste 250.
- Un slot durablement indisponible reste une incertitude, non un retrait physique attesté. Documenter les anomalies réelles avec le log et les étapes ; ne pas forcer une réaffectation automatique des routes.
