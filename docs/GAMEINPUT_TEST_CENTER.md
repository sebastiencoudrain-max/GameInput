# GameInput Test Center / Centre de test graphique

Native Windows C++/Win32 application, x86/x64, no Qt, .NET or browser. Inspired by the visual controller test concept at https://controllertest.io/fr/ ; original GDI+ anti-aliased vector rendering inspired by the Xbox Series Carbon Black controller, no copied website or product assets/code.

Double-click **gameinput_test_center.exe**. Direct XInput works without a DLL. In a full package the tool proposes the DLL in the parent directory; otherwise click Browse and select a trusted matching project DLL, choose Multi mode (checked by default), then Load DLL. The selected DLL runs in this process. Restart the application to change DLL or mode; no unsafe DLL reload. The legacy 1.1.0 ignores the multi-mode environment variable. Use Refresh devices after attaching/removing controllers; select a device in the list. XInput indices are logical slots 0–3; GameInput indices are enumeration order and not hardware IDs.

The visualizer displays ABXY, directional pad, shoulders, menu/view, stick clicks, both analog stick positions and pressure bars for triggers. ABXY use Xbox-style letter colors and illuminate in their own colors when pressed; other supported inputs illuminate green. The hybrid D-pad can show diagonals, both sticks move on their wells, and side cards show live analog values. Raw mask, sequence/packet, timestamp (GameInput only) and observed changes/sec are shown. The approximately 16 ms UI timer is subject to OS scheduling and is not a hardware polling rate or latency test. Guide and Share appear as decorative, non-interactive controls; neither is exposed by this legacy XInput-backed ABI. No physical identity or sensor data is fabricated. A disconnected device clears the visual state on the next poll.

Vibration buttons send a 500 ms pulse at 50%, with stop on timeout, selection change, refresh and normal close. Direct XInput exposes only low/high motors; trigger requests are accepted only in GameInput mode, and classic DLL mixes them into the main motors. The API does not prove a physical motor responds. Crash/forced termination/disconnect can prevent stop delivery. Turn off the controller if a pulse persists.

API latency runs 1000 measured calls plus warmup on the selected source and displays mean, P50/P95/P99/max in microseconds. The interface temporarily pauses during measurement; this is not physical input-to-display lag. CI benchmark report opens the packaged input-latency.txt (synthetic results); use the existing benchmark executable for a fresh synthetic run, and the CLI for CSV/stream/longer measurements. HID probe remains a separate console research tool. See INPUT_LATENCY.md.

Demo mode: gameinput_test_center.exe --demo (simulated stick motion and cycling buttons; no vibration or latency commands). CI --smoke opens the demo window, draws it and closes after a short timer. CI does not validate real visual interaction, Wine windowing, physical rumble or input lag. Test under the actual runner later.

Build in VS2022 developer prompt:
```bat
cl /nologo /EHsc /std:c++14 /MT /O2 /DUNICODE /D_UNICODE tools\gameinput_test_center.cpp /Fe:gameinput_test_center.exe /link /SUBSYSTEM:WINDOWS xinput.lib user32.lib gdi32.lib comdlg32.lib shell32.lib gdiplus.lib
```

The deterministic `--render-preview` mode writes `controller-preview.png` in the current directory (simulated state; no controller I/O). It shows the rendered panel only, not native window controls. CI includes this PNG in both complete and tools-only archives. GDI+ is a Windows system library used only by the graphical executable; the main DLL retains its two-import baseline. Wine GDI+ and physical visual interactions still require testing.
