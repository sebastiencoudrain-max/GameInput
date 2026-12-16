// Independent archived SDK v0 consumer. No SDL imports.
#define NOMINMAX
#include <windows.h>
#include <v0/GameInput.h>
#include <cstdio>
#include <cstring>
#include <cwchar>
using Factory=HRESULT(WINAPI*)(IGameInput**);
using Command=HRESULT(WINAPI*)();
bool VerifyV1(IUnknown* base,bool fixture);
template<class T>T proc(HMODULE dll,const char* name){
    auto raw=GetProcAddress(dll,name);T p=nullptr;static_assert(sizeof(p)==sizeof(raw));
    std::memcpy(&p,&raw,sizeof(p));return p;
}
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"unified probe FAIL line %d: %s\n",__LINE__,#x);return 1;}}while(false)
struct Enumeration {unsigned count=0;};
void CALLBACK onDevice(GameInputCallbackToken,void* context,IGameInputDevice* device,
    uint64_t,GameInputDeviceStatus now,GameInputDeviceStatus){
    if(device&&(now&GameInputDeviceConnected))++static_cast<Enumeration*>(context)->count;
}
int wmain(int argc,wchar_t** argv){
    CHECK(argc==3);
    const bool synthetic=std::wcscmp(argv[2],L"synthetic")==0;
    const bool invalid=std::wcscmp(argv[2],L"invalid")==0;
    const bool missing=std::wcscmp(argv[2],L"missing")==0;
    CHECK(!GetModuleHandleW(L"SDL3.dll"));
    auto dll=LoadLibraryW(argv[1]);CHECK(dll&&!GetModuleHandleW(L"SDL3.dll"));
    auto factory=proc<Factory>(dll,"GameInputCreate");
    auto pump=proc<Command>(dll,"GameInputUnifiedPump");
    auto shutdown=proc<Command>(dll,"GameInputUnifiedShutdown");
    CHECK(factory&&pump&&shutdown);
    IGameInput* input=nullptr;
    auto hr=factory(&input);
    if(invalid||missing){
        CHECK(FAILED(hr)&&!input&&!GetModuleHandleW(L"SDL3.dll"));
        if(invalid)CHECK(hr==E_INVALIDARG);
        std::printf("explicit backend failure PASS hr=%08lx\n",static_cast<unsigned long>(hr));
        return 0;
    }
    CHECK(hr==S_OK&&input&&!GetModuleHandleW(L"SDL3.dll"));
    CHECK(pump()==S_OK&&input->GetCurrentTimestamp()>0);
    CHECK(VerifyV1(static_cast<IUnknown*>(input),synthetic));
    if(synthetic){
        Enumeration enumeration;
        GameInputCallbackToken token=0;
        CHECK(input->RegisterDeviceCallback(nullptr,GameInputKindGamepad,
            GameInputDeviceConnected,GameInputBlockingEnumeration,&enumeration,onDevice,&token)==S_OK);
        CHECK(token&&enumeration.count==2&&input->UnregisterCallback(token,1000000));
        IGameInputReading* reading=nullptr;CHECK(input->GetCurrentReading(GameInputKindGamepad,nullptr,&reading)==S_OK&&reading);
        GameInputGamepadState state{};CHECK(reading->GetGamepadState(&state)&&state.buttons==GameInputGamepadB&&
            state.leftThumbstickX==-1&&state.leftThumbstickY==1&&state.leftTrigger==1);
        IGameInputDevice* device=nullptr;reading->GetDevice(&device);CHECK(device);
        const auto info=device->GetDeviceInfo();CHECK(info&&info->vendorId==0&&info->productId==0);
        IGameInputDevice* found=nullptr;CHECK(input->FindDeviceFromId(&info->deviceId,&found)==S_OK&&found==device);
        GameInputRumbleParams vibration{.1f,.2f,.3f,.4f};device->SetRumbleState(&vibration);CHECK(pump()==S_OK);
        device->SetRumbleState(nullptr);CHECK(pump()==S_OK);
        found->Release();device->Release();reading->Release();
    }
    CHECK(shutdown()==S_OK&&shutdown()==S_FALSE&&!GetModuleHandleW(L"SDL3.dll"));
    input->Release();
    CHECK(FAILED(factory(&input))&&!input);
    FreeLibrary(dll);
    std::puts(synthetic?"Unified synthetic XInput COM v0/v1 PASS":"Unified native XInput without SDL3.dll PASS");
    return 0;
}
