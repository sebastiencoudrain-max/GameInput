// Independent binary client: only the official v1 SDK header is included.
#define NOMINMAX
#include <windows.h>
#include <v1/GameInput.h>
#include <cstdio>
#include <cstring>

using namespace GameInput::v1;
using Factory = HRESULT (WINAPI*)(IUnknown**);
// A separate TU compiled against the archived v0 SDK retrieves the virtual
// legacy reading and QIs v1. This keeps hardware-free v1 vtable coverage.
HRESULT LegacyReadingView(IUnknown* input, void** out);
void CALLBACK ReadEvent(GameInputCallbackToken, void*, IGameInputReading*) {}
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)
const IID LegacyInput = {0x11be2a7e,0x4254,0x445a,{0x9c,0x09,0xff,0xc4,0x0f,0x00,0x69,0x18}};
const IID LegacyDevice = {0x31dd86fb,0x4c1b,0x408a,{0x86,0x8f,0x43,0x9b,0x3c,0xd4,0x71,0x25}};
const IID LegacyReading = {0x2156947a,0xe1fa,0x4de0,{0xa3,0x0b,0xd8,0x12,0x93,0x1d,0xbd,0x8d}};
const IID Foreign = {0x12345678,0,0,{}};

template<class T>
int Identity(T* view, REFIID legacyId)
{
    void* canonical = nullptr;
    void* legacy = nullptr;
    void* roundtrip = nullptr;
    void* unknown = nullptr;
    CHECK(view->QueryInterface(__uuidof(IUnknown), &canonical) == S_OK && canonical);
    CHECK(view->QueryInterface(legacyId, &legacy) == S_OK && legacy && legacy != view);
    auto* old = static_cast<IUnknown*>(legacy);
    CHECK(old->QueryInterface(__uuidof(T), &roundtrip) == S_OK && roundtrip == view);
    CHECK(old->QueryInterface(__uuidof(IUnknown), &unknown) == S_OK && unknown == canonical);
    CHECK(view->QueryInterface(__uuidof(T), nullptr) == E_POINTER);
    void* rejected = view;
    CHECK(view->QueryInterface(Foreign, &rejected) == E_NOINTERFACE && rejected == nullptr);
    static_cast<IUnknown*>(unknown)->Release();
    static_cast<T*>(roundtrip)->Release();
    old->Release();
    static_cast<IUnknown*>(canonical)->Release();
    return 0;
}

void CALLBACK Enumerate(GameInputCallbackToken, void* context, IGameInputDevice* device, uint64_t,
    GameInputDeviceStatus current, GameInputDeviceStatus)
{
    auto& saved = *static_cast<IGameInputDevice**>(context);
    if (!saved && (current & GameInputDeviceConnected))
    {
        device->AddRef();
        saved = device;
    }
}

