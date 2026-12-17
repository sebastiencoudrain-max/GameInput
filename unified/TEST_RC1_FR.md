# Recette physique — GameInput unifié 0.1.0-rc.1 (FR)

Cette version candidate est compilée/testée en simulation ; ne pas promouvoir avant recette réelle. Conserver beta.4 et la DLL stable séparément, sauvegarder les réglages du jeu, fermer RENNSPORT entre essais. Copier gameinput.dll, SDL3.dll et gameinput.ini (architecture de l'EXE). Garder Bluetooth Priority dans son état habituel ; noter son état dans le compte-rendu. Pas de modification du service.

## A — non-régression (obligatoire)

Mode=Hybrid, Correlation=Off, PairedOwner=Primary, ManualOwnership=false. D'abord Priority=XInput,SDL3 puis SDL3,XInput. Vérifier 3 visibles pour les 3 physiques, commandes, axes, vibrations, pas de sortie vers une autre manette, cycles démarrage/arrêt. Éteindre/reconnecter une manette à la fois et vérifier les événements. Refaire en Mode=XInput et Mode=SDL3 si nécessaire. Si échec, reprendre l'archive beta.4.

## B — observation (configuration fournie)

[Backend] Mode=Hybrid ; choisir chaque priorité en relançant.
[Hybrid] Correlation=Observe ; PairedOwner=Primary ; ManualOwnership=false.
Sur **une seule** manette à la fois, appuyer distinctement sur A, B, X, Y, relâcher entre chaque pression ; attendre environ une demi-seconde entre les actions. Tester aussi des axes/gâchettes dans les deux sens. Répéter séparément pour les autres manettes, jamais simultanément pendant la calibration. Vérifier dans le log correlation pair: matches>=4, distinct>=3, confirmed=1 pour des couples plausibles, aucun changement de routes (adaptive=0). Deux manettes manipulées de façon identique ou un rapport incomplet doivent rester prudents. Vérifier les correspondances après déconnexion/reconnexion : anciennes générations ne doivent jamais être réutilisées. Envoyer les logs, même sans confirmed.

## C — routage adaptatif (expérimental, seulement après A et B)

Sauvegarder le journal et redémarrer, Mode=Hybrid, Correlation=Adaptive, PairedOwner=Secondary, ManualOwnership=false. Refaire les actions distinctives sur **une** manette puis relâcher complètement. Après confirmation provisoire et temporisation neutre, vérifier adaptive=1, départ de l'ancien périphérique et arrivée d'une nouvelle génération, nombre visible inchangé. Tester commandes/vibrations de la manette transférée puis d'une non transférée. Déconnecter la manette transférée ou modifier la topologie : retour conservateur, aucune ancienne génération réutilisée. Si des boutons ou vibrations ne fonctionnent plus, fermer le jeu et restaurer Correlation=Observe / PairedOwner=Primary (ou beta.4). Ne pas activer Adaptive en usage courant avant recette complète. Capabilities (alternative) ne transfère que si des canaux moteurs supplémentaires sont disponibles.

**Attendues :** erreurs distinctes de no_reading à zéro sur essai normal, pas de manettes dupliquées, pas de vibration diffusée, aucun changement de propriétaire en mode Observe. Tester explicitement les deux priorités et les périphériques USB/BT. En cas d'échec, fournir le fichier gameinput-unified-PID.log et la configuration exacte, transport/état du service, action effectuée. RENNSPORT valide un périmètre monojoueur, pas le multijoueur simultané.
