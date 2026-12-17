// Separate official v0 SDK translation unit: no version-name collisions.
#define NOMINMAX
#include <windows.h>
#include <v0/GameInput.h>
namespace {
void CALLBACK EnumerateLegacy(GameInputCallbackToken, void* context, IGameInputDevice* device,
    uint64_t, GameInputDeviceStatus current, GameInputDeviceStatus)
{
    auto& saved = *static_cast<IGameInputDevice**>(context);
    if (!saved && (current & GameInputDeviceConnected)) { device->AddRef(); saved = device; }
}
const IID ReadingV1 = {0x86318e60,0x0b3c,0x40d6,{0xbe,0xfa,0xc6,0x2f,0x2d,0x95,0x27,0x24}};
}
HRESULT LegacyReadingView(IUnknown* unknown, void** out)
{
    if (!out) return E_POINTER;
    *out = nullptr;
    IGameInput* input = nullptr;
    HRESULT hr = unknown->QueryInterface(__uuidof(IGameInput), reinterpret_cast<void**>(&input));
    if (FAILED(hr)) return hr;
    IGameInputDevice* device = nullptr;
    GameInputCallbackToken token = 0;
    hr = input->RegisterDeviceCallback(nullptr, GameInputKindGamepad, GameInputDeviceConnected,
        GameInputBlockingEnumeration, &device, EnumerateLegacy, &token);
    if (SUCCEEDED(hr) && device)
    {
        IGameInputReading* reading = nullptr;
        hr = input->GetCurrentReading(GameInputKindGamepad, device, &reading);
        if (SUCCEEDED(hr) && reading) { hr = reading->QueryInterface(ReadingV1, out); reading->Release(); }
        device->Release();
    }
    else if (SUCCEEDED(hr)) hr = E_FAIL;
    input->Release();
    return hr;
}
