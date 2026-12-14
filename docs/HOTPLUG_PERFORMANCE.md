# 1.3.0 — performance review

## Verified baseline before this revision

The 1.2.0-RC1 (run [49303988963](https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49303988963)) and the validated 1.3.0-dev graphical revision a495a22 (run [49314029089](https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49314029089)) used the same synthetic 20,000-call service-time scenarios. Values below are mean / P99 in microseconds, not physical latency. These are separate hosted machines, not a paired comparison.

| Scenario | RC1 x64 | dev x64 | RC1 x86 | dev x86 |
|---|---:|---:|---:|---:|
| Legacy filtered unchanged | 0.060 / 0.100 | 0.066 / 0.100 | 0.068 / 0.100 | 0.092 / 0.200 |
| Multi filtered unchanged | 0.060 / 0.100 | 0.069 / 0.100 | 0.080 / 0.100 | 0.106 / 0.200 |
| Multi unfiltered unchanged | 0.088 / 0.100 | 0.101 / 0.200 | 0.101 / 0.100 | 0.143 / 0.200 |
| Multi filtered changed | 0.129 / 0.200 | 0.141 / 0.200 | 0.180 / 0.200 | 0.246 / 0.400 |
| Multi unfiltered changed | 0.155 / 0.200 | 0.173 / 0.200 | 0.200 / 0.300 | 0.293 / 0.400 |
| Multi next changed | 0.285 / 0.500 | 0.250 / 0.300 | 0.281 / 0.400 | 0.392 / 0.600 |
| Multi one present / three empty | 0.069 / 0.100 | 0.078 / 0.100 | 0.086 / 0.100 | 0.149 / 0.200 |

Both runs on both architectures had 20,128 active-slot polls and 1/1/1 empty-slot polls, including warmup. Additional bookkeeping may cost time; runner variation is visible even in direct mock XInput (x86 mean 0.026 vs 0.038 us). Do not attribute the entire difference to hotplug. These runs did not enable the autonomous worker.

## New benchmark

The compiled `hotplug_benchmark.exe` uses production engine code with an explicitly owned monitor (joined outside the loader lock). It compares legacy, multi call-driven and multi autonomous modes in the same process, with logging disabled and no controller writes.

- Fixed mock: one connected port, three empty, same synthetic packet change on each foreground read.
- Idle with a subscription; paced selected-device reads (up to 250/s); additional unfiltered multi-mode reads; idle after cancellation.
- Repeat idle subscribed and cancelled phases with real read-only XInput (hardware optional).
- Measure elapsed time, process CPU kernel+user time, percentage of one logical core, counted foreground/worker probes per slot, actual reads/s, mean/P50/P95/P99/max for successful and unsuccessful calls.
- All CPU percentages include the whole benchmark process, scheduling, and counter instrumentation; they are not isolated worker CPU. Very small CPU readings may be below accounting granularity. Sleep scheduling may reduce the actual read rate; no busy spin or timer resolution changes.
- CI measures two seconds per phase, no timing threshold. For local comparison run the same executable several times with longer windows, for example:

```powershell
.\hotplug_benchmark.exe --seconds 10 > hotplug-performance-local.txt
```

This does not load a chosen DLL, measure a game's frame latency, or certify USB/Bluetooth/Wine behavior. Real idle XInput measurement may depend on connected devices. Use the existing external-DLL diagnostic and later physical procedure for those questions.

## Conservative runtime optimization

Skip callback dispatch in legacy mode (no fixed devices can subscribe), and skip enqueueing confirmed transitions when no live subscriber exists. The topology bank still observes all polls; registration obtains a synchronized baseline. No change to active-read polling, queue limits, monitor interval, output routing or physical identity. Performance of the new revision and its full CI are pending. Review measured reports before any further optimization.

## Remaining audit

Inspect monitor lifetime and process termination assumptions, callback-provider lifetime, lock ordering, bounded queue overflow, and real Wine pinning. Autonomous mode remains explicit opt-in with process-lifetime module pin; no claim of general unload safety. Physical acceptance is deferred. Do not promote to stable until reviewed.
