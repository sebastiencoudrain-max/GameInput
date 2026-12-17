# Monorepo migration

Approved by the maintainer; migration is isolated from changes in runtime behavior and release promotion. Source: branch Gameinput at `df2c29d763fdc84620f441d068f451bec687a886`.

## Stages

1. Import all six exact source trees into backends; independently verify trees against their source pins.
2. Relocate active root XInput sources, tools, tests, documentation and review files. Preserve root review redirects and the complete original branches.
3. Adjust relative include/link paths, build/audit script paths and CI triggers. No functional DLL changes.
4. Require the existing unified portable, Windows unified runtime, historical XInput, SDL3 and guided-probe pipelines on the migration commit before switching the default branch to main. Physical testing remains separate; no promotion of RC4.

The snapshots contain their original documentation and nested workflow files to preserve exact Git trees. No such nested workflow is executed automatically. Dedicated branches remain the specialized engines’ source of truth. Integration sources are not a second stable.

## Releases

Existing releases and tags are never moved. Stable XInput 1.5.0 remains Latest. The manual unified campaign can publish a new RC only from a successfully built main commit by providing its exact SHA and runtime run ID; it validates the architecture packages, checksums and run identity. No publish occurs on migration pushes. A previously existing tag or release is refused. No automatic pruning. The guided probe retains its separate manual workflow.

## Rollback

Before switching defaults, leave the original default branch unchanged. After switching, restore master as default if needed; all original refs remain intact. Revert individual migration commits rather than rewrite history.
