# GameInput unified 1.7.2-rc.1 — candidate / préversion

Stable **1.0.0** remains the recommended release; this candidate is not a physical compatibility certification.

## EN

- SDL3 force feedback: separate confirmed state from requested stop/pause. A stop failure retains the logical state and creates a generation-local barrier to starts and updates. Up to eight attempts, at least 50 ms apart; after exhaustion an explicit later stop can restart a bounded window. Release defers destruction as needed; old generations retire, no state transfers across reconnection. Logical state is not measured physical force.
- Focus Honor now requires a new game Running request after returning to foreground, including infinite conditions. No automatic replay. On shutdown a native stop is attempted before closing the haptic handle; an unconfirmed stop is logged. No physical stop guarantee after unplug, driver failure or abrupt process termination.
- Gain and parameter updates serialized on owner and committed only on success. A changed duration while running invalidates the logical completion estimate until another start. Durations saturate; finite play counts cannot become SDL infinity. A nonzero repeat delay with multiple plays is rejected (not representable in SDL).
- Hybrid XInput-first: complete/current mixed HID inventories can log `hybrid hint mixed_inventory … identity=uncertain evidence_only=1`. No physical identity inferred or route added. Existing hidden hint shares a 3 s debounce and eight-line/session cap.
- Default backend priorities, gamepad rumble policy, ABI and pinned upstream snapshots unchanged. Tests: portable lifecycle injected transport + HID and conversion fixtures, Windows x86/x64 isolated SDL/XInput mixed inventory probe. Physical wheels/Proton require separate acceptance.

## FR

- Retour de force SDL3 : l'arrêt/pause n'est publié que si SDL confirme (ou que l'effet n'avait jamais démarré). Une défaillance bloque les démarrages/mises à jour de la génération du périphérique, jusqu'à confirmation ou retrait, avec huit tentatives espacées d'au moins 50 ms. Un nouvel arrêt explicite après épuisement peut réouvrir une fenêtre bornée. Destruction différée ; déconnexion invalide les anciens effets. GetState reste logique, pas une mesure physique.
- Focus Honor : plus de reprise automatique, même pour les conditions infinies. Nouvelle demande Running du jeu nécessaire ; fermeture avec tentative d'arrêt puis fermeture SDL. Aucun arrêt physique garanti après déconnexion, panne pilote ou arrêt brutal.
- Gain/paramètres sérialisés sur le thread propriétaire, commit seulement si succès. Changement de durée en cours de jeu : fin estimée désactivée jusqu'au prochain démarrage. Durées saturées, itérations finies bornées, délai entre plusieurs répétitions non représentable refusé.
- Diagnostic Hybrid mixte, inventaires complets et courants uniquement, identité incertaine ; aucune attribution de manette ni changement de routage. Indice historique sans XInput conservé ; 3 s de temporisation, huit messages cumulés par session.
- Aucun changement des valeurs par défaut, des vibrations des manettes, de l'ABI ni des pins. Validation physique à réaliser sur cible autorisée ; voir [recette FR](TEST_FR.md).
