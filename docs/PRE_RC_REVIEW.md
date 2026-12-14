# 1.2.0 — scoped pre-RC non-regression review

Baseline stable v1.1.0 remains unchanged. Previous dev revision 20aba04 passed [run 49300823885](https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49300823885) on both architectures, including 200,000 snapshot acquisitions, 140,000 mixed operations and dependency audit; the graphical pre-release also published successfully. This revision changes the diagnostic artwork and verification/packaging, not the DLL C++ runtime.

| Gate | Evidence / status |
|---|---|
| ABI declaration | gameinput.h blob is identical to stable (61df6a8df861a151b71cfe77463240c98b38e155); CI now checks it explicitly. |
| PE architecture and exports | New audit verifies DLL bitness, required GameInputCreate, only allowed x86 stdcall alias and no accidental public test exports. New CI pending. |
| DLL imports | Previous exact KERNEL32/XINPUT1_4 allowlist passed; unchanged gate. GDI+ only linked to test center. |
| Legacy API | Default mode, legacy virtual device, same API header and export; smoke and mocked input tests passed. Physical equivalence not assumed. |
| Multi API | Four logical devices, reference counted snapshots, bounded journal, error and empty-slot tests passed. No persistent callbacks or native full history. |
| Memory and contention | Previous stress checks passed with bounded retained objects and teardown. No exhaustive sanitizer or full COM-lifetime guarantee. |
| Performance | Synthetic baseline and after changes reviewed below. No hard thresholds on shared CI. |
| Visual tool | New anti-aliased vector panel, deterministic PNG rendering and demo window smoke. Human visual review and Wine compatibility remain pending. |
| Publication | Pre-release with checksums, source commit, complete/tools-only packages. Stable Latest not changed. |
| Physical acceptance | Deferred by maintainer: actual multiple controllers, reconnect/rumble, game compatibility and physical lag. |

## Comparative synthetic measurements (microseconds, mean / P99)

Same benchmark scenarios, separate hosted machines (not paired or physical measurements).

| Scenario | x86 baseline 0a77c7f | x86 20aba04 | x64 baseline 0a77c7f | x64 20aba04 |
|---|---:|---:|---:|---:|
| Legacy filtered unchanged | 0.093 / 0.100 | 0.106 / 0.200 | 0.079 / 0.100 | 0.076 / 0.100 |
| Multi filtered unchanged | 0.110 / 0.200 | 0.096 / 0.200 | 0.080 / 0.100 | 0.075 / 0.100 |
| Multi global unchanged | 0.126 / 0.200 | 0.132 / 0.200 | 0.102 / 0.200 | 0.114 / 0.200 |
| Multi global changed | 0.247 / 0.300 | 0.261 / 0.400 | 0.201 / 0.300 | 0.210 / 0.300 |
| Multi next changed | 0.356 / 0.400 | 0.381 / 0.600 | 0.286 / 0.400 | 0.305 / 0.400 |

The active path remains sub-microsecond in this synthetic sample; the small differences do not establish statistically significant regressions or gains. Empty-port polling remains 20,128 active calls and one per empty slot (deterministic regression checked). No claim of physical input lag. Check the actual release notes and CI results before naming an RC1; no stable promotion is part of this review. A04 physical identity, full COM, hotplug and more complete GameInput semantics remain separate milestones.


First graphical build 765cb58 compiled and rendered the controller panel in CI; the x86 export report showed the expected two names. The new PowerShell parser initially failed because it joined dumpbin lines with a literal backslash-n; corrected to real newlines, and added a count check against the actual function/name counts (also rejects anonymous exports). This is a tooling fix; no DLL engine changes.

The subsequent 1cd1e12 run (49302569395) compiled both architectures and the refined controller panel, but failed the PowerShell syntax check in the export audit. Actual dumpbin reports from 765cb58 show one x64 export (GameInputCreate) and two x86 names (GameInputCreate and _GameInputCreate@4), with matching function/name counts. RC1 rewrites the parser rather than patching it again, checks each line and exact export set/count, compares the committed header blob and checks for working-tree changes. RC1 publication remains blocked until both architectures pass all gates. No runtime engine change since 20aba04.
