# Branching and release policy / Gestion des branches

Snapshot updated 17 December 2026 (monorepo; main is the default branch). Branch tips can move; check the release/tag and its recorded scope before installation.

| Branch | Role / current reference | Production? |
|---|---|---|
| `main` | Active monorepo, source of truth for the unified runtime, tools, tests, documentation and reviews. 0.1.0 was the first scoped unified stable; 1.7.1 is the current recommended stable and 1.8.0-rc.1 the latest candidate (pre-release); published release tags identify the exact binary. | Yes — scoped acceptance |
| `release/unified-1.7.1`, `release/unified-1.8.0-rc.1` | Exact sources of these unified releases. The maintainer creates the release as a pre-release; `publish-unified-tag.yml` checks the gates, attaches the archives, then promotes a stable version to Latest | Release reference |
| `migration/monorepo` | Retained migration validation checkpoint at `d1c1e34`; no ongoing development | Historical checkpoint |
| `candidate/unified-0.1.0-rc.4` | Fixed source reference at `4d805c5` for published unified RC4 | Pre-release reference |
| `master` | Stable, maintainer-approved GameInput2XInput 1.5.0; publication gated by stable CI | Yes — [Standalone XInput stable](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/v1.5.0) |
| `release/1.6.0` | Independent XInput 1.6.0-RC1; candidate for controlled acceptance | No — pre-release |
| `release/1.5.0` | Frozen 1.5.0-RC1 reference and maintenance; stable 1.5.0 published separately from `master` | Maintenance only |
| `release/1.3.0`, `release/1.2.0` | Historical maintenance and recorded acceptance scope; 1.3.0 was accepted for RENNSPORT | Historical |
| `dev-1.5.0` | Independent XInput API/ABI development baseline | No |
| `Gameinput` | Historical pre-monorepo integration branch, preserved; new development and reviews go to `main`. Monitor the old review files during the transition only. | Historical integration |
| `gameinput2sdl3` | Independent SDL3 POC, 0.7.0 reference | Experimental |
| `gameinput2steaminput`, `gameinput2hid` | Independent research branches | Experimental |
| `dev`, `original` | Historical development/original upstream preserved | Historical |

For the historical 1.2 line, the immutable [1.2.0-RC1 tag](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/v1.2.0-rc1) identifies the exact tested revision. Its binary assets remain available until superseded by a newer complete RC for 1.2.0. Branch tips can move; tags are never moved or overwritten. The 1.2 maintenance branch runs CI on pushes and pull requests. A later named candidate is published by manually dispatching the maintenance workflow with publish_candidate enabled after incrementing CANDIDATE_VERSION in the workflow and FileVersion/ProductVersion strings in version.rc (for example 1.2.0-rc2). The workflow validates metadata, builds both architectures, verifies checksums, and refuses an existing tag for a different commit. Ordinary 1.2 maintenance commits produce CI artifacts, not a replacement RC1. The 1.5 policy is described below.

Under the 1.5 development publication policy, builds on dev-1.5.0 were automatically published as v1.5.0-dev-<commit> with complete x86/x64 packages, tools-only packages, source and checksums. No dev or maintenance pre-release replaces stable Latest. Fixes to a release branch should be reviewed and forward-ported to the active development branch (prefer targeted cherry-picks for runtime changes; keep branch-specific version/workflow metadata). No stable merge or promotion without an explicit maintainer decision. Future minor versions follow the same split at the candidate freeze.

Les essais physiques séparés des anciens binaires 1.2.0 restent à effectuer ; la 1.3.0 a été acceptée dans le périmètre RENNSPORT. Les résultats doivent identifier le tag, le commit, le jeu, le système, le matériel et le mode de connexion. Les versions candidates ne remplacent jamais la version stable sans décision explicite.

## Release retention (14 December 2026)

- Keep every stable release.
- Keep only the highest-numbered published release candidate for each exact version (RC2 replaces RC1, RC10 replaces RC9).
- Keep only the newest complete development pre-release for the active development cycle; development releases of a cycle that has a complete RC are retired.
- Keep one latest published pre-release per experimental branch (Steam, HID, future SDL3).
- A replacement must have all expected nonempty uploaded archives and checksums. A failed/incomplete build does not trigger deletion. Unknown tags, stable releases and drafts are protected.
- Only obsolete GitHub Release objects and their attached binary assets are deleted. Git tags, commits and branches are never deleted or moved. Old binary assets will no longer be downloadable from those releases.

The former default-branch [Release retention workflow](https://github.com/sebastiencoudrain-max/GameInput/blob/master/.github/workflows/release-retention.yml) implemented this policy on the former default branch after successful publishing/build workflows on its configured branch filters. The new `main` does not run that cleanup workflow automatically; this paragraph is historical, not an instruction to dispatch it. The current filter includes release/** but not dev-1.5.0; dev builds after RC1 can temporarily coexist. The [RC1 cleanup run](https://github.com/sebastiencoudrain-max/GameInput/actions/runs/49789649317) retired superseded development Releases while retaining tags. It uses the trusted default-branch script, tests the retention rules first, and serializes cleanup runs. Publication and retention remain separate; no runtime changes.

For 1.5.0, `release/1.5.0` freezes the [published candidate](https://github.com/sebastiencoudrain-max/GameInput/releases/tag/v1.5.0-rc1) from `dev-1.5.0` (commit 6d94bf96389f2abaf70e95a548af5b7c8b416ac1). On this branch the push/dispatch workflow publishes the fixed named tag `v1.5.0-rc1` only after both architectures pass. A different commit cannot overwrite an existing candidate; increment the candidate version before preparing RC2. The stable 1.5.0 publication is recorded in its release; physical acceptance remains scoped and separate from CI. Future candidates require their own explicit acceptance before promotion.

## Integration documentation

Do not merge the monorepo branch or its workflows into stable/maintenance branches automatically. The guides and branch status should be maintained for the actual binary each branch targets; cross-branch updates must not overwrite archived instructions or trigger an unintended publication. The [documentation index](README.md) indicates which documents describe the unified runtime and which are historical or specific to the independent XInput engine.

## Monorepo migration

See [migration approach](development/MONOREPO.md). Both the five migration CI workflows and their repeat on `main` passed at `d1c1e34`; `main` is now the validated monorepo default. Historical branches, tags and binary releases retain their original scope. Build or recipe paths in a historical tag belong to the exact tree of that tag, not to the current monorepo paths. `guided-probe-*` and `gameinput-unified-*-rc.*` are optional pre-releases, never Latest. A stable unified version can be Latest only after explicit maintainer approval and exact-source CI gates. Unified and guided-probe releases are outside the current automatic pruning patterns. Retention is manual, after maintainer approval; do not broaden deletion patterns without a tested policy.
