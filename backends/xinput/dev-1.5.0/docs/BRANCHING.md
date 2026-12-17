# Branching and release policy / Gestion des branches

| Branch | Purpose |
|---|---|
| master | Stable, maintainer-approved production version. Currently 1.3.0, accepted by maintainer; publication gated by stable CI. |
| release/1.2.0 | Maintenance and controlled acceptance of 1.2.0. RC1 was published from b29b6db1c2a8aab1c0331970ebfdcaf41cc825ea after successful x86/x64 CI (run 49303988963). |
| release/1.3.0 | Maintenance of 1.3.0; RC1 tag retained, physical acceptance recorded. |
| release/1.5.0 | Frozen 1.5.0-RC1 tag and maintenance; physical acceptance pending. |
| dev | Historical development branch; preserved. |
| dev-1.5.0 | Active 1.5.0 API/ABI development; branched from the accepted stable engine. |
| original | Archived original upstream baseline. |
| gameinput2steaminput, gameinput2hid, gameinput2sdl3 | Independent experimental branches. |

For the historical 1.2 line, the immutable [1.2.0-RC1 tag](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.2.0-rc1) identifies the exact tested revision. Its binary assets remain available until superseded by a newer complete RC for 1.2.0. Branch tips can move; tags are never moved or overwritten. The 1.2 maintenance branch runs CI on pushes and pull requests. A later named candidate is published by manually dispatching the maintenance workflow with publish_candidate enabled after incrementing CANDIDATE_VERSION in the workflow and FileVersion/ProductVersion strings in version.rc (for example 1.2.0-rc2). The workflow validates metadata, builds both architectures, verifies checksums, and refuses an existing tag for a different commit. Ordinary 1.2 maintenance commits produce CI artifacts, not a replacement RC1. The 1.5 policy is described below.

Development builds on dev-1.5.0 are automatically published as v1.5.0-dev-<commit> with complete x86/x64 packages, tools-only packages, source and checksums. No dev or maintenance pre-release replaces stable Latest. Fixes to a release branch should be reviewed and forward-ported to the active development branch (prefer targeted cherry-picks for runtime changes; keep branch-specific version/workflow metadata). No stable merge or promotion without an explicit maintainer decision. Future minor versions follow the same split at the candidate freeze.

Les essais physiques séparés des anciens binaires 1.2.0 restent à effectuer ; la 1.3.0 a été acceptée dans le périmètre RENNSPORT. Les résultats doivent identifier le tag, le commit, le jeu, le système, le matériel et le mode de connexion. Les versions candidates ne remplacent jamais la version stable sans décision explicite.

## Release retention (14 December 2026)

- Keep every stable release.
- Keep only the highest-numbered published release candidate for each exact version (RC2 replaces RC1, RC10 replaces RC9).
- Keep only the newest complete development pre-release for the active development cycle; development releases of a cycle that has a complete RC are retired.
- Keep one latest published pre-release per experimental branch (Steam, HID, future SDL3).
- A replacement must have all expected nonempty uploaded archives and checksums. A failed/incomplete build does not trigger deletion. Unknown tags, stable releases and drafts are protected.
- Only obsolete GitHub Release objects and their attached binary assets are deleted. Git tags, commits and branches are never deleted or moved. Old binary assets will no longer be downloadable from those releases.

The default-branch [Release retention workflow](https://github.com/sebastiencoudrain-max/gameinput2xinput/blob/master/.github/workflows/release-retention.yml) enforces this policy after successful publishing/build workflows on its configured branch filters and can be dispatched manually. The current filter includes release/** but not dev-1.5.0; dev builds after RC1 can temporarily coexist. The [RC1 cleanup run](https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49789649317) retired superseded development Releases while retaining tags. It uses the trusted default-branch script, tests the retention rules first, and serializes cleanup runs. Publication and retention remain separate; no runtime changes.

For 1.5.0, `release/1.5.0` freezes the [published candidate](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.5.0-rc1) from `dev-1.5.0` (commit 6d94bf96389f2abaf70e95a548af5b7c8b416ac1). On this branch the push/dispatch workflow publishes the fixed named tag `v1.5.0-rc1` only after both architectures pass. A different commit cannot overwrite an existing candidate; increment the candidate version before preparing RC2. Physical acceptance remains a separate gate before stable promotion.
