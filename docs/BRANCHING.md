# Branching and release policy / Gestion des branches

| Branch | Purpose |
|---|---|
| master | Stable, maintainer-approved production version. Currently v1.1.0. |
| release/1.2.0 | Maintenance and controlled acceptance of 1.2.0. RC1 was published from b29b6db1c2a8aab1c0331970ebfdcaf41cc825ea after successful x86/x64 CI (run 49303988963). |
| release/1.3.0 | Maintenance and controlled acceptance of 1.3.0; initial RC1 publication gated by fresh CI. |
| dev | 1.3.0-dev development snapshots; next cycle is 1.4.0 after candidate freeze and separate review. |
| original | Archived original upstream baseline. |
| gameinput2steaminput, gameinput2hid, gameinput2sdl3 | Independent experimental branches. |

The immutable [RC1 tag](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.2.0-rc1) and its compiled assets remain the exact tested revision. Branch tips can move; tags are never moved or overwritten. The maintenance branch runs CI on pushes and pull requests. A later named candidate is published by manually dispatching the maintenance workflow with publish_candidate enabled after incrementing CANDIDATE_VERSION in the workflow and FileVersion/ProductVersion strings in version.rc (for example 1.2.0-rc2). The workflow validates metadata, builds both architectures, verifies checksums, and refuses an existing tag for a different commit. Ordinary maintenance commits produce CI artifacts, not a replacement RC1.

Development builds are automatically published as v1.3.0-dev-<commit> with complete x86/x64 packages, tools-only packages, source and checksums. No dev or maintenance pre-release replaces stable Latest. Fixes to a release branch should be reviewed and forward-ported to dev (prefer targeted cherry-picks for runtime changes; keep branch-specific version/workflow metadata). No stable merge or promotion without an explicit maintainer decision. Future minor versions follow the same split at the candidate freeze.

Les essais physiques de la 1.2.0 restent à effectuer séparément, sans bloquer la 1.3.0. Les résultats doivent identifier le tag, le commit, le jeu, le système, le matériel et le mode de connexion. Le moteur de la 1.3.0 démarre à partir de la RC1, sans nouvelle fonctionnalité à ce stade. Les versions candidates ne remplacent jamais la version stable sans décision explicite.

For 1.3.0, the initial named candidate may be requested by the dedicated `[publish-rc1]` preparation commit on release/1.3.0, gated by both Windows jobs. Later candidate versions require metadata/version changes and explicit manual dispatch. Ordinary maintenance pushes only build artifacts. Never move an existing release tag or replace stable Latest. The maintainer's retention policy is one latest named RC per minor version; RC1 has no earlier 1.3.0 candidate to remove.
