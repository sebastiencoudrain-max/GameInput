// Standalone diagnostic for this project's GameInput ABI. No game injection.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "../../backends/xinput/integration/gameinput.h"
#include <windows.h>
#include <xinput.h>
#include <cstdio>
#include <cwchar>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <mutex>
#include <cstdint>
#include <cstring>
#include <memory>
#include <algorithm>
#include <io.h>
#include <fcntl.h>
#include "latency_metrics.h"

namespace
{
    using CreateFn = HRESULT (WINAPI*)(IGameInput**);
    constexpr unsigned MaxDevices = 16;
    volatile LONG interrupted = 0;

    BOOL WINAPI OnConsoleControl(DWORD type)
    {
        if (type == CTRL_C_EVENT || type == CTRL_BREAK_EVENT)
        {
            InterlockedExchange(&interrupted, 1);
            return TRUE;
        }
        return FALSE;
    }

    bool Interrupted()
    {
        return InterlockedCompareExchange(&interrupted, 0, 0) != 0;
    }

    struct Entry
    {
        IGameInputDevice* device = nullptr;
        bool connected = false;
    };

    struct Inventory
    {
        std::mutex mutex;
        Entry entries[MaxDevices];
        unsigned count = 0;
        bool overflow = false;
    };

    // Callback pointers are borrowed. Retain each device explicitly; this
    // also works with older DLLs that used no-op AddRef/Release.
    // The inventory order is NOT an XInput slot number.
    void CALLBACK OnDevice(GameInputCallbackToken, void* context,
        IGameInputDevice* device, uint64_t, GameInputDeviceStatus current,
        GameInputDeviceStatus)
    {
        if (!device || !context)
            return;
        auto& inv = *static_cast<Inventory*>(context);
        std::lock_guard<std::mutex> lock(inv.mutex);
        const bool connected = (current & GameInputDeviceConnected) != 0;
        for (unsigned i = 0; i < inv.count; ++i)
        {
            if (inv.entries[i].device == device)
            {
                inv.entries[i].connected = connected;
                return;
            }
        }
        if (!connected)
            return;
        if (inv.count == MaxDevices)
        {
            inv.overflow = true;
            return;
        }
        device->AddRef();
        inv.entries[inv.count].device = device;
        inv.entries[inv.count].connected = true;
        ++inv.count;
    }

    unsigned Snapshot(Inventory& inv, Entry (&entries)[MaxDevices])
    {
        std::lock_guard<std::mutex> lock(inv.mutex);
        for (unsigned i = 0; i < inv.count; ++i)
            entries[i] = inv.entries[i];
        return inv.count;
    }

    void PrintXInput()
    {
        std::puts("XInput inventory (independent of GameInput enumeration):");
        for (DWORD slot = 0; slot < XUSER_MAX_COUNT; ++slot)
        {
            XINPUT_STATE state = {};
            const DWORD result = XInputGetState(slot, &state);
            if (result == ERROR_SUCCESS)
                std::printf("  XInput slot %lu: connected, packet=%lu, buttons=0x%04X\n",
                    slot, state.dwPacketNumber, static_cast<unsigned>(state.Gamepad.wButtons));
            else
                std::printf("  XInput slot %lu: %s (%lu)\n", slot,
                    result == ERROR_DEVICE_NOT_CONNECTED ? "not connected" : "error", result);
        }
    }

    void PrintDevice(unsigned index, const Entry& entry)
    {
        const auto info = entry.device->GetDeviceInfo();
        std::printf("  GameInput #%u: callback=%s, status=0x%X", index + 1,
            entry.connected ? "connected" : "disconnected",
            static_cast<unsigned>(entry.device->GetDeviceStatus()));
        // Read only the fields of the ABI used by this project.
        if (info && info->infoSize >= sizeof(GameInputDeviceInfo))
            std::printf(", VID=%04X PID=%04X family=%u kinds=0x%X rumble=0x%X",
                static_cast<unsigned>(info->vendorId), static_cast<unsigned>(info->productId),
                static_cast<unsigned>(info->deviceFamily), static_cast<unsigned>(info->supportedInput),
                static_cast<unsigned>(info->supportedRumbleMotors));
        else
            std::printf(", device info unavailable or incompatible");
        std::putchar('\n');
    }

