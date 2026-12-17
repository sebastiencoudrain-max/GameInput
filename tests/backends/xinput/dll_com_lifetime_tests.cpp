// Independent client of the actual exported DLL, no hardware required.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "../../../backends/xinput/integration/gameinput.h"
#include <windows.h>
#include <cstdio>

using CreateFn = HRESULT (WINAPI*)(IGameInput**);
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)

void CALLBACK Retain(GameInputCallbackToken, void* context, IGameInputDevice* device, uint64_t,
    GameInputDeviceStatus current, GameInputDeviceStatus)
{
    auto& saved = *static_cast<IGameInputDevice**>(context);
    if (!saved && (current & GameInputDeviceConnected))
    {
        device->AddRef();
        saved = device;
    }
}

int Exercise(const wchar_t* path, bool multi)
{
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT2XINPUT_MULTIPAD", multi ? L"1" : L"0"));
    HMODULE dll = LoadLibraryW(path);
    CHECK(dll);
    auto create = reinterpret_cast<CreateFn>(GetProcAddress(dll, "GameInputCreate"));
    CHECK(create && create(nullptr) == E_POINTER);
    IGameInput* a = nullptr;
    IGameInput* b = nullptr;
    CHECK(create(&a) == S_OK && a);
    CHECK(create(&b) == S_OK && b == a);
    CHECK(a->AddRef() == 4 && a->Release() == 3); // anchor + a + b
    void* raw = nullptr;
    CHECK(a->QueryInterface(__uuidof(IUnknown), &raw) == S_OK && raw);
    auto* identity = static_cast<IUnknown*>(raw);
    raw = nullptr;
    CHECK(identity->QueryInterface(__uuidof(IGameInput), &raw) == S_OK && raw == a);
    CHECK(static_cast<IGameInput*>(raw)->Release() == 4);
    CHECK(identity->Release() == 3);
    CHECK(b->Release() == 2);

    IGameInputDevice* device = nullptr;
    IGameInputReading* sample = nullptr;
    if (multi)
    {
        // Fixed logical slot IDs can be found with no physical gamepad.
        const APP_LOCAL_DEVICE_ID id = {2};
        CHECK(a->FindDeviceFromId(&id, &device) == S_OK && device);
    }
    else
    {
        GameInputCallbackToken token = 0;
        CHECK(a->RegisterDeviceCallback(nullptr, GameInputKindGamepad, GameInputDeviceConnected,
            GameInputBlockingEnumeration, &device, Retain, &token) == S_OK && device && token);
        CHECK(a->GetCurrentReading(GameInputKindGamepad, device, &sample) == S_OK && sample);
        CHECK(sample->AddRef() == 3 && sample->Release() == 2);
    }
    CHECK(a->Release() == 1); // internal singleton anchor remains
    raw = nullptr;
    CHECK(device->QueryInterface(__uuidof(IUnknown), &raw) == S_OK && raw);
    CHECK(static_cast<IUnknown*>(raw)->Release() == 2 && device->GetDeviceInfo());
    if (sample)
    {
        raw = nullptr;
        CHECK(sample->QueryInterface(__uuidof(IGameInputReading), &raw) == S_OK && raw == sample);
        CHECK(static_cast<IGameInputReading*>(raw)->Release() == 2);
        IGameInputDevice* fromReading = nullptr;
        sample->GetDevice(&fromReading);
        CHECK(fromReading == device && fromReading->Release() == 2);
        CHECK(sample->Release() == 1);
    }
    CHECK(device->Release() == 1);

    // Reacquire from the same singleton after the last client release.
    IGameInput* reacquired = nullptr;
    CHECK(create(&reacquired) == S_OK && reacquired == a && reacquired->Release() == 1);
    CHECK(FreeLibrary(dll));
    HMODULE mapped = nullptr;
    CHECK(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(create), &mapped) || mapped != dll);
    return 0;
}

int wmain(int argc, wchar_t** argv)
{
    CHECK(argc == 2);
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT2XINPUT_LOG", L"0"));
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT2XINPUT_HOTPLUG", L"0"));
    for (unsigned i = 0; i < 10; ++i)
    {
        CHECK(Exercise(argv[1], false) == 0);
        CHECK(Exercise(argv[1], true) == 0);
    }
    std::puts("20 DLL load/unload cycles with factory identity, client reference ownership and children retained after input Release passed.");
    return 0;
}
