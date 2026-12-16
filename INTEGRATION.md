# Gameinput — integration branch / branche d'intégration

**Experimental convergence branch, no unified DLL yet.** The XInput engine and SDL3 engine currently build and run separately. Do not mix or overwrite their DLLs. No production release is created from this branch.

This branch is the shared development laboratory for the future multi-backend GameInput runtime. The specialized branches remain independently maintained:

| Engine | Source branch | Imported revision | Location |
|---|---|---|---|
| XInput | dev-1.5.0 | `1ef8bf45e18ff299cd0c488f22e428a64133a00f` | repository root |
| SDL3 | gameinput2sdl3 | `552f604f745a11077216295469ddc0bf8f51cd5f` (POC 0.4.0) | backends/sdl3 |

Both source commits are parents of the integration bootstrap. The complete SDL3 tree is imported unchanged under backends/sdl3, including historical files; only sdl3_poc is built for the SDL3 POC, not its inherited XInput references. The root XInput source remains the development baseline. The pinned origins and tree hashes are in UPSTREAM_SOURCES.json. Integration-specific workflows replace release-oriented workflows here only.

## Parallel CI / compilation en parallèle

- **Gameinput integration - XInput**: existing XInput development build/test pipeline x86/x64, including SDK ABI, callbacks, history, tests and tools. Artifacts prefixed gameinput-integration-xinput.
- **Gameinput integration - SDL3**: existing SDL3 POC 0.4 build/test pipeline x86/x64, standalone diagnostic and opt-in laboratory DLL, official SDK v0/v1 probes. The artifact name identifies SDL3. Build paths stay isolated.
- Each workflow uses contents: read. No release publication, tag creation or retention action on this branch. Existing stable and RC releases are unaffected.
- The verification script checks the exact pinned SDL3 subtree. Updating upstream requires a reviewed subtree revision and manifest update together. No automatic root merge or unreviewed subtree change.

## Convergence roadmap / roadmap

1. Preserve and test both engines independently in their own branches and here.
2. Extract shared value/backend contract and adapt XInput to the same API as SDL3; keep existing APIs and regression tests.
3. Build one GameInput COM façade with exclusive INI selection. Load SDL3 only when required, preserving XInput operation without SDL3.dll.
4. Add auto startup fallback with explicit diagnostics; no hot switch by default.
5. Develop hybrid ownership and duplicate detection only with confirmed device correlation; route inputs and outputs through one owner per physical device. No inferred identity from VID/PID or slot alone.
6. Controlled hot switch, state neutralization, cancellation, generation changes, stress and physical Windows/Proton/RENNSPORT tests.

SDL3 POC 0.4 is opt-in laboratory use; callbacks/history/game-process lifecycle remain incomplete. No physical or combined-runtime compatibility is assumed. The future version name is not committed; this branch is named exactly Gameinput.

## Updating the integration branch

Develop XInput features on dev-1.5.0 (or its next dedicated dev branch) and SDL3 features on gameinput2sdl3. Verify their own CI. Integrate reviewed changes into Gameinput in a separate commit. XInput changes are applied to the root and checked for conflicts in integration files; SDL3 is imported as an exact subtree at a verified upstream revision. Update UPSTREAM_SOURCES.json and tests, rerun both CI pipelines. Do not merge integration back into stable or overwrite release branches during research. Keep integration-specific common code outside the pinned SDL3 subtree until a reviewed upstream update.
