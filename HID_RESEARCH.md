# Direct HID research / Recherche HID directe

This branch is separate from the 1.1.0 release and from the Steam Input and SDL3 experiments. The base compatibility DLL is unchanged. The diagnostic executable is optional and is never loaded into a game.

## First milestone: visibility and identity

Build the probe in a matching Visual Studio 2022 Developer Command Prompt:

```bat
cl /nologo /EHsc /std:c++14 /MT /W4 tools\hid_probe.cpp /Fe:hid_probe.exe /link setupapi.lib hid.lib
hid_probe.exe
```

On Batocera, run the matching Windows executable in a compatible Wine/Proton environment. Compare USB and Bluetooth results with the Linux host's device inventory (e.g. lsusb and /sys/class/hidraw). A device may be visible through XInput without exposing a usable Windows HID interface. Zero devices on a hosted CI runner is normal.

The probe reports VID/PID, HID usage and input/output/feature report lengths for accessible generic-desktop gamepad, joystick and multi-axis collections. It opens interfaces with zero requested access and shared read/write, queries descriptors/capabilities and closes them. It does not disclose device paths or serial numbers, send feature/output reports, claim exclusive access, inject code or change permissions.

## Research stages

1. Compare Windows and Wine HID visibility for supported Xbox USB and Bluetooth models; record exact device/transport and driver.
2. Establish reliable mapping from the XInput slot to a physical HID device. VID/PID alone is insufficient when multiple identical devices are attached. Never guess which controller receives an output command.
3. Identify device- and transport-specific output report formats using verified documentation or appropriately licensed reference implementations; validate report ID, length and supported capabilities. A nonzero output report length does not prove trigger rumble support.
4. Only after identity and protocol validation, develop a separate opt-in output prototype with bounded intensities, safe stop, disconnect handling, no concurrent writers and fallback to classic XInput. Test outside games before integration.
5. Compare against SDL3's rumble APIs, especially under Wine. Prefer a supported higher-level backend if it provides the required effects. No Wine/HID changes are assumed necessary.

## References

- X1nput (MIT): https://github.com/araghon007/X1nput — research reference only; no source imported and no DLL injection used.
- Windows HID API: https://learn.microsoft.com/en-us/windows-hardware/drivers/hid/
- GameInput2XInput discussion: https://github.com/andrew-ld/gameinput2xinput/issues/4

## Current limitations

This milestone only inventories HID metadata. It does not implement direct trigger vibration, Windows-to-Linux HID transport, or device-slot association. A successful CI run proves compilation and the enumeration path on the runner, not hardware compatibility. No merge into dev is planned without explicit review and hardware validation.

## Correlation tester 0.1 — independent research milestone (2026-12-14)

The maintainer paused 1.4.0 development to investigate physical identity first. No GameInput DLL, profile engine, master, dev or maintenance branch changes are included. The new `hid_correlation_tester.exe` is a standalone native GUI, alongside the existing SetupAPI metadata-only `hid_probe.exe`.

### Windows 11 / procédure de test

1. Extract the x64 research archive (x86 also available for 32-bit test environments). Launch `hid_correlation_tester.exe` normally; no administrator access required. Do not copy it into a game or install a driver.
2. Connect one controller at a time initially. Check XInput slots 0–3 and their extended VID/PID/version and Raw Input HID collections. Metadata from ordinal 108 is optional and undocumented; zeros or errors are not fabricated IDs. SetupAPI enriches Raw Input entries with matching interface paths, optional product, serial and ContainerID. A model candidate is not a physical match. The legacy probe separately lists accessible SetupAPI gamepad collections even if Raw Input does not expose them.
3. Select a connected slot, release all buttons, click **Start 15s capture**, then slowly press and release one face button (A/B/X/Y) 5–6 times, with pauses of roughly half a second, on that controller only. Keep the tool in the foreground. Finish manually or let the timer finish. If the first HID report is a press, it initializes the baseline instead of being counted as an edge.
4. Review the provisional result: paired press/release transitions within 100 ms of receipt, at least three of each, at least 80% coverage of the longer trace. Idle states never count. Multiple qualifying HID collections or multiple qualifying XInput slots are ambiguous. Coverage is not a statistical confidence probability. Do not use a provisional match to route any output or load a profile. No matching VID/PID is required for temporal evidence; differences are displayed explicitly.
5. Repeat with all controllers connected, especially two identical models. Disconnect/reconnect or change USB port, repeat capture and compare ContainerID/path/serial and slot changes. Inventory/topology changes invalidate traces. A slot may be reassigned without an observed disconnect, so repeated observations remain necessary. HID paths and serials may identify hardware; redact them before sharing if appropriate. Copy the report from the selectable text area. There is no network upload or persistent profile assignment.

