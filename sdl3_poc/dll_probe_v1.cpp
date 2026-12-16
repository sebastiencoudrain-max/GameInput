// Independent official archived SDK v1 consumer; no implementation headers.
#define NOMINMAX
#include <windows.h>
#include <v1/GameInput.h>
#include <cstdio>
using namespace GameInput::v1;
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"v1 FAIL line %d: %s\n",__LINE__,#x);return false;}}while(false)
bool ProbeV1(IUnknown* legacy,IUnknown* expectedDevice,bool pressed) {
    IGameInput* input=nullptr;
    CHECK(legacy->QueryInterface(__uuidof(IGameInput),reinterpret_cast<void**>(&input))==S_OK&&input);
    IUnknown* canonical=nullptr;CHECK(input->QueryInterface(__uuidof(IUnknown),reinterpret_cast<void**>(&canonical))==S_OK);
    CHECK(canonical==legacy);canonical->Release();
    IGameInputReading* reading=nullptr;CHECK(input->GetCurrentReading(GameInputKindGamepad,nullptr,&reading)==S_OK&&reading);
    GameInputGamepadState state{};CHECK(reading->GetGamepadState(&state)&&!reading->GetGamepadState(nullptr));
    CHECK(bool(state.buttons&GameInputGamepadA)==pressed);
    IGameInputDevice* device=nullptr;reading->GetDevice(&device);CHECK(device);
    CHECK(device->QueryInterface(__uuidof(IUnknown),reinterpret_cast<void**>(&canonical))==S_OK&&canonical==expectedDevice);
    canonical->Release();
    const GameInputDeviceInfo* info=nullptr;CHECK(device->GetDeviceInfo(&info)==S_OK&&info&&info->gamepadInfo);
    CHECK(info->vendorId==0x1234&&info->productId==0x5a04&&info->supportedInput==GameInputKindGamepad);
    IGameInputDevice* found=nullptr;CHECK(input->FindDeviceFromId(&info->deviceId,&found)==S_OK&&found==device);
    found->Release();
    GameInputCallbackToken token=99;CHECK(input->RegisterReadingCallback(nullptr,GameInputKindGamepad,nullptr,nullptr,&token)==E_NOTIMPL&&token==0);
    device->Release();reading->Release();input->Release();
    std::puts("Official SDK v1 virtual reading/identity PASS");
    return true;
}
