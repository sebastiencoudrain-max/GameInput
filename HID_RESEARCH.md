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