    bool ReadGamepad(IGameInput* input, IGameInputDevice* device,
        GameInputGamepadState& state, uint64_t& sequence, uint64_t& timestamp)
    {
        IGameInputReading* reading = nullptr;
        const HRESULT hr = input->GetCurrentReading(GameInputKindGamepad, device, &reading);
        if (FAILED(hr) || !reading)
            return false;
        const bool available = reading->GetGamepadState(&state);
        sequence = reading->GetSequenceNumber(GameInputKindGamepad);
        timestamp = reading->GetTimestamp();
        reading->Release();
        return available;
    }

    void PrintButtons(GameInputGamepadButtons buttons)
    {
        const struct { GameInputGamepadButtons bit; const char* name; } names[] = {
            {GameInputGamepadA, "A"}, {GameInputGamepadB, "B"},
            {GameInputGamepadX, "X"}, {GameInputGamepadY, "Y"},
            {GameInputGamepadMenu, "Menu"}, {GameInputGamepadView, "View"},
            {GameInputGamepadDPadUp, "Up"}, {GameInputGamepadDPadDown, "Down"},
            {GameInputGamepadDPadLeft, "Left"}, {GameInputGamepadDPadRight, "Right"},
            {GameInputGamepadLeftShoulder, "LB"}, {GameInputGamepadRightShoulder, "RB"},
            {GameInputGamepadLeftThumbstick, "L3"}, {GameInputGamepadRightThumbstick, "R3"}
        };
        bool any = false;
        for (const auto& button : names)
            if ((buttons & button.bit) != 0)
            {
                std::printf("%s%s", any ? "+" : "", button.name);
                any = true;
            }
        if (!any) std::printf("-");
    }

    void PrintReading(IGameInput* input, unsigned index, IGameInputDevice* device)
    {
        GameInputGamepadState state = {};
        uint64_t sequence = 0, timestamp = 0;
        std::printf("  #%u ", index + 1);
        if (!ReadGamepad(input, device, state, sequence, timestamp))
        {
            std::puts("no gamepad reading");
            return;
        }
        std::printf("seq=%llu timestamp_us=%llu buttons=0x%04X [",
            static_cast<unsigned long long>(sequence),
            static_cast<unsigned long long>(timestamp), static_cast<unsigned>(state.buttons));
        PrintButtons(state.buttons);
        std::printf("] LX=%+.3f LY=%+.3f RX=%+.3f RY=%+.3f LT=%.3f RT=%.3f\n",
            state.leftThumbstickX, state.leftThumbstickY, state.rightThumbstickX,
            state.rightThumbstickY, state.leftTrigger, state.rightTrigger);
    }


    struct ReadingRelease
    {
        void operator()(IGameInputReading* reading) const noexcept
        {
            if (reading) reading->Release();
        }
    };
    using ReadingPtr = std::unique_ptr<IGameInputReading, ReadingRelease>;

    // Each consumer owns its reference. No cursor shared with another consumer.
    class StreamCursor
    {
        ReadingPtr reference_;
    public:
        HRESULT Advance(IGameInput* input)
        {
            IGameInputReading* next = nullptr;
            const HRESULT hr = reference_
                ? input->GetNextReading(reference_.get(), GameInputKindGamepad, nullptr, &next)
                : input->GetCurrentReading(GameInputKindGamepad, nullptr, &next);
            ReadingPtr acquired(next);
            if (FAILED(hr))
            {
                if (hr == GAMEINPUT_E_REFERENCE_READING_TOO_OLD)
                    reference_.reset();
                return hr;
            }
            if (!acquired)
                return E_UNEXPECTED;
            if (acquired.get() == reference_.get())
                return GAMEINPUT_E_READING_NOT_FOUND;
            reference_ = std::move(acquired);
            return S_OK;
        }
        IGameInputReading* Current() const noexcept { return reference_.get(); }
    };

    // Never overwrite an existing report. Transfer handle ownership to stdio.
    std::FILE* CreateReport(const wchar_t* path)
    {
        HANDLE handle = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr,
            CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (handle == INVALID_HANDLE_VALUE)
            return nullptr;
        const int fd = _open_osfhandle(reinterpret_cast<intptr_t>(handle), _O_WRONLY | _O_TEXT);
        if (fd == -1)
        {
            CloseHandle(handle);
            return nullptr;
        }
        std::FILE* file = _fdopen(fd, "w");
        if (!file) _close(fd);
        return file;
    }

