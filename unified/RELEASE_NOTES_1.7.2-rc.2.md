# GameInput unified 1.7.2-rc.2 — candidate / préversion

## Français

Suite de la revue Claude/ChatGPT de la PR #11. Stable 1.0.0 toujours recommandée ; **aucune recette physique revendiquée**.

- Stop FFB : huit tentatives rapides à intervalles ≥50 ms, puis retries 1/2/4/5 s plafonnés, y compris effet libéré et effet vivant. Parcours équitable, huit tentatives de travail par poll ; pas de réarmement du délai rapide par le jeu, barrière locale jusqu'à confirmation ou retrait, logs bornés. Aucun redémarrage après stop échoué.
- Focus Honor : arrêt confirmé, paramètres/gain demandés mémorisés sans sortie native quand supprimé ; application au départ autorisé. GetParams/GetGain reflètent les valeurs logiquement acceptées, pas une mesure du matériel. Retour contrôlé uniquement pour une condition infinie précédemment active et arrêtée avec succès, ou un nouveau Running demandé en arrière-plan ; aucune reprise après incertitude, retrait, destruction, Stop/Pause, inventaire incomplet, ni d'effet fini antérieur. Différence documentée avec le contrat Microsoft ; pas de promesse d'équivalence v0–v2. Gain global différé par génération. Rumble des manettes inchangé ; Honor reste désactivé par défaut.
- repeatDelay : une seule itération SDL à la fois, confirmation d'arrêt et repos demandé avant une nouvelle itération, pas de rattrapage. Durées supplémentaires liées au poll/latence physique ; une durée arrondie nulle avec délai est refusée. Modification de timing refusée pendant une séquence ; réglages de même timing appliqués au prochain départ. Annulation sur stop incertain, perte de focus, retrait ou scan incomplet durant le repos.
- Diagnostic Hybrid mixte : la même manette peut apparaître des deux côtés sous Proton ; ce message n'est pas une erreur ni une preuve de doublon. Aucun changement de route, ABI, pin ou défaut.

Essais portables à transport injecté : récupération après épuisement pour effet vivant/libéré, équité, pas de spam, génération, configuration différée, restauration contrôlée, délais et annulations. CI Windows/Linux requise. Recette réelle uniquement à gain faible, sans injection d'échec sur matériel, cf. [TEST_FR.md](TEST_FR.md). Ne pas promouvoir sans décision et recette.

## English

Follow-up to PR #11 review: bounded fair background stop retries after eight fast attempts, even for released effects; no safety-barrier bypass. Deferred logical configuration during focus suppression, guarded restoration of a confirmed-stopped infinite condition or new explicit Running requested while suppressed, never stale finite effects, uncertain stops, retired/released effects, explicit stop/pause or incomplete inventory. Honor opt-in unchanged; no gamepad rumble change. Native settings applied only at allowed start boundaries; complete SDK equivalence not proven. Delayed finite repetitions run one native iteration at a time, wait after confirmed stop, no catch-up; timing subject to poll/device latency. Zero-rounded-length delayed sequences rejected; fixed timing during active sequence; no continuation after uncertainty. Mixed Hybrid hint is expected when both APIs see the same controller, evidence only. No routing/ABI/pin/default changes. CI fixtures are not real-wheel acceptance; stable 1.0.0 remains recommended.

References: [Microsoft focus fundamentals](https://learn.microsoft.com/en-us/xbox/gdk/docs/features/common/input/overviews/input-fundamentals?view=gdk-2604), [SDL update caveat](https://wiki.libsdl.org/SDL3/SDL_UpdateHapticEffect).
