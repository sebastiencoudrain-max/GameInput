# Input latency / Mesures de latence

## What the tests measure

1. **Synthetic service time (CI):** production C++ implementation with injected XInput functions, compiled /O2 /MT, 128 warmup calls and 20,000 measured operations per case. Includes timer cost, software polling, conversion, allocation/history and synchronization as applicable. Compares legacy, filtered and unfiltered multi-mode, changed/unchanged input, GetNextReading and empty slots. This is not a measurement of the actual XInput driver or physical controller. The test verifies returned data; timing is informational on shared runners. Reports: input-latency-x86/x64 and input-latency.txt in DLL archives.
2. **Real API service time (local):** the tool times XInputGetState directly, or GetCurrentReading + GetGamepadState + sequence/timestamp + Release on a selected DLL. QPC microseconds, 128 warmup calls, separate successful/unavailable samples; mean, median p50, p95, p99, max. No sleep in benchmark loop. Ctrl+C interrupts. Timer overhead is included; direct and wrapper calls are separate runs with different work, so their difference is an approximate service-cost comparison, not a physical lag estimate.
3. **Physical button-to-display lag:** requires a real controller, game and display. Neither XInput packet numbers nor this DLL's observation timestamps provide a physical button-press timestamp. A camera/trigger measurement is necessary.

## Windows cmd — actual API test

Extract the new diagnostic executable and trusted matching DLL into test directories. Use identical hardware and runner, one controller first. Confirm the slot with --list. Disable DLL logging for baseline.

```bat
set GAMEINPUT2XINPUT_LOG=0
set GAMEINPUT2XINPUT_MULTIPAD=0
gameinput_test.exe --xinput-latency 0 20000
gameinput_test.exe "C:\Test\1.1.0\gameinput.dll" --latency 1 20000
gameinput_test.exe "C:\Test\1.2.0\gameinput.dll" --latency 1 20000
set GAMEINPUT2XINPUT_MULTIPAD=1
gameinput_test.exe "C:\Test\1.2.0\gameinput.dll" --latency 1 20000
gameinput_test.exe "C:\Test\1.2.0\gameinput.dll" --latency 0 20000
```

Device 0 means unfiltered GameInput in multi mode, NOT XInput slot 0. Device 1 is the first enumerated GameInput device. Direct XInput command uses zero-based slots. No successful readings means unavailable hardware or unsupported API, not zero lag. Keep output via redirection to separate report files. Repeat at least five times, with stable idle state and with controller activity, alternate test order, use same architecture and power settings. Test with 1/2/4 controllers and USB vs Bluetooth. Inspect p95/p99 and successful count; don't subtract percentile distributions as if paired measurements. A 60 Hz frame lasts 16.67 ms, but an API call is only one part of a frame.

## Batocera / Wine

Use the same established runner and test prefix for every executable; examples for ordinary Wine only (replace path to runner and DLL as appropriate):

```sh
export GAMEINPUT2XINPUT_LOG=0
export GAMEINPUT2XINPUT_MULTIPAD=0
wine gameinput_test.exe --xinput-latency 0 20000
wine gameinput_test.exe 'Z:\path\stable\gameinput.dll' --latency 1 20000
wine gameinput_test.exe 'Z:\path\dev\gameinput.dll' --latency 1 20000
GAMEINPUT2XINPUT_MULTIPAD=1 wine gameinput_test.exe 'Z:\path\dev\gameinput.dll' --latency 0 20000
```

Do not replace a Proton runner with unrelated Wine for comparison. No game injection, rumble, or prefix reset is needed. A saturated benchmark can behave differently from a game polling once per frame. Use --stream with a fixed delay to examine observed input sequence changes during actual manual button presses; this does not establish physical input lag.

## Controlled physical test / Recette physique

Use a high-speed camera (e.g. 240 fps, 4.17 ms per frame) filming both the actual button actuation and a screen response, or a synchronized electronic trigger and optical sensor for higher precision. A button's visible motion may differ from its electrical actuation point. Choose the same predictable visual response, camera framing, game scene, refresh rate, VSync/frame cap, resolution, runner and controller. Alternate DLLs in repeated blocks, at least 30 presses per configuration; record frame difference from actuation to first visible response, median, p95 and frame-resolution uncertainty. Record USB/Bluetooth, controller model, device count, game version, commit, display and settings. Compare native/direct XInput if a comparable game or test application is available. The result includes device, transport, OS, game, rendering and display; it is not solely DLL overhead. Do not claim sub-frame precision with ordinary video. No physical measurements have yet been supplied.

## Local synthetic build

```bat
cl /nologo /EHsc /std:c++14 /MT /O2 tests\backends\xinput\input_latency_benchmark.cpp /Fe:input_latency_benchmark.exe /link xinput.lib
input_latency_benchmark.exe > input-latency.txt
```

Tests do not send vibrations. No timing target is asserted until a reproducible baseline is collected.

The compiled synthetic benchmark is also supplied in the development pre-release tools-only archives and complete DLL packages. It measures the implementation compiled into that executable, not an external DLL; use gameinput_test.exe --latency to measure a chosen DLL. Verify the source revision and hashes before comparing.

## First CI baseline and optimization

Run 49291960732: x64 synthetic mean 0.102 us (four-slot unchanged), 0.286 us (next changed); x86 0.126 and 0.356 us. Unsuccessful actual no-controller scans averaged 77.424 us x64 / 73.014 us x86. These are different workloads; do not compare the mock numbers to physical lag. The first optimization throttles known-empty slots for unfiltered reads only (100 ms retry), with no intentional throttle for connected devices. Benchmark now reports actual mock poll counts including warmup; deterministic tests verify the retry policy independently of timing noise.

## Optimization CI result

Run 49296527673 passed. Both x86 and x64 reported 20,128 active-slot polls (including warmup) and only one probe of each of the three empty slots. The actual all-unavailable real API test (100 unsuccessful calls, after warmup) averaged 0.101 us x86 and 0.076 us x64, compared with 73.014/77.424 us before throttling. This is the cached empty-port path, not physical input latency. Synthetic changed next-reading mean was 0.496 us x86 / 0.311 us x64. Hosted runner noise and additional bookkeeping preclude claiming a universal speedup for connected devices.

The subsequent lock-scope revision 20aba04 passed run 49300823885. See [PRE_RC_REVIEW.md](../research/PRE_RC_REVIEW.md) for mean/P99 comparisons with 0a77c7f. Measurements from different hosted machines are informational only.

## 1.3.0 hotplug performance

See [HOTPLUG_PERFORMANCE.md](HOTPLUG_PERFORMANCE.md) for verified RC1/dev baseline comparison and the new three-mode benchmark. Compiled packages include hotplug_benchmark.exe and hotplug-performance.txt after CI passes. The benchmark measures process CPU and API service time, not physical input lag.