    struct StreamStats
    {
        uint64_t requests = 0, samples = 0, empty = 0, resync = 0, invalid = 0;
        uint64_t perDevice[MaxDevices]{};
        uint64_t unlisted = 0;
    };

    unsigned DeviceIndex(Inventory& inventory, IGameInputReading* reading)
    {
        IGameInputDevice* device = nullptr;
        reading->GetDevice(&device);
        if (!device) return 0;
        Entry entries[MaxDevices]{};
        const unsigned count = Snapshot(inventory, entries);
        unsigned index = 0;
        for (unsigned i = 0; i < count; ++i)
            if (entries[i].device == device) { index = i + 1; break; }
        device->Release();
        return index;
    }

    bool StreamSample(Inventory& inventory, IGameInputReading* reading, uint64_t elapsed,
        StreamStats& stats, std::FILE* csv)
    {
        GameInputGamepadState state{};
        if (!reading->GetGamepadState(&state))
        {
            ++stats.invalid;
            return true;
        }
        const unsigned index = DeviceIndex(inventory, reading);
        if (index) ++stats.perDevice[index - 1];
        else ++stats.unlisted;
        ++stats.samples;
        const auto seq = static_cast<unsigned long long>(reading->GetSequenceNumber(GameInputKindGamepad));
        const auto timestamp = static_cast<unsigned long long>(reading->GetTimestamp());
        const auto ms = static_cast<unsigned long long>(elapsed);
        const auto mask = static_cast<unsigned>(state.buttons);
        std::printf("t=%llu ms device=#%u seq=%llu timestamp_us=%llu buttons=0x%04X [",
            ms, index, seq, timestamp, mask);
        PrintButtons(state.buttons);
        std::printf("] LX=%+.3f LY=%+.3f RX=%+.3f RY=%+.3f LT=%.3f RT=%.3f\n",
            state.leftThumbstickX, state.leftThumbstickY, state.rightThumbstickX,
            state.rightThumbstickY, state.leftTrigger, state.rightTrigger);
        if (csv && std::fprintf(csv, "%llu,%u,%llu,%llu,%u,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f\n",
            ms, index, seq, timestamp, mask, state.leftThumbstickX, state.leftThumbstickY,
            state.rightThumbstickX, state.rightThumbstickY, state.leftTrigger, state.rightTrigger) < 0)
            return false;
        return true;
    }

    int RunStream(IGameInput* input, Inventory& inventory, unsigned seconds,
        unsigned interval, std::FILE* csv)
    {
        StreamCursor cursor;
        StreamStats stats;
        const ULONGLONG start = GetTickCount64();
        const ULONGLONG budget = seconds * 1000ULL;
        int result = 0;
        std::puts("Unfiltered observed-reading stream; device #0 means not in initial inventory.");
        std::puts("Rates measure diagnostic API calls and delivered observations, not hardware polling frequency.");
        if (csv && std::fputs("elapsed_ms,device_index,sequence,timestamp_us,buttons_decimal,lx,ly,rx,ry,lt,rt\n", csv) < 0)
            return 1;
        while (!Interrupted() && GetTickCount64() - start < budget)
        {
            // Bound each drain so continuous input cannot starve the time limit.
            for (unsigned n = 0; n < 64 && !Interrupted() && GetTickCount64() - start < budget; ++n)
            {
                ++stats.requests;
                const HRESULT hr = cursor.Advance(input);
                if (hr == GAMEINPUT_E_READING_NOT_FOUND || hr == GAMEINPUT_E_DEVICE_DISCONNECTED)
                {
                    ++stats.empty;
                    break;
                }
                if (hr == GAMEINPUT_E_REFERENCE_READING_TOO_OLD)
                {
                    ++stats.resync;
                    break; // next iteration reacquires the latest sample
                }
                if (FAILED(hr))
                {
                    std::fprintf(stderr, "Stream unavailable: 0x%08lX. Use --watch for legacy DLLs, or enable MULTIPAD=1.\n",
                        static_cast<unsigned long>(hr));
                    result = 1;
                    break;
                }
                if (!StreamSample(inventory, cursor.Current(), GetTickCount64() - start, stats, csv))
                {
                    std::fprintf(stderr, "Report write failed.\n");
                    result = 1;
                    break;
                }
            }
            if (result) break;
            if (csv && std::fflush(csv) != 0) { result = 1; break; }
            std::fflush(stdout);
            const auto elapsed = GetTickCount64() - start;
            if (elapsed < budget)
                Sleep(static_cast<DWORD>((std::min)(static_cast<ULONGLONG>(interval), budget - elapsed)));
        }
        const double elapsed = (GetTickCount64() - start) / 1000.0;
        const double denominator = elapsed > 0 ? elapsed : 1.0;
        std::printf("Summary: %.3f s; API requests=%llu (%.1f/s), samples=%llu (%.1f/s), empty=%llu, resync=%llu, invalid=%llu\n",
            elapsed, static_cast<unsigned long long>(stats.requests), stats.requests / denominator,
            static_cast<unsigned long long>(stats.samples), stats.samples / denominator,
            static_cast<unsigned long long>(stats.empty), static_cast<unsigned long long>(stats.resync),
            static_cast<unsigned long long>(stats.invalid));
        for (unsigned i = 0; i < MaxDevices; ++i)
            if (stats.perDevice[i])
                std::printf("  Device #%u: %llu samples\n", i + 1, static_cast<unsigned long long>(stats.perDevice[i]));
        if (stats.unlisted)
            std::printf("  Unlisted devices: %llu samples\n", static_cast<unsigned long long>(stats.unlisted));
        return result;
    }


