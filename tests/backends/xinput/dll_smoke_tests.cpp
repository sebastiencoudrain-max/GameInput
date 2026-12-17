#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "../../../backends/xinput/integration/gameinput.h"
#include <windows.h>
#include <cstdio>
#include <cwchar>
#include <string>

using CreateFn = HRESULT (WINAPI*)(IGameInput**);

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #expr); return 1; } } while (0)

struct CallbackState
{
    IGameInputDevice* device = nullptr;
    GameInputCallbackToken token = 0;
    uint64_t timestamp = 0;
    unsigned calls = 0;
};

static void CALLBACK OnDevice(GameInputCallbackToken token, void* context,
    IGameInputDevice* device, uint64_t timestamp,
    GameInputDeviceStatus current, GameInputDeviceStatus)
{
    auto& data = *static_cast<CallbackState*>(context);
    if ((current & GameInputDeviceConnected) != 0)
    {
        device->AddRef();
        if (data.device) data.device->Release();
        data.device = device;
        data.token = token;
        data.timestamp = timestamp;
        ++data.calls;
    }
}

int wmain(int argc, wchar_t** argv)
{
    CHECK(argc == 2 || (argc == 3 && std::wcscmp(argv[2], L"--logging") == 0));
    const bool logging = argc == 3;
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT2XINPUT_LOG", logging ? L"1" : L"0") != FALSE);
    HMODULE dll = LoadLibraryW(argv[1]);
    if (dll == nullptr)
        std::fprintf(stderr, "LoadLibraryW error: %lu\n", GetLastError());
    CHECK(dll != nullptr);
    auto create = reinterpret_cast<CreateFn>(GetProcAddress(dll, "GameInputCreate"));
    CHECK(create != nullptr);
    CHECK(create(nullptr) == E_POINTER);

    IGameInput* input = nullptr;
    CHECK(SUCCEEDED(create(&input)) && input != nullptr);
    const auto start = input->GetCurrentTimestamp();
    Sleep(20);
    const auto end = input->GetCurrentTimestamp();
    CHECK(start > 0 && end > start);
    CHECK(end - start >= 10000);

    CallbackState data;
    GameInputCallbackToken token = 999;
    CHECK(input->RegisterDeviceCallback(nullptr, GameInputKindGamepad,
        GameInputDeviceConnected, GameInputBlockingEnumeration, &data, nullptr, &token) == E_POINTER);
    CHECK(token == 0);
    CHECK(SUCCEEDED(input->RegisterDeviceCallback(nullptr, GameInputKindGamepad,
        GameInputDeviceConnected, GameInputBlockingEnumeration, &data, OnDevice, &token)));
    CHECK(data.calls == 1 && data.device != nullptr && token != 0 && token == data.token);
    CHECK(data.timestamp >= end);
    CHECK(data.device->GetDeviceInfo() != nullptr);
    // Unsupported methods must leave output values in a predictable state.
    GameInputCallbackToken unsupportedToken = 999;
    CHECK(input->RegisterReadingCallback(nullptr, GameInputKindGamepad,
        0.0f, nullptr, nullptr, &unsupportedToken) == E_NOTIMPL);
    CHECK(unsupportedToken == 0);
    unsupportedToken = 999;
    CHECK(input->RegisterGuideButtonCallback(nullptr, nullptr, nullptr, &unsupportedToken) == E_NOTIMPL);
    CHECK(unsupportedToken == 0);
    unsupportedToken = 999;
    CHECK(input->RegisterKeyboardLayoutCallback(nullptr, nullptr, nullptr, &unsupportedToken) == E_NOTIMPL);
    CHECK(unsupportedToken == 0);
    size_t outputSize = 999;
    CHECK(data.device->ExecuteRawDeviceIoControl(0, 0, nullptr, 0, nullptr, &outputSize) == E_NOTIMPL);
    CHECK(outputSize == 0);
    IGameInputDispatcher* dispatcher = reinterpret_cast<IGameInputDispatcher*>(input);
    CHECK(input->CreateDispatcher(&dispatcher) == E_NOTIMPL && dispatcher == nullptr);
    void* unknown = input;
    const IID unsupportedId = {0xffffffff, 0xffff, 0xffff, {0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff}};
    CHECK(input->QueryInterface(unsupportedId, &unknown) == E_NOINTERFACE && unknown == nullptr);
    GameInputBatteryState battery = {};
    data.device->GetBatteryState(&battery);
    CHECK(battery.status == GameInputBatteryUnknown);

    CHECK(input->GetCurrentReading(GameInputKindGamepad, data.device, nullptr) == E_POINTER);
    IGameInputReading* reading = nullptr;
    CHECK(SUCCEEDED(input->GetCurrentReading(GameInputKindGamepad, data.device, &reading)));
    CHECK(reading != nullptr && reading->GetInputKind() == GameInputKindGamepad);
    IGameInputDevice* readingDevice = nullptr;
    reading->GetDevice(&readingDevice);
    CHECK(readingDevice == data.device);
    CHECK(!reading->GetGamepadState(nullptr));
    IGameInputRawDeviceReport* report = reinterpret_cast<IGameInputRawDeviceReport*>(reading);
    CHECK(!reading->GetRawReport(&report) && report == nullptr);
    IGameInputReading* unsupportedReading = reading;
    CHECK(input->GetPreviousReading(reading, GameInputKindGamepad, data.device, &unsupportedReading) == E_NOTIMPL);
    CHECK(unsupportedReading == nullptr);
    unsupportedReading = reading;
    CHECK(input->GetTemporalReading(0, data.device, &unsupportedReading) == E_NOTIMPL);
    CHECK(unsupportedReading == nullptr);
    // Hardware is optional on CI; exercise the polling path without assuming a device.
    GameInputGamepadState gamepad = {};
    (void)reading->GetGamepadState(&gamepad);
    // Zero and null rumble requests must be safe with or without a physical controller.
    GameInputRumbleParams stop = {};
    data.device->SetRumbleState(&stop);
    data.device->SetRumbleState(nullptr);
    readingDevice->Release();
    reading->Release();
    data.device->Release();
    input->Release();
    wchar_t modulePath[32768]{};
    const DWORD pathLength=GetModuleFileNameW(dll,modulePath,32768);
    CHECK(pathLength && pathLength<32768);
    std::wstring logPath(modulePath,pathLength);
    const auto separator=logPath.find_last_of(L"\\/");
    CHECK(separator!=std::wstring::npos);
    logPath.resize(separator+1);
    logPath+=L"gameinput.log";
    CHECK(FreeLibrary(dll) != FALSE);
    if (logging)
    {
        WIN32_FILE_ATTRIBUTE_DATA logInfo = {};
        CHECK(GetFileAttributesExW(logPath.c_str(), GetFileExInfoStandard, &logInfo));
        CHECK(logInfo.nFileSizeHigh != 0 || logInfo.nFileSizeLow != 0);
    }
    std::puts(logging ? "DLL smoke test passed (logging enabled)" : "DLL smoke test passed (logging disabled)");
    return 0;
}
