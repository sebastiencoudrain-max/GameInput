# Development reference / Référence technique

> **Historical standalone GameInput2XInput reference.** For the unified runtime (main), see [unified/README.md](../../unified/README.md), [CONTRIBUTING.md](../../CONTRIBUTING.md) and the `unified-*` workflows; standalone 1.5.0 was later promoted stable.

This page is for maintainers and contributors; users should start with the [README](../../README.md) and [installation guides](../installation/INSTALLATION_LINUX_FR.md). Status as of 16 December 2026: stable 1.3.0; 1.5.0-RC1 published, physical acceptance pending; active development on `dev-1.5.0`.

## Build from source

Visual Studio 2022 Desktop development with C++, v143, Windows SDK and NuGet CLI. Run from Developer PowerShell at the repository root after switching to `dev-1.5.0`:

```powershell
$env:GAMEINPUT_SDK_INCLUDE = & ./scripts/prepare-gameinput-sdk.ps1 -Destination "$env:TEMP/gameinput-sdk-4.1.324"
msbuild backends/xinput/integration/gameinput2xinput.vcxproj /m /p:Configuration=Release /p:Platform=x64
msbuild backends/xinput/integration/gameinput2xinput.vcxproj /m /p:Configuration=Release /p:Platform=Win32
```

The pinned Microsoft.GameInput 4.1.324 SDK supplies archived v0/v1 headers at build time only; its runtime, libraries and redistributable are not linked or packaged. See [coverage and limitations](GAMEINPUT_V1.md). For older stable builds, select the exact stable tag and follow its own build instructions; the archived SDK preparation above is specific to the 1.5 branch. The intermediate developer artifact is named gameinput2xinput.dll; packaging copies it as gameinput.dll. Release builds use the configured static CRT. Do not distribute Debug builds.

## Technical index

| Topic | Reference |
|---|---|
| Release and branch policy | [BRANCHING.md](../BRANCHING.md) |
| Exact evidence and scope | [VALIDATION.md](../../VALIDATION.md), [COMPATIBILITY.md](../compatibility/COMPATIBILITY.md) |
| API/ABI coverage 1.5 | [GAMEINPUT_V1.md](GAMEINPUT_V1.md) |
| Multi-device architecture (historical milestones) | [MULTIDEVICE_ARCHITECTURE.md](MULTIDEVICE_ARCHITECTURE.md) |
| Configuration and logging | [CONFIGURATION_ROADMAP.md](../configuration/CONFIGURATION_ROADMAP.md), [user guide](../installation/GUIDE_UTILISATEUR.md) |
| Hotplug and benchmarks | [HOTPLUG_ROADMAP.md](HOTPLUG_ROADMAP.md), [HOTPLUG_PERFORMANCE.md](HOTPLUG_PERFORMANCE.md), [INPUT_LATENCY.md](INPUT_LATENCY.md) |
| Console and graphical diagnostics | [GAMEINPUT_TEST.md](../compatibility/GAMEINPUT_TEST.md), [GAMEINPUT_TEST_CENTER.md](../compatibility/GAMEINPUT_TEST_CENTER.md) |
| Historical audits | [1.2](../research/AUDIT_1.2.0.md), [1.3](../research/AUDIT_1.3.0.md), [pre-RC review](../research/PRE_RC_REVIEW.md) |
| History and planned versions | [CHANGELOG.md](../../CHANGELOG.md), [ROADMAP.md](https://github.com/sebastiencoudrain-max/gameinput2xinput/blob/dev-1.5.0/ROADMAP.md) (source repository) |

## Releases and evidence

[1.3.0 stable](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.3.0) is the maintainer-accepted RENNSPORT reference. [1.5.0-RC1](https://github.com/sebastiencoudrain-max/gameinput2xinput/releases/tag/v1.5.0-rc1) targets the tested candidate revision 6d94bf96389f2abaf70e95a548af5b7c8b416ac1. [Exact RC1 CI](https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49789024298) passed x86/x64 and published packages. Development builds are commit-specific pre-releases. The [compatibility register](../compatibility/COMPATIBILITY.md) distinguishes CI, physical reports and claims not independently tested. A newer development build does not replace the candidate being tested.

The CI builds both architectures, exercises deterministic and independent SDK clients, tests imports/exports, packages exact sources, tools, reports and SHA-256 manifests, and publishes only after all gates pass. CI artifacts may expire; the retention policy can remove superseded Release assets while retaining Git tags. Prefer published archives and record the exact revision.

Each separately installed game DLL may have an adjacent INI and log. Environment variables take precedence; restart after changes. Autonomous hotplug pins the module until process exit. The Test Center can inspect PE metadata, edit a local INI and display input without modifying a running game. Synthetic benchmarks and API service times are not physical input-to-display latency.

## Experimental branches

The branches are independent: [Steam Input](https://github.com/sebastiencoudrain-max/gameinput2xinput/tree/gameinput2steaminput), [HID diagnostics](https://github.com/sebastiencoudrain-max/gameinput2xinput/tree/gameinput2hid), [SDL3 research](https://github.com/sebastiencoudrain-max/gameinput2xinput/tree/gameinput2sdl3). No SDL3 backend is implemented in the standalone XInput DLL (the unified runtime on main has one). HID is a standalone diagnostic, not a game DLL or rumble driver. The experimental Steam Input adapter requires an existing initialized compatible interface; it does not demonstrate physical trigger effects. Refer to the branch-specific docs and never mix DLLs. Historical upstream 1.0.4 remains on [original](https://github.com/sebastiencoudrain-max/gameinput2xinput/tree/original); 1.1.0 and 1.2.0-RC1 are older releases, not the current recommendation.

The project is GPL-3.0; see [third-party notices](../../THIRD_PARTY_NOTICES.md).
