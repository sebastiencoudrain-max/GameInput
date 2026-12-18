# GameInput unified 0.1.1-rc.1 — maintenance candidate

Stable 0.1.0 remains the recommended version. This candidate isolates the published state and trace writer, moves topology logging out of the state lock, tests concurrent state/owner-loop and diagnostic formatting, and generates runtime/PE version metadata from `VERSION`. The existing log schema `rc5` and 64 MiB per-session cap remain; no automatic cleanup or rotation of historical logs is introduced. Partial writes stop further appends. XInput, SDL3, Hybrid, ABI v0/v1, experimental defaults and the provided INI are unchanged.

## Acceptance

Required: exact-revision portable sanitizer and Windows x86/x64 fixture/SDK gates; a physical regression test (see `TEST_FR.md`), especially reconnect, rumble, history, session retention and version identity. A CI pass is not certification of Windows hardware, other games or Proton distributions. Compare to stable 0.1.0 and roll back the game-local DLL and INI on regressions.

Remaining hardening: long concurrent Windows façade stress and measured latency before further optimization. No new HID/Steam Input backend or ABI coverage is claimed.