    int RunApiLatency(IGameInput* input, IGameInputDevice* device, unsigned count)
    {
        latency::Measurements measurements;
        auto operation = [&]() {
            GameInputGamepadState state{};
            uint64_t sequence = 0, timestamp = 0;
            return ReadGamepad(input, device, state, sequence, timestamp);
        };
        std::puts("API service time: GetCurrentReading + GetGamepadState + sequence/timestamp + Release.");
        std::puts("Not physical input lag; no display, USB or Bluetooth event time is measured.");
        if (!latency::Measure(count, operation, Interrupted, measurements))
        {
            std::fprintf(stderr, "Performance counter failed.\n");
            return 1;
        }
        latency::Print(device ? "GameInput filtered API latency" : "GameInput unfiltered API latency", measurements);
        if (measurements.success.empty())
            std::puts("No successful gamepad samples; do not interpret this as connected-controller latency.");
        return 0;
    }

    int RunRawLatency(unsigned slot, unsigned count)
    {
        latency::Measurements measurements;
        auto operation = [&]() {
            XINPUT_STATE state{};
            return XInputGetState(slot, &state) == ERROR_SUCCESS;
        };
        std::printf("Direct XInputGetState API service time, logical slot %u.\n", slot);
        std::puts("Not physical input lag; compare only with the same hardware/runner and connection state.");
        SetConsoleCtrlHandler(OnConsoleControl, TRUE);
        const bool ok = latency::Measure(count, operation, Interrupted, measurements);
        SetConsoleCtrlHandler(OnConsoleControl, FALSE);
        if (!ok) return 1;
        latency::Print("Direct XInput API latency", measurements);
        if (measurements.success.empty())
            std::puts("No successful XInput samples; the selected slot is unavailable.");
        return 0;
    }

    bool UInt(const wchar_t* text, unsigned min, unsigned max, unsigned& result)
    {
        if (!text || !*text) return false;
        for (const wchar_t* p = text; *p; ++p)
            if (*p < L'0' || *p > L'9') return false;
        wchar_t* end = nullptr;
        errno = 0;
        const unsigned long n = std::wcstoul(text, &end, 10);
        if (errno || *end || n < min || n > max) return false;
        result = static_cast<unsigned>(n);
        return true;
    }

    bool Intensity(const wchar_t* text, float& result)
    {
        if (!text || !*text) return false;
        wchar_t* end = nullptr;
        errno = 0;
        const double n = std::wcstod(text, &end);
        if (errno || end == text || *end || !std::isfinite(n) || n < 0 || n > 1)
            return false;
        result = static_cast<float>(n);
        return true;
    }

    void Usage()
    {
        std::puts(
            "GameInput controller diagnostic (project ABI, x86/x64)\n"
            "Usage:\n"
            "  gameinput_test.exe --help\n"
            "  gameinput_test.exe --xinput-latency <slot:0..3> <samples:100..100000>\n"
            "  gameinput_test.exe <dll-path> --latency <device:0..16> <samples:100..100000>\n"
            "  gameinput_test.exe <dll-path> --list\n"
            "  gameinput_test.exe <dll-path> --watch <seconds:1..300>\n"
            "  gameinput_test.exe <dll-path> --stream <seconds:1..300> <interval-ms:10..1000> [--csv <new-file>]\n"
            "  gameinput_test.exe <dll-path> --rumble <device:1..16> <low|high|left|right|all> <0..1> <ms:50..2000>\n"
            "Device numbers are GameInput enumeration indices, not XInput slots.\n"
            "List/watch/stream never send rumble. Stream requires 1.2.0 multi mode.\n"
            "Rumble requires a valid reading and an explicit request.\n"
            "A stop is sent after the bounded pulse or Ctrl+C. Physical effects must be observed.");
    }
}