### Scope and limitations

Raw Input is registered only for generic desktop joystick, gamepad and multi-axis collections, foreground only, no keyboard/mouse capture. Read-only metadata opens use zero desired access. Button decoder supports standard button usage page 0x09 on one report ID; other descriptors are shown as unsupported. It compares aggregate pressed/released edges rather than button mapping, analog axes or hardware timestamps; identical simultaneous actions can be ambiguous and unrelated actions may coincidentally correlate. No claim of unique persistent physical identity. No HID output, force feedback, XInputSetState, driver installation or game injection. No registry or permission changes.

Under Wine/Proton run as a separate Windows executable in a compatible runner/prefix. Compare actual visibility with Windows results. Raw Input and optional ordinal 108 may expose virtualized or incomplete identities; no assumptions about Linux path/serial persistence. Batocera acceptance requires actual tests.

Build from a VS 2022 developer prompt:

```bat
cl /nologo /EHsc /std:c++14 /MT /W4 /O2 /DUNICODE /D_UNICODE tools\hid_correlation_tester.cpp /Fe:hid_correlation_tester.exe /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib setupapi.lib hid.lib xinput.lib ole32.lib
```

CI compiles both architectures, tests bounded synthetic temporal matching, ambiguity and idle rejection, then opens and closes the GUI via `--smoke`. This does not substitute for physical button events. The experimental release packages both tools, source and checksums; no stable promotion. Next milestone after results: richer metadata (including independent SetupAPI-only inventory), per-button and analog correlation with descriptor-aware normalization, reconnect tracking and repeatable hardware evidence. No 1.4 integration until identification behavior is assessed.

References for the experimental APIs (no third-party implementation copied): Microsoft Raw Input overview and Device ContainerId property; SDL XInput ordinal 108 usage; Wine xinput.h extended layout and implementation.


## Correlation tester 0.1.1 — automatic session log for arcade cabinets

No keyboard, clipboard, developer tools or manual export is required to collect the results. Each launch creates a new UTF-8 log beside the executable (not in the current working directory or a Wine prefix), named `hid-correlation-YYYY-MM-DD_HH-MM-SS.mmm-PID-N.log`. The app shows the absolute Windows path or a write error. Startup inventory, refreshes, detected XInput topology changes, HID arrival/removal rescans, capture starts, rejections/cancellations, final capture results and orderly exit are saved automatically. **Save snapshot** adds an on-demand snapshot. Records include local time, architecture, detected Wine version when available, selected slot, complete device inventory and correlation evidence. Records are flushed after each event; the logger does not write every input poll. Maximum file size is 8 MiB per session; existing logs are never overwritten. There is no network upload. Logs may contain device paths, serials and container IDs; share them only as appropriate.

### Batocera: récupérer le journal depuis un autre PC

