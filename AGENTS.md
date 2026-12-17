# GameInput — consignes de collaboration

Pour chaque nouvelle demande de Sébastien, vérifier le HEAD de la branche active
(`main`, branche par défaut depuis la migration) ET celui de
`Gameinput` pour détecter les éventuelles notes historiques pendant la transition.
`migration/monorepo` est un point de validation conservé ; ne pas y développer. Lire les mises à jour des trois fichiers
`reviews/claude-response.md`, `reviews/claude-revu.md`, `reviews/claude.ai` (les
anciens chemins sont des renvois sur la nouvelle branche). Sur `Gameinput`,
lire encore les fichiers à la racine. Lire les commits récents qui les modifient,
expliquer les propositions retenues, reportées ou écartées, et répondre dans
`reviews/claude.ai` sans écraser les autres contributeurs.

Ne pas modifier de snapshots de backends sans mise à jour explicite de leur pin
et contre-revue. Les snapshots sont des copies exactes en lecture de référence ;
ne pas les maintenir en parallèle de leurs branches. Préserver toutes les branches
historiques et tags. Aucun changement fonctionnel dans les commits de migration.
Ne jamais assimiler simulation ou CI à la recette physique Windows/Wine/Proton ;
promotion stable uniquement sur décision de Sébastien.
Les mesures, traces réelles et le journal de recherche privé restent hors du dépôt public.