int wmain(int argc, wchar_t** argv)
{
    if (argc == 2 && std::wcscmp(argv[1], L"--help") == 0)
    {
        Usage();
        return 0;
    }
    unsigned seconds = 0, index = 0, duration = 0, interval = 0, samples = 0;
    if (argc == 4 && std::wcscmp(argv[1], L"--xinput-latency") == 0)
    {
        if (!UInt(argv[2], 0, 3, index) || !UInt(argv[3], 100, 100000, samples))
        { Usage(); return 2; }
        return RunRawLatency(index, samples);
    }
    const wchar_t* csvPath = nullptr;
    float intensity = 0;
    GameInputRumbleParams rumble = {};
    enum class Mode { List, Watch, Stream, Latency, Rumble } mode;
    if (argc == 3 && std::wcscmp(argv[2], L"--list") == 0)
        mode = Mode::List;
    else if (argc == 4 && std::wcscmp(argv[2], L"--watch") == 0 &&
        UInt(argv[3], 1, 300, seconds))
        mode = Mode::Watch;
    else if (argc == 5 && std::wcscmp(argv[2], L"--latency") == 0 &&
        UInt(argv[3], 0, MaxDevices, index) && UInt(argv[4], 100, 100000, samples))
        mode = Mode::Latency;
    else if ((argc == 5 || argc == 7) && std::wcscmp(argv[2], L"--stream") == 0 &&
        UInt(argv[3], 1, 300, seconds) && UInt(argv[4], 10, 1000, interval) &&
        (argc == 5 || (std::wcscmp(argv[5], L"--csv") == 0 && *argv[6])))
    {
        mode = Mode::Stream;
        if (argc == 7) csvPath = argv[6];
    }
    else if (argc == 7 && std::wcscmp(argv[2], L"--rumble") == 0 &&
        UInt(argv[3], 1, MaxDevices, index) && Intensity(argv[5], intensity) &&
        UInt(argv[6], 50, 2000, duration))
    {
        mode = Mode::Rumble;
        const wchar_t* channel = argv[4];
        if (std::wcscmp(channel, L"low") == 0) rumble.lowFrequency = intensity;
        else if (std::wcscmp(channel, L"high") == 0) rumble.highFrequency = intensity;
        else if (std::wcscmp(channel, L"left") == 0) rumble.leftTrigger = intensity;
        else if (std::wcscmp(channel, L"right") == 0) rumble.rightTrigger = intensity;
        else if (std::wcscmp(channel, L"all") == 0)
            rumble = {intensity, intensity, intensity, intensity};
        else { Usage(); return 2; }
    }
    else { Usage(); return 2; }

    wchar_t path[32768] = {};
    const DWORD length = GetFullPathNameW(argv[1], static_cast<DWORD>(_countof(path)), path, nullptr);
    if (!length || length >= _countof(path))
    {
        std::fprintf(stderr, "Invalid DLL path.\n");
        return 2;
    }
    // Explicit file path, no implicit lookup of gameinput.dll in the current PATH.
    HMODULE dll = LoadLibraryExW(path, nullptr,
        LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!dll)
    {
        std::fprintf(stderr, "Cannot load selected DLL (Win32 error %lu). Check path/architecture.\n", GetLastError());
        return 1;
    }
    const auto create = reinterpret_cast<CreateFn>(GetProcAddress(dll, "GameInputCreate"));
    IGameInput* input = nullptr;
    if (!create || FAILED(create(&input)) || !input)
    {
        std::fprintf(stderr, "GameInputCreate missing or failed.\n");
        FreeLibrary(dll);
        return 1;
    }
    // The test intentionally uses the legacy ABI bundled with the project.
    // Keep callback context valid until process exit, including if unregister is
    // unsupported by a legacy implementation. Do not unload a live callback.
    // Heap-owned context intentionally survives process teardown when unregister is unavailable.
    auto* inventory = new Inventory{};
    GameInputCallbackToken token = 0;
    const HRESULT registered = input->RegisterDeviceCallback(nullptr, GameInputKindGamepad,
        GameInputDeviceConnected, GameInputBlockingEnumeration,
        inventory, OnDevice, &token);
    if (FAILED(registered))
    {
        std::fprintf(stderr, "Device enumeration failed: 0x%08lX\n", static_cast<unsigned long>(registered));
        // Do not assume a partially failed registration left no callbacks.
        // The process will reclaim the module and context.
        return 1;
    }

    SetConsoleCtrlHandler(OnConsoleControl, TRUE);
    PrintXInput();
    Entry entries[MaxDevices] = {};
    unsigned count = Snapshot(*inventory, entries);
    std::printf("GameInput devices announced: %u (virtual devices may exist without hardware)\n", count);
    for (unsigned i = 0; i < count; ++i)
        PrintDevice(i, entries[i]);

    int result = 0;
    if (mode == Mode::List)
    {
        for (unsigned i = 0; i < count; ++i)
            PrintReading(input, i, entries[i].device);
    }
    else if (mode == Mode::Watch)
    {
        const ULONGLONG start = GetTickCount64();
        while (!Interrupted() && GetTickCount64() - start < seconds * 1000ULL)
        {
            count = Snapshot(*inventory, entries);
            std::printf("t=%llu ms, GameInput devices=%u\n",
                static_cast<unsigned long long>(GetTickCount64() - start), count);
            for (unsigned i = 0; i < count; ++i)
            {
                if (entries[i].connected) PrintReading(input, i, entries[i].device);
                else std::printf("  #%u disconnected\n", i + 1);
            }
            std::fflush(stdout);
            Sleep(200);
        }
    }
    else if (mode == Mode::Latency)
    {
        if (index > count)
        {
            std::fprintf(stderr, "Selected enumeration index does not exist. Use --list.\n");
            result = 1;
        }
        else
            result = RunApiLatency(input, index ? entries[index - 1].device : nullptr, samples);
    }
    else if (mode == Mode::Stream)
    {
        std::FILE* report = csvPath ? CreateReport(csvPath) : nullptr;
        if (csvPath && !report)
        {
            std::fprintf(stderr, "Cannot create CSV report (path invalid, inaccessible or already exists).\n");
            result = 1;
        }
        else
        {
            result = RunStream(input, *inventory, seconds, interval, report);
            if (report && std::fclose(report) != 0)
            {
                std::fprintf(stderr, "CSV close/write failed.\n");
                result = 1;
            }
        }
    }
    else
    {
        GameInputGamepadState state = {};
        uint64_t sequence = 0, timestamp = 0;
        if (index > count || !entries[index - 1].connected ||
            !ReadGamepad(input, entries[index - 1].device, state, sequence, timestamp))
        {
            std::fprintf(stderr, "Selected GameInput device has no active reading. No vibration sent.\n");
            result = 1;
        }
        else if (!Interrupted())
        {
            auto device = entries[index - 1].device;
            std::printf("Sending explicit %u ms rumble pulse to GameInput #%u. Observe the actual controller.\n", duration, index);
            device->SetRumbleState(&rumble);
            const ULONGLONG start = GetTickCount64();
            while (!Interrupted() && GetTickCount64() - start < duration)
                Sleep(10);
            const GameInputRumbleParams stop = {};
            device->SetRumbleState(&stop);
            device->SetRumbleState(nullptr);
            std::puts("Stop requested. Physical vibration is not confirmed by the API.");
        }
    }

    {
        std::lock_guard<std::mutex> lock(inventory->mutex);
        if (inventory->overflow)
            std::puts("WARNING: inventory capacity exceeded.");
    }
    input->StopCallback(token);
    const bool removed = input->UnregisterCallback(token, 1000000);
    if (removed)
    {
        for (unsigned i = 0; i < inventory->count; ++i)
            inventory->entries[i].device->Release();
        delete inventory;
        input->Release();
        FreeLibrary(dll);
    }
    else
    {
        // Legacy one-shot callback has no unregister implementation.
        // Leave module and retained objects to process teardown rather than
        // unloading while a potentially live callback could reference them.
        std::puts("Callback unregister not supported or incomplete; exiting without explicit DLL unload.");
    }
    SetConsoleCtrlHandler(OnConsoleControl, FALSE);
    return result;
}
