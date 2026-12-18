# Contributing to the integration branch

Start from [branch policy](docs/BRANCHING.md) and [integration source pins](INTEGRATION.md). Keep changes narrowly scoped to the intended engine. Never modify the exact imported SDL3 subtree without a reviewed source update and manifest change. Preserve checks under NDEBUG and use deterministic fixtures rather than depending on physical hardware in CI.

For changes on `main` (the active branch), run the twenty-three portable suites documented in [unified-portable.yml](.github/workflows/unified-portable.yml), the version check in `scripts/check-unified-docs.py`, and the Windows x64/x86 SDK probes in [unified-beta-runtime.yml](.github/workflows/unified-beta-runtime.yml). Report the commit, test environment, commands, results, hardware limits and any changes of behavior. The [current physical checklist](unified/TEST_FR.md) is a separate acceptance step.

No stable merge, tag movement, publication or promotion based on a successful CI alone. Changes to live behavior require a reviewed rationale and regression tests; preserve archived recipe documents and review discussions.

## Real-hardware compatibility reports / Retours de compatibilité

No coding is required to contribute hardware test results. Use the [player feedback guide (FR)](docs/SIGNALER_UN_RESULTAT.md) and [community compatibility page](docs/compatibility/COMMUNITY_COMPATIBILITY.md) and its report form or pull request alternative. Report positive, negative and partial results, with the exact tested release and configuration. Do not publish raw gameplay logs or personal information.
