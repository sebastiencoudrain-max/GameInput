// 1.4: independent consumer of the archived official SDK v2 header. It calls
// the facade only through the official v2 method tables and checks the IIDs,
// the device description layout (against the v1 view) and GameInputInitialize.
#define NOMINMAX
#include <windows.h>
#include <v2/GameInput.h>
#include <atomic>
#include <cstdio>
#include <cstring>
namespace gi2=GameInput::v2;
static_assert(GAMEINPUT_API_VERSION==2,"archived SDK v2 header expected");
// 1.5: same layout as unified/gameinput_v2.hpp.
static_assert(sizeof(gi2::GameInputSensorsState)==48&&sizeof(gi2::GameInputSensorsInfo)==4,"v2 sensor layout");
bool DescribeV1Device(IUnknown* device,uint16_t& vendor,uint16_t& product,const char*& name);
bool V1InterfaceIid(GUID& iid);
using Initialize=HRESULT(WINAPI*)(REFIID,void**);
#define CHECK2(x) do{if(!(x)){std::fprintf(stderr,"unified v2 probe FAIL line %d: %s\n",__LINE__,#x);ok=false;}}while(false)
namespace {
// Values declared by the facade (unified/gameinput_v2.hpp); must equal the official header.
constexpr GUID inputV0{0x11be2a7e,0x4254,0x445a,{0x9c,0x09,0xff,0xc4,0x0f,0x00,0x69,0x18}};
constexpr GUID inputV2{0xbbaa66d2,0x837a,0x40f7,{0xa3,0x03,0x91,0x7d,0x50,0x09,0x55,0xf4}};
constexpr GUID readingV2{0x65f06483,0xdb76,0x40b7,{0xb7,0x45,0xf5,0x91,0xfa,0xe5,0x5f,0xc9}};
constexpr GUID deviceV2{0x39a0c9f2,0xf055,0x4089,{0x96,0xe7,0x25,0xb2,0x75,0x6d,0x30,0x77}};
constexpr GUID effectV2{0xff61096a,0x3373,0x4093,{0xa1,0xdf,0x6d,0x31,0x84,0x6b,0x35,0x11}}; // 1.5
constexpr GUID unknownVersion{0x0badc0de,0x1234,0x4567,{0x89,0xab,0xcd,0xef,0x01,0x23,0x45,0x67}};
struct Enumerated {std::atomic<unsigned> devices{0};std::atomic<unsigned> described{0};};
void CALLBACK onDeviceV2(gi2::GameInputCallbackToken,void* context,gi2::IGameInputDevice* device,uint64_t,gi2::GameInputDeviceStatus now,gi2::GameInputDeviceStatus){
    auto& e=*static_cast<Enumerated*>(context);
    if(!device||!(now&gi2::GameInputDeviceConnected))return;
    ++e.devices;const gi2::GameInputDeviceInfo* info=nullptr;
    if(SUCCEEDED(device->GetDeviceInfo(&info))&&info&&(info->supportedInput&gi2::GameInputKindGamepad))++e.described;
}
void CALLBACK onReadingV2(gi2::GameInputCallbackToken,void*,gi2::IGameInputReading*){}
bool sameObject(IUnknown* a,IUnknown* b){
    IUnknown* x=nullptr;IUnknown* y=nullptr;
    const bool same=SUCCEEDED(a->QueryInterface(__uuidof(IUnknown),reinterpret_cast<void**>(&x)))&&
        SUCCEEDED(b->QueryInterface(__uuidof(IUnknown),reinterpret_cast<void**>(&y)))&&x==y;
    if(x)x->Release();if(y)y->Release();return same;
}
}
bool VerifyV2(HMODULE dll,IUnknown* base,bool fixture){
    bool ok=true;
    CHECK2(__uuidof(gi2::IGameInput)==inputV2);
    CHECK2(__uuidof(gi2::IGameInputReading)==readingV2);
    CHECK2(__uuidof(gi2::IGameInputDevice)==deviceV2);
    CHECK2(__uuidof(gi2::IGameInputForceFeedbackEffect)==effectV2);
    GUID inputV1{};CHECK2(V1InterfaceIid(inputV1));
    // GameInputInitialize: v0/v1/v2 give a usable object of the requested version, exactly
    // what GameInputCreate gives (this facade returns a new object per call, sharing
    // the per-process runtime); other versions are refused.
    auto raw=GetProcAddress(dll,"GameInputInitialize");Initialize init=nullptr;
    static_assert(sizeof(init)==sizeof(raw));std::memcpy(&init,&raw,sizeof(init));
    CHECK2(init!=nullptr);
    if(!init)return false;
    CHECK2(init(inputV2,nullptr)==E_POINTER);
    void* refused=reinterpret_cast<void*>(1);
    CHECK2(init(unknownVersion,&refused)==E_NOINTERFACE&&!refused);
    const GUID* const versions[]={&inputV0,&inputV1,&inputV2};
    for(const GUID* iid:versions){
        void* p=nullptr;
        const HRESULT hr=init(*iid,&p);
        CHECK2(hr==S_OK&&p);
        if(p){
            void* again=nullptr;
            CHECK2(SUCCEEDED(static_cast<IUnknown*>(p)->QueryInterface(*iid,&again))&&again==p);
            if(again)static_cast<IUnknown*>(again)->Release();
            static_cast<IUnknown*>(p)->Release();
        }
    }
    gi2::IGameInput* input=nullptr;
    CHECK2(SUCCEEDED(base->QueryInterface(__uuidof(gi2::IGameInput),reinterpret_cast<void**>(&input)))&&input);
    if(!input)return false;
    CHECK2(sameObject(input,base)&&input->GetCurrentTimestamp()>0);
    if(fixture){
        gi2::IGameInputReading* r=nullptr;gi2::GameInputGamepadState state{};
        CHECK2(input->GetCurrentReading(gi2::GameInputKindGamepad,nullptr,&r)==S_OK&&r);
        if(r){
            CHECK2(r->GetInputKind()==gi2::GameInputKindGamepad&&r->GetTimestamp()>0);
            CHECK2(r->GetGamepadState(&state)&&state.buttons==gi2::GameInputGamepadB&&state.leftTrigger==1&&state.leftThumbstickX==-1);
            gi2::GameInputSensorsState sensors{};
            CHECK2(!r->GetSensorsState(&sensors));
            gi2::IGameInputDevice* device=nullptr;r->GetDevice(&device);
            CHECK2(device!=nullptr);
            if(device){
                const gi2::GameInputDeviceInfo* info=nullptr;
                CHECK2(device->GetDeviceInfo(&info)==S_OK&&info);
                uint16_t vendor=0,product=0;const char* name=nullptr;
                CHECK2(DescribeV1Device(device,vendor,product,name));
                if(info){
                    // Fields spread over the whole structure: a layout mismatch fails here.
                    CHECK2(info->vendorId==vendor&&info->productId==product);
                    CHECK2(info->displayName&&name&&std::strcmp(info->displayName,name)==0);
                    CHECK2((info->supportedInput&gi2::GameInputKindGamepad)&&info->gamepadInfo);
                    CHECK2(!info->sensorsInfo&&!info->uiNavigationInfo&&!info->racingWheelInfo&&!info->pnpPath);
                    // 1.5: Guide is read through XInputGetStateEx (fixture).
                    CHECK2(info->supportedSystemButtons==gi2::GameInputSystemButtonGuide);
                    CHECK2(info->hardwareVersion.major==0&&info->firmwareVersion.major==0);
                    CHECK2(info->controllerAxisCount==0&&info->controllerButtonCount==0&&info->controllerSwitchCount==0);
                    CHECK2(info->forceFeedbackMotorCount==0&&!info->forceFeedbackMotorInfo);
                    gi2::IGameInputDevice* found=nullptr;
                    CHECK2(input->FindDeviceFromId(&info->deviceId,&found)==S_OK&&found&&sameObject(found,device));
                    if(found)found->Release();
                }
                CHECK2(device->GetDeviceStatus()&gi2::GameInputDeviceConnected);
                gi2::GameInputHapticInfo haptic{};
                CHECK2(device->GetHapticInfo(&haptic)==static_cast<HRESULT>(0x838a000aL));
                uint32_t size=7;
                CHECK2(device->DirectInputEscape(0,nullptr,0,nullptr,0,&size)==E_NOTIMPL&&size==0);
                gi2::IGameInputForceFeedbackEffect* effect=reinterpret_cast<gi2::IGameInputForceFeedbackEffect*>(1);
                CHECK2(FAILED(device->CreateForceFeedbackEffect(0,nullptr,&effect))&&!effect);
                device->Release();
            }
            gi2::IGameInputReading* previous=nullptr;
            const HRESULT adjacent=input->GetPreviousReading(r,gi2::GameInputKindGamepad,nullptr,&previous);
            CHECK2(adjacent==S_OK||adjacent==static_cast<HRESULT>(0x838a0003L)); // GAMEINPUT_E_READING_NOT_FOUND
            if(previous)previous->Release();
            r->Release();
        }
        Enumerated e;gi2::GameInputCallbackToken deviceToken=0,readingToken=0;
        CHECK2(input->RegisterDeviceCallback(nullptr,gi2::GameInputKindGamepad,gi2::GameInputDeviceConnected,
            gi2::GameInputBlockingEnumeration,&e,onDeviceV2,&deviceToken)==S_OK&&deviceToken);
        CHECK2(e.devices>0&&e.described==e.devices);
        CHECK2(input->RegisterReadingCallback(nullptr,gi2::GameInputKindGamepad,nullptr,onReadingV2,&readingToken)==S_OK&&readingToken);
        CHECK2(input->UnregisterCallback(deviceToken)&&input->UnregisterCallback(readingToken));
        gi2::IGameInputDispatcher* dispatcher=nullptr;
        CHECK2(input->CreateDispatcher(&dispatcher)==S_OK&&dispatcher);
        if(dispatcher){CHECK2(!dispatcher->Dispatch(0));dispatcher->Release();}
        if(ok)std::puts("Unified SDK v2 view and GameInputInitialize PASS (fixture)");
    }else{
        // Not the synthetic fixture: focus handling is off by default (logged as mode=ignore).
        input->SetFocusPolicy(gi2::GameInputDefaultFocusPolicy);
        if(ok)std::puts("Unified SDK v2 identity and GameInputInitialize PASS");
    }
    input->Release();
    return ok;
}
