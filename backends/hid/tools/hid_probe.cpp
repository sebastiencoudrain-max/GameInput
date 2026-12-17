#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <setupapi.h>
#include <hidsdi.h>
#include <hidpi.h>
#include <cstdio>
#include <cstddef>
#include <vector>

int main()
{
    GUID hidGuid = {};
    HidD_GetHidGuid(&hidGuid);
    HDEVINFO devices = SetupDiGetClassDevsW(&hidGuid, nullptr, nullptr,
        DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (devices == INVALID_HANDLE_VALUE)
    {
        std::fprintf(stderr, "HID enumeration failed: %lu\n", GetLastError());
        return 1;
    }

    unsigned enumerated = 0, accessible = 0, gamepads = 0;
    int result = 0;
    for (DWORD index = 0;; ++index)
    {
        SP_DEVICE_INTERFACE_DATA iface = {};
        iface.cbSize = sizeof(iface);
        if (!SetupDiEnumDeviceInterfaces(devices, nullptr, &hidGuid, index, &iface))
        {
            const DWORD error = GetLastError();
            if (error != ERROR_NO_MORE_ITEMS)
            {
                std::fprintf(stderr, "HID interface enumeration error: %lu\n", error);
                result = 1;
            }
            break;
        }
        ++enumerated;

        DWORD required = 0;
        SetupDiGetDeviceInterfaceDetailW(devices, &iface, nullptr, 0, &required, nullptr);
        if (required < sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W))
            continue;

        // Allocate aligned storage for the variable-length detail structure.
        std::vector<std::max_align_t> storage(
            (required + sizeof(std::max_align_t) - 1) / sizeof(std::max_align_t));
        auto detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(storage.data());
        detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
        if (!SetupDiGetDeviceInterfaceDetailW(devices, &iface, detail, required, nullptr, nullptr))
            continue;

        // Access=0: metadata only. Never request write access or exclusive ownership.
        HANDLE device = CreateFileW(detail->DevicePath, 0,
            FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (device == INVALID_HANDLE_VALUE)
            continue;
        ++accessible;

        HIDD_ATTRIBUTES attributes = {};
        attributes.Size = sizeof(attributes);
        PHIDP_PREPARSED_DATA preparsed = nullptr;
        HIDP_CAPS caps = {};
        const bool gotAttributes = HidD_GetAttributes(device, &attributes) != FALSE;
        bool gotCaps = false;
        if (HidD_GetPreparsedData(device, &preparsed))
        {
            gotCaps = HidP_GetCaps(preparsed, &caps) == HIDP_STATUS_SUCCESS;
            HidD_FreePreparsedData(preparsed);
        }
        CloseHandle(device);

        // Generic Desktop joystick (0x04), gamepad (0x05), multi-axis controller (0x08).
        if (!gotCaps || caps.UsagePage != 0x01 ||
            (caps.Usage != 0x04 && caps.Usage != 0x05 && caps.Usage != 0x08))
            continue;
        ++gamepads;
        if (gotAttributes)
            std::printf("VID=%04X PID=%04X version=%04X ",
                static_cast<unsigned>(attributes.VendorID),
                static_cast<unsigned>(attributes.ProductID),
                static_cast<unsigned>(attributes.VersionNumber));
        else
            std::printf("VID/PID unavailable ");
        std::printf("usage=%04X:%04X input=%u output=%u feature=%u bytes\n",
            static_cast<unsigned>(caps.UsagePage), static_cast<unsigned>(caps.Usage),
            static_cast<unsigned>(caps.InputReportByteLength),
            static_cast<unsigned>(caps.OutputReportByteLength),
            static_cast<unsigned>(caps.FeatureReportByteLength));
    }
    SetupDiDestroyDeviceInfoList(devices);
    std::printf("HID interfaces: %u; metadata-accessible: %u; gamepad collections: %u\n",
        enumerated, accessible, gamepads);
    std::puts("Read-only metadata probe: no vibration or HID output reports sent.");
    return result;
}
