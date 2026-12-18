# GameInput unified 1.1.0-rc.1 — dispatcher candidate

This community DLL is a partial GameInput v0/v1 compatibility implementation, not Microsoft GameInput. **Stable 1.0.0 remains the recommended release.** This candidate adds a single API surface, `IGameInput::CreateDispatcher` (v0 and v1), after a third-party technical report showed Baldur's Gate 3 (Microsoft Store build) dereferencing the dispatcher it requests.

## Behaviour

- `CreateDispatcher` returns a real `IGameInputDispatcher` (v0 and v1 identities, COM reference counting) instead of `E_NOTIMPL`.
- `Dispatch(quota)` returns `false` immediately ("no work remaining"); the quota is ignored.
- `OpenWaitHandle` returns a caller-owned duplicate of a manual-reset event that is never signaled.
- Rationale: the unified runtime already performs polling, history and callback delivery on its own serialized owner thread, so there is never queued dispatcher work. **Callbacks are not moved to the thread that calls `Dispatch`.** A game relying on dispatcher-thread affinity for its callbacks may still need further work; report it.
- Evidence: an additive log line `dispatcher created_v0=… created_v1=… create_failures=… dispatch_calls=… wait_handles=… wait_failures=… queued_work=0 callbacks=owner_thread final=…`, written only if a game created a dispatcher, plus `dispatcher created api=…` for the first creations. The former `api_gap` entries `v0_create_dispatcher`/`v1_create_dispatcher` are no longer emitted.

Unchanged: XInput, SDL3, Hybrid, rumble defaults, INI, other API coverage, backend pins.

## Install

Same as 1.0.0: choose x64/x86 to match the actual executable, back up existing files, copy `gameinput.dll`, `SDL3.dll` and `gameinput.ini` beside it, and in Steam use **`WINEDLLOVERRIDES="gameinput=n,b" %command%`**. See `INSTALL.md` inside the ZIP.

## Acceptance

Required before any promotion: green CI for the exact revision (portable sanitizer suites including the new dispatcher suite, Windows x86/x64 SDK v0/v1 dispatcher contract and concurrent stress), then a physical non-regression on RENNSPORT/Batocera 44/Proton. Baldur's Gate 3 has **not** been tested with this DLL; the third-party report also lists blockers unrelated to GameInput (Crashpad helper, XGameRuntime save initialisation) that this DLL cannot fix. CI is not a physical certification.