1. Replace only `hid_correlation_tester.exe` in the existing portable `.pc` folder, and launch the app normally from EmulationStation with the same Proton configuration.
2. Launch with the cabinet controllers connected. Run the desired captures and reconnect tests. Each inventory and result is saved automatically, including unsuccessful matches.
3. Exit the app normally. Retrieve the `hid-correlation-*.log` file(s) in the same folder as the executable via the Batocera SMB share or SSH/SFTP. For the example folder `/userdata/roms/windows/HID Correlation Tester.pc/`, use `\\BATOCERA\share\roms\windows\HID Correlation Tester.pc\` from Windows, substituting the actual host or IP if necessary.
4. Send the log rather than copying on-screen text. If testing across a reboot, keep both session logs. No installation or changes to the game DLL are required.

The executable directory must be writable. A read-only folder or a failed flush is reported visibly in the GUI; no silent fallback to a hidden directory. The GUI remains usable if logging fails. A forced kill may omit the final exit record but completed flushed records remain available. Hosted CI validates that the smoke run actually writes and closes a session log; hardware/Wine persistence must still be checked on the cabinet.

## Research 0.2.0 — automatic all-slot capture and reassignment (2026-12-14)

Physical cabinet feedback (Wine 11.0, x64, 0.1.1): one provisional match with 19/20 transitions (95% coverage), another capture with insufficient evidence, and later rejections caused by a persistently pressed XInput slot. VID/PID were shared; revisions 0114 and 1130 differentiated groups. ContainerID unavailable; serial-like strings were reused across revisions, so they are not trusted as persistent IDs. The cabinet runs its existing bluetooth_priority reassignment service; rapid topology churn may be related, not established causally. Keep the service enabled in normal testing; a controlled comparison with it disabled is optional. Do not change the service or stable DLL.

Launch and tap/release a face button slowly 6 times. Auto capture is enabled by default and starts on an observed aggregate transition; all four slots and all supported HID collections are evaluated in a 15-second window. Finish ends a capture early, Start permits manual capture, uncheck Auto capture to disable automatic starts. Wait for the result then test another controller. A held button elsewhere no longer vetoes capture. Only mutually unique qualified pairs are provisional; ties remain ambiguous. VID/PID/revision is a hint, not a filter or identity. Logs include changed XInput masks and active HID button usages with relative receipt times, full pair evidence, and held-mask warnings (not proof of a stuck button). The algorithm still uses aggregate button edges, not per-button mapping or analog correlation. The first HID report may establish baseline only. A 750 ms quiet period after detected HID/XInput changes coalesces reassignment bursts; current capture is invalidated, inventory refreshed and auto capture rearmed. Metadata is rechecked once per second; packet rollback also invalidates. Identical silent reassignment remains undetectable. No physical profiles are saved or applied. Linux-native identity comparison and richer visuals remain future work.

For Batocera: replace the executable, leave bluetooth_priority running, wait until inventory settles, test one controller at a time, then connect/disconnect a Bluetooth controller and repeat. Retrieve session logs beside the EXE via SMB. No copy/paste, manual slot selection, root access or service changes needed. CI covers pure matching and debounce plus GUI/log smoke, not real hardware.

### Optional native snapshot

The package includes `tools/batocera_hid_inventory.sh`. On Batocera, from SSH, run `sh "/userdata/roms/windows/HID Correlation Tester.pc/tools/batocera_hid_inventory.sh" > "/userdata/roms/windows/HID Correlation Tester.pc/native-inventory.log"` if the package is extracted with its tools directory. It only reads game-controller udev/sysfs metadata and joystick aliases, and lists matching process candidates; it does not stop or change bluetooth_priority. Repeat after changing controller order with distinct output filenames. Native IDs may contain serials/addresses; review before sharing. Linux inventory is a separate observation, not an automatic HID/XInput identity mapping. A warning flags the specific synthetic-looking serial pattern observed on Wine 11.0; it is a heuristic, not a universal rule.

## Research 0.3.0 — separate interfaces, button evidence and topology epochs

Physical 0.2.0 feedback on Batocera/Wine 11.0: completed matches 15/16 (93%) and 27/28 (96%); a later capture had 38 HID transitions with zero XInput transitions; a window-close capture contained 29/30 (96%) aggregate evidence but was not completed. Final inventory: two XInput slots, four HID collections, epoch 14, 42 topology notifications. Some non-IG HID paths exposed ContainerIDs, unlike the observed IG paths. This does not establish a general IG rule or physical identity. The cabinet runs bluetooth_priority; leave it running for normal tests. No causal attribution or service changes.

0.3 learns individual button correspondences from timing, without assuming matching usage numbers. A first changed-state observation is a baseline; at least three matching presses and releases and 80% coverage remain required. An aggregate-qualified pair OR a unique button correspondence can qualify, but all candidate pairs compete in both directions; ambiguous chords cannot alone establish a device match. Button labels are experimental and only observed, never a permanent mapping. Analog correlation is deferred. HID-only activity is a capture classification (not a permanent capability claim); captures are permitted even without any XInput slots. Idle is distinct from unmatched activity. A close during capture now saves a partial diagnostic evaluation, not a completed match in history. Captures spanning topology changes remain rejected.

Adaptive quiet interval starts at 750 ms, grows by 250 ms per burst event up to 3 s, then requires two matching inventory snapshots separated by at least 500 ms. Periodic idle HID inventory audit detects missed notifications. No capture is accepted while settling. A bounded history (32 observations) records completed provisional associations with epoch, path and ContainerID; old entries are historical only and never restored as live mappings. Linux-native inventory script remains optional; automatic Linux-to-Windows identity matching and graphical controller diagrams are not implemented. No profiles, vibrations or stable DLL modifications. Logs are still local, contain identifying paths and IDs, and should be reviewed before sharing.

Test: launch from EmulationStation, wait for inventory ready, tap A six times, then B six times in a separate capture, repeat on each controller. Also test a held unrelated button and a Bluetooth connect/disconnect. If a device appears only through HID, test it anyway; the log should explicitly classify its activity. Keep logs from before and after a reboot for later analysis. If needed, use the existing optional native inventory script. CI tests synthetic individual button inference, chords, competing devices, HID-only classification, adaptive quiet interval and bounded history; hosted smoke verifies log markers, not physical input.

Before completing a capture the tester rechecks XInput and enumerates HID again; a changed final inventory cancels the result. This additional check does not guarantee detection of an unobserved, identical reassignment. Synthetic regression cases reproduce the transition counts reported on 0.2.0 (15/16, 27/28, 38 HID-only), not the original hardware timing or serial identifiers.

## Research 0.4.0 — direct HID analog observation and Bluetooth hotplug

Maintainer reports that Bluetooth controllers are correctly exposed through XInput if connected before application launch, but may be HID-only if connected afterward. The 0.3.0 physical session found two provisional matches (23/24 and 19/20, both 95%), independent A/B button evidence and a third HID-only capture (17 transitions, zero XInput). This is a startup-versus-hotplug observation, not proof of cause. Keep bluetooth_priority enabled for normal cabinet tests; optional controlled comparison with the service disabled remains useful. No service changes, no GameInput DLL changes.

The standalone tester now enumerates absolute Generic Desktop HID value fields 0x30..0x39 (including hat separately), bounded to 32 fields per collection, and reads them using HidP_GetUsageValue with descriptor report ID, link collection, bit size and logical min/max. Signed values are extended according to the descriptor. Invalid/null/out-of-range values are not clamped into valid readings. Unsupported fields are not silently treated as axes. This is a subset: vendor-specific values, arrays, relative values, complex duplicate collections and unusual descriptors may be unsupported. Button decoding remains independent. XInput LX/LY/RX/RY/LT/RT and HID values are displayed independently in a compact live panel with text bars; no assumed HID-to-XInput semantic mapping.

Capture can start on analog movement or button activity. The 15-second window samples on a common ~50 ms grid (max 320), logs descriptor limits, decoded report count, observed normalized range, first/last sampled value and movement, and offers provisional axis candidates based on correlated changes, including inversion. HID observations older than 250 ms are excluded rather than filled with invented samples; this can reduce evidence on change-only devices. Idle and ambiguous axes do not qualify. Hat is not correlated as a continuous axis. Analog matches are diagnostic only and never establish device identity or switch backends; button matching and topology safeguards remain. No automatic calibration/dead-zone measurement, rumble, output reports, virtual controller or game integration. The live bars are a basic diagnostic, not yet a full controller drawing.

Suggested cabinet test: connect Bluetooth before launch, run the app, move one stick axis left/right repeatedly (then another capture up/down), then press/release LT or RT repeatedly in separate captures. Test both sticks, triggers, D-pad and A/B, one control at a time; wait for inventory/capture completion. Close, launch with Bluetooth off, connect after launch and repeat. Share both logs, label controller model and connection sequence. A HID-only device with observed button and axis movement is evidence for a potential future read-only HID backend, not proof that every control works or that a game can use it. If automatic start does not trigger on slow movement, use Start all slots. Native inventory script remains optional.

## Research 0.4.1 — descriptor and hotplug investigation

The 0.4.0 cabinet logs (14 December 2026) show 24/24 matched button transitions on revision 1130 connected at startup; only a hat value field was accepted and no valid analog HID value was decoded. A second session lost all Raw Input and XInput collections after a burst of 10 notifications and stayed empty for at least 32 seconds. These observations do not identify the cause. The maintainer reports Bluetooth hotplug issues with bluetooth_priority running.

This diagnostic release records the reported input value/button capabilities (up to 256 each) and explicit rejection reasons, HidP status codes, report lengths, signed/unsigned logical bounds, and bounded changed raw reports (64 samples per collection per inventory epoch, up to 128 bytes each). Raw game-controller reports may reveal input activity; review logs before sharing. Keyboard/mouse reports are not collected. The hat null state is distinguished from an invalid read when the descriptor advertises null. Unsigned 32-bit logical maximum recovery is supported; other rejected descriptor forms remain untrusted. No inferred byte offsets or guessed axis mapping. DirectInput and independent SetupAPI game collection enumeration run at startup/settled inventories and periodically when idle, without acquiring devices or sending output. These inventories are observations, not proof of working input. Empty inventory audits are logged roughly every 5–6 seconds at idle; repeated empty snapshots alone cannot fix hotplug. Topology trace records bounded notification reasons and slot statuses. Linux native inventory remains a separate optional script. No service modifications, no DLL/runtime integration, no virtual controller.

Test with Bluetooth connected before launch and then after launch. In each session move each stick axis and trigger separately, press A/B and D-pad, allow at least 30 seconds if devices disappear, then close and retrieve the two logs. Keep bluetooth_priority active. If possible capture the optional native inventory separately before/after the hotplug (do not change the service). The additional data should reveal whether descriptors omit axes, decoder rejects them, or an alternate enumeration path sees controllers after disappearance. Full native/DirectInput input capture and automatic recovery remain future work.

Raw sample retention preserves the first 32 and most recent 32 changed reports per collection and epoch; truncated reports and original last report length are counted. Because DirectInput initialization can itself affect the Wine input stack, an optional `--no-directinput` command line disables the supplementary DirectInput enumeration while retaining SetupAPI and the other diagnostics. Use it in a separate comparison run if the observed hotplug behavior changes with this version. The probe does not acquire a DirectInput device.

## Research 0.4.2 — offline simulation and log replay

No physical controller is required. Launch `hid_correlation_tester.exe --demo` (alias `--simulate`) to open a separate offline window with scenario selection, Run scenario and Open log. It does not initialize XInput, Raw Input, DirectInput or SetupAPI, does not create virtual controllers, and does not change the live tester or game DLL. Scenario data is synthetic, explicitly labeled. Normal, HID-only, duplicate candidates, reassignment, disappearance and continuously held unrelated button on the active pair (no aggregate edges, independent button transitions) scenarios use the same portable correlation functions as the live tester. The reassignment/disappearance scenarios are independent capture snapshots plus synthetic cancellation counts; they do not simulate the full Windows message loop or the actual bluetooth_priority service. Full timed topology simulation is deferred.

Command-line companion `hid_replay.exe --simulate duplicates` or `hid_replay.exe --replay session.log` prints a report. On Linux, compile the portable CLI directly from source: `g++ -std=c++14 -O2 tools/hid_replay.cpp -o hid_replay` then `./hid_replay --replay /path/to/session.log`. Under UMU use `WINEPREFIX="$HOME/GameInputLab/prefix" GAMEID=umu-default PROTONPATH=GE-Proton umu-run ./hid_correlation_tester.exe --demo`. For offline GUI only, a separate prefix is optional. No physical input required. Open log reads existing files without modifying or uploading them.

Parser accepts result blocks with the 0.2–0.4.x changed-state format; ignores repeated session-close snapshots and skips partial/cancelled captures. Reconstructs aggregate edges from changed states and recorded aggregate counts (first edge inferred only when count permits); mismatches disable affected aggregate evidence, individual button evidence uses existing first-state baseline logic. No analog timeline exists in older logs; analog replay and exact physical timing are not claimed. A replay report is not a new hardware test. Bounds: 8 MiB input, 128 captures, 128 HID collections, 128 state changes per trace, 64 active usages. Malformed/oversized input is rejected or affected capture skipped. Result blocks without the normal snapshot footer and 0.1.x blocks without changed-state events are explicitly skipped. A regression fixture retains only the relative button transition times and masks/usages from the maintainer's 24/24 capture, without device identifiers or absolute timestamps. Synthetic fixtures contain no identifying hardware paths. CI covers portable parser/scenarios and a Win32 offline smoke across x86/x64 in addition to the live tester. Stable 1.3.0 and bluetooth_priority are unchanged.

### Autonomous development report (0.4.2)

Run `hid_correlation_tester.exe --autotest` without any controller. It performs all six offline scenarios, 600 deterministic repeated checks (timing jitter, duplicate rejection, HID-only classification, slot changes, analog inversion/idle/stale data, adaptive quiet intervals), one anonymized historical timing regression and two malformed/inconsistent replay checks: 609 total. No interaction is needed; it exits with 0 for pass, 1 for failed checks, 2 for write error. A unique `hid-autotest-*.log` is saved beside the EXE, without overwriting existing files. Alternatively open --demo and click Run all + save. A failed check is still reported. Under Linux Mint with UMU:

```sh
cd ~/GameInputLab/tools
WINEPREFIX="$HOME/GameInputLab/prefix" GAMEID=umu-default PROTONPATH=GE-Proton umu-run ./hid_correlation_tester.exe --autotest
ls -lt hid-autotest-*.log
```

Send the newly created log manually. The report includes measured computation times and real process architecture/runtime version (if available), not controller latency or physical enumeration. No uploading, physical API polling, virtual devices or service changes. The repeat cases use a fixed seed; same source gives reproducible inputs. Native CLI: `./hid_replay --autotest | tee hid-autotest-native.log` (use a unique filename to preserve prior results; in Bash set -o pipefail to retain failure status). The full chronological simulation of Windows callbacks and real bluetooth_priority interactions remains future work. CI verifies both autonomous outputs and includes its reports in the research archive.

### Expanded autonomous graphical dashboard and controller catalogue (0.4.2)

The original 609-check suite is preserved and expanded to **12,184 checks**: 2,300 SDL mapping rows × 5 checks and 15 synthetic specialist profiles × 5 checks, plus the original 609. See [controller catalogue](controller_catalog/README.md) for snapshot, licence, assumptions and sources. Actual SDL digital bindings (up to two distinct sources per mapping) and axis counts/inversion flags guide synthetic inputs, not real HID usage numbers. A mapping row is not a unique device; the database includes 958 distinct names and mappings for several OSes. No exhaustive catalogue of all hardware is possible. No controller certification or real HID report emulation is implied.

Launch `hid_correlation_tester.exe --autotest-gui` for the dark graphical Autonomous Test Center, which starts automatically, runs the same suite as the silent mode, shows actual completed/passed/failed counts and ten group bars, and stays open with report path, Open report, Run again and Close. No artificial progress delays. Very fast runs may already be finished at the first repaint. Tests execute on a worker, UI only reads atomic counters; closing during a run waits for its bounded report to finish. Reports are saved beside the EXE. The previous `--autotest` remains silent and returns status; `--demo` / Run all + save opens the dashboard. CI runs both modes and compares totals and report contents. No uploads or physical APIs.

Linux Mint / UMU:

```sh
cd ~/GameInputLab/tools
WINEPREFIX="$HOME/GameInputLab/prefix" GAMEID=umu-default PROTONPATH=GE-Proton umu-run ./hid_correlation_tester.exe --autotest-gui
```

Expected final summary: passed=12184 failed=0 if all synthetic checks pass. The report lists each catalogue mapping and its digital/axis test shape, and records the real Wine version when available. Run again creates a distinct file. The report includes synthetic computation timing, not physical input latency. Older 609-check counts in preceding sections are historical. The stable DLL and Bluetooth service remain unchanged.

### Dashboard visibility diagnostic revision

An explicit --autotest-gui launch now requests a normal visible window instead of inheriting the process startup show flag; if necessary it retries visibility without moving the window. A unique hid-dashboard-startup-*.log beside the EXE records entry, requested show flag, registration, control/timer creation, visibility/window rectangle, first paint/timer, test completion and exit. It is separate from the autonomous result report. Hosted Windows CI asserts visible/paint/timer markers; Wine/Proton behavior still requires a local test. If the window is absent, check SOURCE.txt, run winecfg with the same prefix, then launch using the absolute EXE path and collect startup and UMU logs. The change is a defensive fix, not proof of the original cause. No DLL or controller service changes.

## 0.4.3 — chronological topology simulation (first increment)

The 12,184 prior checks are retained. The campaign now includes 100 deterministic timelines of 16 assertions each (13,784 total). Each timeline advances a synthetic clock through two USB devices, Bluetooth HID arrival before XInput exposure, cancellation of an active capture, two equal settled inventories using the existing AdaptiveGate, Bluetooth-first reassignment, removal, reconnection bursts and a further change between confirmations. Six synthetic devices compete for four XInput slots; HID enumeration is deliberately reversed. It checks correlations with the existing replay engine, overflow HID-only activity, duplicate ambiguity, complete HID stream loss, out-of-order input rejection and the capture edge bound. Per-run seed, completed/cancelled epoch counts, final slots, per-assertion totals and failures are logged. The UI shows an extra group; same Windows `--autotest-gui` and silent `--autotest` switches.

This is an abstract harness, not a Linux kernel/Proton simulation. Synthetic IDs are test ground truth, not a persistent identity implementation. Bluetooth-first policy is an approximation, not the actual bluetooth_priority service. Timeline capture patterns use disjoint temporal windows; synchronized distinct pads, partial packet loss and noise, full SDL bindings, memory endurance, native Linux and real hardware remain future work. The original guided live diagnostic and its 0.4.2 format are deliberately unchanged. Expected summary: passed=13784 failed=0.

## 0.4.4 — adversarial audit, not a compatibility certification

The existing 13,784 regression assertions remain. Adds 2,300 full standard digital SDL-row checks and 2,000 adversarial baseline checks (100 seeds x 20 scenarios; 18,084 total). The retained SDL database contains 29538 standard XInput-representable digital mappings (22517 button, 6325 hat, 696 axis source tokens), 11748 standard axis mapping tokens and 1660 other control tokens. Exactly identical digital source tokens share a synthetic channel (10 aliases); each group is stimulated with three press/release cycles and an explicit idle baseline. Every mapped standard button is checked for its correspondence and ambiguity. SDL source tokens are not physical HID usages, nor does the test implement actual SDL hat or half-axis evaluation. Axis and extra tokens are inventoried, not all exercised. The retained original database and license are packaged. 

The adversarial oracle compares ground truth to actual core correlation. A known limitation must be reproduced for its baseline guard to pass; a baseline change (including an improvement) requires review. The dashboard and report explicitly distinguish baseline status from algorithm correctness. The initial hypothesis is 700 findings out of 2,000 adversarial cases; CI checks the measured count, not a claim that the algorithm is fixed. Multiple repetitions are parameter variations of 20 scenarios, not 2,000 unrelated defects. Known cases include excessive packet loss, delay beyond the 100 ms window, synchronized unrelated pad when true HID unavailable, dense timing alias, identical unrelated axis motion (diagnostic hint only), shifted sample grid, and conflicting aggregate count with surviving button evidence. Partial loss and delay abstention are conservative limitations rather than unsafe matches. No changes to the production correlation engine or live guided tool in this increment.

### Technical data used and provenance

- Microsoft XINPUT_GAMEPAD: https://learn.microsoft.com/en-us/windows/win32/api/xinput/ns-xinput-xinput_gamepad — 14 documented digital bits, signed 16-bit sticks and 8-bit triggers. https://learn.microsoft.com/en-us/windows/win32/xinput/getting-started-with-xinput — optional recommended dead zones 7849/8689 and trigger threshold 30. The current drift test instead uses the existing engine's motion threshold; these application-level defaults are recorded for later tests.
- Microsoft XUSB/HID mapping: https://learn.microsoft.com/en-us/windows/win32/xinput/directinput-and-xusb-devices — combined trigger axis loses simultaneous equal trigger movement; explicit no-match test.
- Linux hid-playstation: https://kernel.googlesource.com/pub/scm/linux/kernel/git/stable/linux-stable/+/master/drivers/hid/hid-playstation.c — DualShock 4 USB 0x01/64 bytes, full BT 0x11/78; DualSense USB 0x01/64, full BT 0x31/78 with CRC; stick/trigger byte values, hat center, extra buttons on Edge. This increment models 8-bit quantization and extra held buttons; raw packet IDs, sizes, CRC and report decoding are technical inputs for a later raw-report harness, not yet tested.
- Linux hid-nintendo: https://kernel.googlesource.com/pub/scm/linux/kernel/git/stable/linux.git/+/refs/heads/master/drivers/hid/hid-nintendo.c — Joy-Con/Pro full report 0x30 and calibration. Generic 10/12-bit quantization stress is synthetic, not a verified per-model calibration.
- GP2040-CE: https://gp2040-ce.info/ and https://gp2040-ce.info/web-configurator/menu-pages/settings/ — requested 1 ms polling, multiple input modes and SOCD policies. Dense 2 ms transitions are an adversarial test, not a measurement; SOCD hardware policies not yet tested.
- xpadneo: https://atar-axis.github.io/xpadneo/ — axes/buttons and mapping can vary by device/driver version. Linux input gamepad and event conventions: https://kernel.org/doc/html/latest/input/gamepad.html and https://docs.kernel.org/input/event-codes.html — digital/analog directions, grouped events, queue overrun. SDL mapping syntax: https://wiki.libsdl.org/SDL2/SDL_GameControllerAddMapping and https://wiki.libsdl.org/SDL3/SDL_AddGamepadMapping.
- Logitech wheel combined axis: https://kernel.org/doc/html/latest/admin-guide/abi-testing.html ; HID descriptor semantics: https://kernel.org/doc/html/latest/hid/hidintro.html. Report transport and combined pedals require actual decoder/driver validation later.

Windows x64: run `hid_correlation_tester.exe --autotest-gui`, inspect `ORACLE SUMMARY` and individual `FINDING` records in the saved report. The synthetic timing and sampling assumptions are deliberately chosen for stress testing, not advertised hardware latencies. No physical input, virtual driver, kernel event replay, exhaustive raw descriptors or real service execution. No stable branch changes.
