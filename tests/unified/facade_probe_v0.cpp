// Independent archived SDK v0 consumer. No SDL imports.
#define NOMINMAX
#include <windows.h>
#include <v0/GameInput.h>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <atomic>
#include <string>
#include "callback_facade_test.hpp"
using Factory=HRESULT(WINAPI*)(IGameInput**);
using Command=HRESULT(WINAPI*)();
using ReadBackend=HRESULT(WINAPI*)(UINT32*);
bool VerifyV1(IUnknown* base,bool fixture);
bool VerifyV2(HMODULE dll,IUnknown* base,bool fixture);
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
struct Counter {std::atomic<unsigned> calls{0};};
void CALLBACK countReading(GameInputCallbackToken,void* context,IGameInputReading* reading,bool){
    if(reading)++static_cast<Counter*>(context)->calls;
}
void CALLBACK countDevice(GameInputCallbackToken,void* context,IGameInputDevice*,uint64_t,GameInputDeviceStatus,GameInputDeviceStatus){
    ++static_cast<Counter*>(context)->calls;
}
void CALLBACK countGuide(GameInputCallbackToken,void* context,IGameInputDevice*,uint64_t,bool){
    ++static_cast<Counter*>(context)->calls;
}
// 1.5: Guide edges and per-device battery.
struct GuideLog {std::atomic<unsigned> presses{0},releases{0};};
void CALLBACK onGuide(GameInputCallbackToken,void* context,IGameInputDevice* device,uint64_t,bool pressed){
    if(device)++(pressed?static_cast<GuideLog*>(context)->presses:static_cast<GuideLog*>(context)->releases);
}
struct Devices {IGameInputDevice* items[4]{};unsigned count=0;};
void CALLBACK collectDevice(GameInputCallbackToken,void* context,IGameInputDevice* device,uint64_t,GameInputDeviceStatus now,GameInputDeviceStatus){
    auto& d=*static_cast<Devices*>(context);
    if(device&&(now&GameInputDeviceConnected)&&d.count<4){device->AddRef();d.items[d.count++]=device;}
}
void CALLBACK gatedV0(GameInputCallbackToken token,void* context,IGameInputDevice*,uint64_t,GameInputDeviceStatus,GameInputDeviceStatus){
    static_cast<CallbackGate*>(context)->arrive(token);
}
int wmain(int argc,wchar_t** argv){
    CHECK(argc==3);
    const std::wstring kind=argv[2];
    const bool synthetic=kind==L"synthetic";
    const bool empty=kind==L"auto-empty";
    const bool invalid=kind==L"invalid"||kind==L"auto-invalid-priority"||kind==L"auto-invalid-fallback"||kind==L"hybrid-invalid"||kind==L"hybrid-invalid-options";
    const bool missing=kind==L"missing"||kind==L"auto-no-fallback"||kind==L"auto-both-fail"||kind==L"auto-xinput-no-fallback"||kind==L"hybrid-missing";
    CHECK(!GetModuleHandleW(L"SDL3.dll"));
    auto dll=LoadLibraryW(argv[1]);CHECK(dll&&!GetModuleHandleW(L"SDL3.dll"));
    auto factory=proc<Factory>(dll,"GameInputCreate");
    auto pump=proc<Command>(dll,"GameInputUnifiedPump");
    auto shutdown=proc<Command>(dll,"GameInputUnifiedShutdown");
    auto backend=proc<ReadBackend>(dll,"GameInputUnifiedGetBackend");
    UINT32 selected=99;
    CHECK(factory&&pump&&shutdown&&backend);
    CHECK(backend(nullptr)==E_POINTER&&backend(&selected)==S_FALSE&&selected==0);
    IGameInput* input=nullptr;
    auto hr=factory(&input);
    if(invalid||missing){
        CHECK(FAILED(hr)&&!input&&!GetModuleHandleW(L"SDL3.dll"));
        CHECK(backend(&selected)==S_FALSE&&selected==0);
        if(invalid)CHECK(hr==E_INVALIDARG);
        else CHECK(hr==HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND));
        std::printf("explicit backend failure PASS hr=%08lx\n",static_cast<unsigned long>(hr));
        return 0;
    }
    CHECK(hr==S_OK&&input&&!GetModuleHandleW(L"SDL3.dll"));
    CHECK(backend(&selected)==S_OK&&selected==1);
    CHECK(pump()==S_OK&&input->GetCurrentTimestamp()>0);
    CHECK(VerifyV1(static_cast<IUnknown*>(input),synthetic));
    // 1.4: IIDs taken from the public contract, checked here against the official v0 header.
    static const GUID inputV0{0x11be2a7e,0x4254,0x445a,{0x9c,0x09,0xff,0xc4,0x0f,0x00,0x69,0x18}};
    CHECK(__uuidof(IGameInput)==inputV0);
    CHECK(VerifyV2(dll,static_cast<IUnknown*>(input),synthetic));
    if(empty){
        IGameInputReading* reading=nullptr;
        CHECK(input->GetCurrentReading(GameInputKindGamepad,nullptr,&reading)==GAMEINPUT_E_READING_NOT_FOUND&&!reading);
        CHECK(backend(&selected)==S_OK&&selected==1);
        std::puts("Auto retains healthy XInput with zero controllers PASS");
    }
    // Updating the sidecar after successful startup cannot change ownership.
    std::wstring ini=argv[1];
    const auto slash=ini.find_last_of(L"\\/");
    CHECK(slash!=std::wstring::npos);
    ini.resize(slash+1);ini+=L"gameinput.ini";
    CHECK(WritePrivateProfileStringW(L"Backend",L"Mode",L"SDL3",ini.c_str()));
    IGameInput* again=nullptr;
    CHECK(factory(&again)==S_OK&&again&&backend(&selected)==S_OK&&selected==1&&!GetModuleHandleW(L"SDL3.dll"));
    again->Release();
    std::puts("Backend sticky after INI change PASS");
    if(synthetic){
        CHECK(verifyCallbackBarrier([&](CallbackGate& gate,std::uint64_t& token){
            GameInputCallbackToken t=0;
            const auto result=input->RegisterDeviceCallback(nullptr,GameInputKindGamepad,GameInputDeviceConnected,
                GameInputBlockingEnumeration,&gate,gatedV0,&t);
            token=t;return result==S_OK;
        },[&](std::uint64_t t){return !input->UnregisterCallback(t,0);},
          [&](std::uint64_t t){return input->UnregisterCallback(t,5000000);}));
        CHECK(pump()==S_OK);
        std::puts("Unified SDK v0 callback timeout barrier PASS");
        // An independent COM scope is released after async registration returns,
        // never while a method on the same COM object is still executing.
        IGameInput* scoped=nullptr;
        CHECK(factory(&scoped)==S_OK&&scoped);
        CallbackGate releaseGate;auto entered=releaseGate.entered.get_future();
        GameInputCallbackToken scopedToken=0;
        CHECK(scoped->RegisterDeviceCallback(nullptr,GameInputKindGamepad,GameInputDeviceConnected,
            GameInputAsyncEnumeration,&releaseGate,gatedV0,&scopedToken)==S_OK&&scopedToken);
        using namespace std::chrono_literals;
        if(entered.wait_for(5s)!=std::future_status::ready){
            releaseGate.release.set_value();
            std::fputs("Async enumeration did not enter\n",stderr);std::exit(1);
        }
        CHECK(entered.get()==scopedToken);
        auto releasing=std::async(std::launch::async,[scoped]{return scoped->Release();});
        const bool returned=releasing.wait_for(2s)==std::future_status::ready;
        // Keep the game-owned context alive until the admitted call returns.
        releaseGate.release.set_value();
        CHECK(releasing.get()==0&&returned);
        CHECK(pump()==S_OK&&releaseGate.calls==1);
        std::puts("Unified final COM Release nonblocking with admitted callback PASS");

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

        // 1.2: registrations that returned E_NOTIMPL until 1.1 are accepted.
        Counter analog,keyboard,controller,guide;
        GameInputCallbackToken analogToken=0,keyboardToken=0,controllerToken=0,guideToken=0;
        CHECK(input->RegisterReadingCallback(nullptr,GameInputKindGamepad,0.25f,&analog,countReading,&analogToken)==S_OK&&analogToken);
        CHECK(input->RegisterReadingCallback(nullptr,GameInputKindKeyboard,0.0f,&keyboard,countReading,&keyboardToken)==S_OK&&keyboardToken);
        GameInputCallbackToken negativeToken=0,invalidToken=5;
        CHECK(input->RegisterReadingCallback(nullptr,GameInputKindGamepad,-1.0f,&analog,countReading,&negativeToken)==S_OK&&negativeToken);
        CHECK(input->RegisterReadingCallback(nullptr,GameInputKindGamepad,0.25f,&analog,nullptr,&invalidToken)==E_INVALIDARG&&invalidToken==0);
        CHECK(input->RegisterDeviceCallback(nullptr,GameInputKindController,GameInputDeviceConnected,
            GameInputBlockingEnumeration,&controller,countDevice,&controllerToken)==S_OK&&controllerToken);
        CHECK(controller.calls==0); // blocking enumeration reports no non-gamepad device
        CHECK(input->RegisterGuideButtonCallback(nullptr,&guide,countGuide,&guideToken)==S_OK&&guideToken);
        GameInputCallbackToken nullToken=7;
        CHECK(input->RegisterGuideButtonCallback(nullptr,&guide,nullptr,&nullToken)==E_INVALIDARG&&nullToken==0);
        CHECK(pump()==S_OK&&pump()==S_OK);
        CHECK(keyboard.calls==0&&controller.calls==0&&guide.calls==0);
        input->StopCallback(guideToken);
        CHECK(input->UnregisterCallback(analogToken,1000000)&&input->UnregisterCallback(negativeToken,1000000)&&
            input->UnregisterCallback(keyboardToken,1000000)&&input->UnregisterCallback(controllerToken,1000000)&&
            input->UnregisterCallback(guideToken,1000000));
        std::printf("Unified SDK v0 1.2 registrations PASS (threshold readings=%u, inert guide/non-gamepad)\n",analog.calls.load());

        // 1.3: SetFocusPolicy. The fixture DLL reads GAMEINPUT_UNIFIED_TEST_FOREGROUND.
        const auto current=[&](GameInputGamepadState& out,uint64_t& sequence)->IGameInputReading*{
            IGameInputReading* r=nullptr;
            if(input->GetCurrentReading(GameInputKindGamepad,nullptr,&r)!=S_OK||!r)return nullptr;
            out={};r->GetGamepadState(&out);sequence=r->GetSequenceNumber(GameInputKindGamepad);return r;
        };
        const auto focusPump=[&](const wchar_t* where){return SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_FOREGROUND",where)&&pump()==S_OK;};
        GameInputGamepadState seen{};uint64_t seq0=0,seq1=0;
        CHECK(focusPump(L"bg"));                                   // no policy requested yet: unchanged
        IGameInputReading* before=current(seen,seq0);CHECK(before&&seen.buttons!=0);
        input->SetFocusPolicy(GameInputDefaultFocusPolicy);
        CHECK(focusPump(L"bg"));                                   // never seen in front: still unchanged
        {IGameInputReading* r=current(seen,seq1);CHECK(r&&seen.buttons!=0&&seq1==seq0);r->Release();}
        CHECK(focusPump(L"fg"));
        CHECK(SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_CAPTURE_RUMBLE",L"1")&&SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_MOTOR0",L"-")&&
            SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_MOTOR1",L"-"));
        CHECK(focusPump(L"bg"));                                   // background: rest state as a NEW reading
        IGameInputReading* rest=current(seen,seq1);
        CHECK(rest&&seen.buttons==0&&seen.leftTrigger==0&&seen.leftThumbstickX==0&&seen.leftThumbstickY==0&&seq1>seq0);
        {IGameInputReading* next=nullptr;CHECK(input->GetNextReading(before,GameInputKindGamepad,nullptr,&next)==S_OK&&next);next->Release();}
        {   // Haptics disabled: a start requested in background never reaches the motor.
            IGameInputDevice* pad=nullptr;rest->GetDevice(&pad);CHECK(pad);
            GameInputRumbleParams strong{1.f,1.f,0.f,0.f};pad->SetRumbleState(&strong);CHECK(pump()==S_OK&&pump()==S_OK);
            wchar_t m0[4]{},m1[4]{};GetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_MOTOR0",m0,4);GetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_MOTOR1",m1,4);
            CHECK(m0[0]!=L'1'&&m1[0]!=L'1');
            pad->SetRumbleState(nullptr);pad->Release();
        }
        CHECK(focusPump(L"unknown"));                              // fail-open: real state again
        {IGameInputReading* r=current(seen,seq0);CHECK(r&&seen.buttons!=0&&seq0>seq1);r->Release();}
        input->SetFocusPolicy(static_cast<GameInputFocusPolicy>(0x40)); // EnableBackgroundInput
        CHECK(focusPump(L"bg"));
        {IGameInputReading* r=current(seen,seq1);CHECK(r&&seen.buttons!=0);r->Release();}
        rest->Release();before->Release();
        CHECK(SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_FOREGROUND",nullptr)&&SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_CAPTURE_RUMBLE",nullptr));
        CHECK(pump()==S_OK);
        std::puts("Unified SDK v0 1.3 focus policy PASS (rest state in background, haptics off, fail-open, EnableBackgroundInput)");
        // 1.5: the fixture reports Guide through the XInputGetStateEx bit on
        // slot 0, and batteries through XInputGetBatteryInformation.
        GuideLog guideLog;GameInputCallbackToken guideLogToken=0;
        CHECK(input->RegisterGuideButtonCallback(nullptr,&guideLog,onGuide,&guideLogToken)==S_OK&&guideLogToken);
        CHECK(SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_GUIDE",L"1")&&pump()==S_OK);
        CHECK(guideLog.presses==1&&guideLog.releases==0);
        CHECK(pump()==S_OK&&guideLog.presses==1);                      // held: no repeat
        CHECK(SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_GUIDE",nullptr)&&pump()==S_OK);
        CHECK(guideLog.presses==1&&guideLog.releases==1);
        CHECK(input->UnregisterCallback(guideLogToken,1000000));
        Devices devices;GameInputCallbackToken enumToken=0;
        CHECK(input->RegisterDeviceCallback(nullptr,GameInputKindGamepad,GameInputDeviceConnected,GameInputBlockingEnumeration,
            &devices,collectDevice,&enumToken)==S_OK&&input->UnregisterCallback(enumToken,1000000));
        CHECK(devices.count==2);
        unsigned onBattery=0,wired=0;
        for(unsigned i=0;i<devices.count;++i){
            GameInputBatteryState battery{};devices.items[i]->GetBatteryState(&battery);
            if(battery.status==GameInputBatteryDischarging&&battery.fullChargeCapacity==1.0f&&
                battery.remainingCapacity>0.64f&&battery.remainingCapacity<0.66f)++onBattery;
            if(battery.status==GameInputBatteryNotPresent&&battery.fullChargeCapacity==0.0f)++wired;
            devices.items[i]->Release();
        }
        CHECK(onBattery==1&&wired==1);
        std::puts("Unified SDK v0 1.5 Guide callback and battery PASS");
    }
    CHECK(shutdown()==S_OK&&shutdown()==S_FALSE&&!GetModuleHandleW(L"SDL3.dll"));
    CHECK(backend(&selected)==S_FALSE&&selected==0);
    input->Release();
    CHECK(FAILED(factory(&input))&&!input);
    FreeLibrary(dll);
    std::puts(synthetic?"Unified synthetic XInput COM v0/v1 PASS":"Unified native XInput without SDL3.dll PASS");
    return 0;
}


