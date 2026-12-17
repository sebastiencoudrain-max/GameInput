# Monorepo migration

Approved by the maintainer; migration is isolated from changes in runtime behavior and release promotion. Source: branch Gameinput at `df2c29d763fdc84620f441d068f451bec687a886`.

## Stages

1. Import all six exact source trees into backends; independently verify trees against their source pins.
2. Relocate active root XInput sources, tools, tests, documentation and review files. Preserve root review redirects and the complete original branches.
3. Adjust relative include/link paths, build/audit script paths and CI triggers. No functional DLL changes.
4. Require the existing unified portable, Windows unified runtime, historical XInput, SDL3 and guided-probe pipelines on the migration commit before switching the default branch to main. Physical testing remains separate; no promotion of RC4.

The snapshots contain their original documentation and nested workflow files to preserve exact Git trees. No such nested workflow is executed automatically. Dedicated branches remain the specialized engines’ source of truth. Integration sources are not a second stable.

## Completed migration (17 December 2026)

The repository is now [GameInput](https://github.com/sebastiencoudrain-max/GameInput), with `main` as the active default at the validated migration commit `d1c1e34`. All five pipelines passed on both `migration/monorepo` and `main`. The original `Gameinput` branch and migration checkpoint are preserved; the stable `master` and specialized branches remain independent. Historical released tags retain their original layout: use the build paths and instructions belonging to the tag, not paths from current `main`.

## Releases

Existing releases and tags are never moved. Standalone XInput 1.5.0 remains available by its original tag. The manual unified campaign can publish a new RC or an explicitly approved stable only from a successfully built main commit by providing its exact SHA and runtime run ID; it validates the architecture packages, checksums and run identity. Stable publication requires the stable checkbox and non-RC version; only the unified stable becomes Latest. No publish occurs on migration pushes. A previously existing tag or release is refused. No automatic pruning. The guided probe retains its separate manual workflow. `guided-probe-*` and the unified RC family are intentionally outside automatic pruning; any removal is manual after maintainer approval.

## Rollback

Before switching defaults, leave the original default branch unchanged. After switching, restore master as default if needed; all original refs remain intact. Revert individual migration commits rather than rewrite history.