int Run(const wchar_t* path, bool multi)
{
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT2XINPUT_MULTIPAD", multi ? L"1" : L"0"));
    HMODULE dll = LoadLibraryW(path);
    CHECK(dll);
    auto factory = reinterpret_cast<Factory>(GetProcAddress(dll, "GameInputCreate"));
    CHECK(factory);
    IUnknown* legacy = nullptr;
    CHECK(factory(&legacy) == S_OK && legacy);
    void* raw = nullptr;
    CHECK(legacy->QueryInterface(IID_IGameInput, &raw) == S_OK && raw);
    auto* input = static_cast<IGameInput*>(raw);
    CHECK(Identity(input, LegacyInput) == 0);
    CHECK(input->GetCurrentTimestamp() > 0);
    IGameInputDevice* device = nullptr;
    IGameInputReading* reading = nullptr;
    const APP_LOCAL_DEVICE_ID id = {static_cast<uint8_t>(multi ? 2 : 1)};
    CHECK(input->FindDeviceFromId(&id, &device) == S_OK && device);
    CHECK(Identity(device, LegacyDevice) == 0);
    const GameInputDeviceInfo* info = nullptr;
    CHECK(device->GetDeviceInfo(&info) == S_OK && info && info->gamepadInfo && info->displayName);
    CHECK(device->GetDeviceInfo(nullptr) == E_POINTER);
    CHECK(info->supportedInput == GameInputKindGamepad && std::memcmp(&id, &info->deviceId, sizeof(id)) == 0);
    CHECK(info->controllerAxisCount == 0 && !info->controllerAxisInfo);
    CHECK(info->controllerButtonCount == 0 && !info->controllerButtonInfo);
    CHECK(info->supportedRumbleMotors == (GameInputRumbleLowFrequency | GameInputRumbleHighFrequency));
    device->GetDeviceStatus();
    device->SetRumbleState(nullptr);
    IGameInputForceFeedbackEffect* effect = reinterpret_cast<IGameInputForceFeedbackEffect*>(1);
    CHECK(FAILED(device->CreateForceFeedbackEffect(0, nullptr, &effect)) && !effect);
    CHECK(!device->IsForceFeedbackMotorPoweredOn(0));
    device->SetForceFeedbackMotorGain(0, 0.5f);

    GameInputCallbackToken token = 0;
    IGameInputDevice* enumerated = nullptr;
    CHECK(input->RegisterDeviceCallback(device, GameInputKindGamepad, GameInputDeviceConnected,
        GameInputBlockingEnumeration, &enumerated, Enumerate, &token) == S_OK && token);
    if (!multi) CHECK(enumerated == device);
    if (enumerated) { CHECK(enumerated == device); enumerated->Release(); }
    input->StopCallback(token);
    CHECK(input->UnregisterCallback(token) == multi);

    CHECK(input->GetCurrentReading(GameInputKindGamepad, nullptr, nullptr) == E_POINTER);
    CHECK(input->GetCurrentReading(GameInputKindKeyboard, nullptr, &reading) == GAMEINPUT_E_READING_NOT_FOUND && !reading);
    if (!multi)
    {
        const HRESULT current = input->GetCurrentReading(GameInputKindGamepad, nullptr, &reading);
        if (FAILED(current))
        {
            CHECK(!reading);
            CHECK(current == GAMEINPUT_E_READING_NOT_FOUND || current == GAMEINPUT_E_DEVICE_DISCONNECTED ||
                  HRESULT_FACILITY(current) == FACILITY_WIN32);
            void* view = nullptr;
            CHECK(LegacyReadingView(legacy, &view) == S_OK && view);
            reading = static_cast<IGameInputReading*>(view);
        }
        else CHECK(reading);
        CHECK(Identity(reading, LegacyReading) == 0);
        CHECK(reading->GetInputKind() == GameInputKindGamepad);
        IGameInputDevice* owner = nullptr;
        reading->GetDevice(&owner);
        CHECK(owner == device);
        owner->Release();
        CHECK(reading->GetControllerAxisCount() == 0 && reading->GetControllerButtonCount() == 0 &&
            reading->GetControllerSwitchCount() == 0 && reading->GetKeyCount() == 0);
        GameInputGamepadState state{};
        reading->GetGamepadState(&state); // no physical hardware required
        CHECK(!reading->GetGamepadState(nullptr));
        CHECK(!reading->GetMouseState(nullptr));
        CHECK(!reading->GetArcadeStickState(nullptr));
        CHECK(!reading->GetFlightStickState(nullptr));
        CHECK(!reading->GetRacingWheelState(nullptr));
        CHECK(!reading->GetUiNavigationState(nullptr));
        IGameInputReading* previous = reinterpret_cast<IGameInputReading*>(1);
        const HRESULT prev = input->GetPreviousReading(reading, GameInputKindGamepad, device, &previous);
        if (SUCCEEDED(prev)) { CHECK(previous); previous->Release(); }
        else CHECK(!previous && (prev == GAMEINPUT_E_REFERENCE_READING_TOO_OLD || prev == GAMEINPUT_E_READING_NOT_FOUND ||
            prev == GAMEINPUT_E_DEVICE_DISCONNECTED || HRESULT_FACILITY(prev) == FACILITY_WIN32));
        reading->Release();
    }
    token = 99;
    CHECK(input->RegisterReadingCallback(nullptr, GameInputKindGamepad, nullptr, nullptr, &token) == E_POINTER && !token);
    CHECK(input->RegisterReadingCallback(nullptr, GameInputKindGamepad, nullptr, ReadEvent, &token) == S_OK && token);
    input->StopCallback(token);
    CHECK(input->UnregisterCallback(token));
    token = 99;
    CHECK(input->RegisterSystemButtonCallback(nullptr, static_cast<GameInputSystemButtons>(0), nullptr, nullptr, &token) == E_NOTIMPL && !token);
    token = 99;
    CHECK(input->RegisterKeyboardLayoutCallback(nullptr, nullptr, nullptr, &token) == E_NOTIMPL && !token);
    IGameInputDispatcher* dispatcher = reinterpret_cast<IGameInputDispatcher*>(1);
    CHECK(input->CreateDispatcher(&dispatcher) == E_NOTIMPL && !dispatcher);
    IGameInputDevice* missing = reinterpret_cast<IGameInputDevice*>(1);
    CHECK(input->FindDeviceFromPlatformString(L"missing", &missing) == E_NOTIMPL && !missing);
    input->SetFocusPolicy(GameInputDefaultFocusPolicy);
    legacy->Release();
    input->Release();
    CHECK(device->GetDeviceInfo(&info) == S_OK && info->gamepadInfo);
    device->Release();
    CHECK(FreeLibrary(dll));
    return 0;
}
int wmain(int argc, wchar_t** argv)
{
    CHECK(argc == 2);
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT2XINPUT_LOG", L"0"));
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT2XINPUT_HOTPLUG", L"0"));
    for (unsigned i = 0; i < 10; ++i)
    {
        CHECK(Run(argv[1], false) == 0);
        CHECK(Run(argv[1], true) == 0);
    }
    std::puts("Official SDK v1 DLL client: 20 load/unload cycles, identity, device info, v1 calls and explicit failures passed.");
    return 0;
}
