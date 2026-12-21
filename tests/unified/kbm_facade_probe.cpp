// 1.8: independent archived SDK v0 consumer of the keyboard/mouse devices.
// Runs only with the synthetic DLL. Modes:
//   script  : [Input] Keyboard/Mouse=true, scripted fixture records
//   raw     : [Input] Keyboard/Mouse=true, real Win32 raw input path (no record required)
//   off     : no [Input] keys, nothing is published
#define NOMINMAX
#include <windows.h>
#include <v0/GameInput.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#pragma comment(lib,"user32.lib")
using Factory=HRESULT(WINAPI*)(IGameInput**);
using Command=HRESULT(WINAPI*)();
bool VerifyKeyboardMouseV1(IUnknown* input,IUnknown* keyboard,IUnknown* mouse);
template<class T>T proc(HMODULE dll,const char* name){
    auto raw=GetProcAddress(dll,name);T p=nullptr;static_assert(sizeof(p)==sizeof(raw));
    std::memcpy(&p,&raw,sizeof(p));return p;
}
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"kbm facade FAIL line %d: %s\n",__LINE__,#x);return 1;}}while(false)
struct Enumeration {
    std::vector<IGameInputDevice*> devices;
    ~Enumeration(){for(auto* d:devices)d->Release();}
    static void CALLBACK callback(GameInputCallbackToken,void* context,IGameInputDevice* device,
        uint64_t,GameInputDeviceStatus now,GameInputDeviceStatus){
        auto& self=*static_cast<Enumeration*>(context);
        if(now&GameInputDeviceConnected){device->AddRef();self.devices.push_back(device);}
    }
};
struct Counter {
    unsigned calls=0;
    static void CALLBACK callback(GameInputCallbackToken,void* context,IGameInputReading*,bool){++static_cast<Counter*>(context)->calls;}
};
static IGameInputReading* current(IGameInput* input,GameInputKind kind){
    IGameInputReading* r=nullptr;
    if(input->GetCurrentReading(kind,nullptr,&r)!=S_OK)return nullptr;
    return r;
}
static bool script(const wchar_t* value){return SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_KBM",value)!=0;}
int main(int argc,char** argv){
    const std::string mode=argc>1?argv[1]:"script";
    CHECK(mode=="script"||mode=="raw"||mode=="off");
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_XINPUT",L"empty"));
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_FOREGROUND",L"fg"));
    if(mode=="script")CHECK(script(L"0|"));
    auto dll=LoadLibraryW(L".\\gameinput.dll");CHECK(dll);
    const auto factory=proc<Factory>(dll,"GameInputCreate");
    const auto pump=proc<Command>(dll,"GameInputUnifiedPump");
    const auto shutdown=proc<Command>(dll,"GameInputUnifiedShutdown");
    CHECK(factory&&pump&&shutdown);
    IGameInput* input=nullptr;CHECK(factory(&input)==S_OK&&input&&pump()==S_OK);
    Enumeration list;GameInputCallbackToken token=0;
    CHECK(input->RegisterDeviceCallback(nullptr,static_cast<GameInputKind>(GameInputKindKeyboard|GameInputKindMouse),GameInputDeviceConnected,
        GameInputBlockingEnumeration,&list,Enumeration::callback,&token)==S_OK&&token);
    IGameInputReading* none=nullptr;
    CHECK(input->GetCurrentReading(GameInputKindGamepad,nullptr,&none)==GAMEINPUT_E_READING_NOT_FOUND&&!none);
    if(mode=="off"){
        CHECK(list.devices.empty());
        CHECK(input->GetCurrentReading(GameInputKindKeyboard,nullptr,&none)==GAMEINPUT_E_READING_NOT_FOUND&&!none);
        CHECK(input->GetCurrentReading(GameInputKindMouse,nullptr,&none)==GAMEINPUT_E_READING_NOT_FOUND&&!none);
        CHECK(input->UnregisterCallback(token,5000));
        input->Release();CHECK(shutdown()==S_OK);
        std::puts("Unified SDK v0 1.8 keyboard/mouse off PASS (nothing published without [Input] Keyboard/Mouse)");
        return 0;
    }
    // Exactly one keyboard and one mouse, described as such.
    CHECK(list.devices.size()==2);
    IGameInputDevice* keyboard=nullptr;IGameInputDevice* mouse=nullptr;
    for(auto* d:list.devices){
        const auto* info=d->GetDeviceInfo();CHECK(info);
        CHECK(!info->gamepadInfo&&!info->supportedRumbleMotors&&info->usage.page==1);
        if(info->supportedInput==GameInputKindKeyboard){CHECK(info->keyboardInfo&&!info->mouseInfo&&info->usage.id==6);keyboard=d;}
        else if(info->supportedInput==GameInputKindMouse){
            CHECK(info->mouseInfo&&!info->keyboardInfo&&info->usage.id==2&&info->mouseInfo->hasWheelY);
            CHECK((info->mouseInfo->supportedButtons&GameInputMouseLeftButton)!=0);
            mouse=d;
        }
    }
    CHECK(keyboard&&mouse&&keyboard!=mouse);
    if(mode=="raw"){
        // The real raw input path registered (see log); records are not required here.
        auto* k=current(input,GameInputKindKeyboard);CHECK(k);
        GameInputGamepadState pad{};CHECK(!k->GetGamepadState(&pad));
        CHECK(k->GetInputKind()==GameInputKindKeyboard);
        k->Release();
        // Best effort: a relative motion through SendInput (not asserted, reported in the log).
        INPUT motion{};motion.type=INPUT_MOUSE;motion.mi.dx=3;motion.mi.dy=2;motion.mi.dwFlags=MOUSEEVENTF_MOVE;
        const UINT sent=SendInput(1,&motion,sizeof(motion));
        Sleep(50);CHECK(pump()==S_OK);
        std::printf("raw input SendInput sent=%u\n",sent);
        CHECK(input->UnregisterCallback(token,5000));
        input->Release();CHECK(shutdown()==S_OK);
        std::puts("Unified SDK v0 1.8 keyboard/mouse raw input PASS (registration, devices, clean shutdown)");
        return 0;
    }
    {   // Initial readings: nothing held, counters at zero.
        auto* k=current(input,GameInputKindKeyboard);auto* m=current(input,GameInputKindMouse);
        CHECK(k&&m&&k->GetKeyCount()==0);
        GameInputMouseState ms{};CHECK(m->GetMouseState(&ms)&&ms.buttons==0&&ms.positionX==0&&ms.wheelY==0);
        GameInputGamepadState pad{};CHECK(!k->GetGamepadState(&pad)&&!m->GetGamepadState(&pad));
        CHECK(m->GetKeyCount()==0&&!k->GetMouseState(&ms));
        k->Release();m->Release();
    }
    Counter mouseReadings;GameInputCallbackToken readingToken=0;
    CHECK(input->RegisterReadingCallback(mouse,GameInputKindMouse,0.0f,&mouseReadings,Counter::callback,&readingToken)==S_OK&&readingToken);
    CHECK(script(L"1|kd:1e:41;kd:e01d:a3;m:5:-3;bd:1;w:120")&&pump()==S_OK);
    {
        auto* k=current(input,GameInputKindKeyboard);CHECK(k);
        CHECK(k->GetKeyCount()==2);
        GameInputKeyState keys[4]{};
        CHECK(k->GetKeyState(4,keys)==2&&keys[0].scanCode==0x1e&&keys[0].virtualKey==0x41&&keys[1].scanCode==0xe01d&&keys[1].virtualKey==0xa3);
        CHECK(k->GetKeyState(1,keys)==1&&k->GetKeyState(0,keys)==0);
        IGameInputDevice* owner=nullptr;k->GetDevice(&owner);CHECK(owner==keyboard);owner->Release();
        auto* m=current(input,GameInputKindMouse);CHECK(m);
        GameInputMouseState ms{};
        CHECK(m->GetMouseState(&ms)&&ms.buttons==GameInputMouseLeftButton&&ms.positionX==5&&ms.positionY==-3&&ms.wheelY==120&&ms.wheelX==0);
        CHECK(mouseReadings.calls>=1);
        // Keyboard and mouse are the only devices: the gamepad kind stays empty.
        CHECK(input->GetCurrentReading(GameInputKindGamepad,nullptr,&none)==GAMEINPUT_E_READING_NOT_FOUND&&!none);
        CHECK(VerifyKeyboardMouseV1(input,keyboard,mouse));
        k->Release();m->Release();
    }
    // Leaving the foreground releases everything; records are ignored there.
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_FOREGROUND",L"bg")&&pump()==S_OK);
    CHECK(script(L"2|kd:30:42;m:10:10;bd:2")&&pump()==S_OK);
    {
        auto* k=current(input,GameInputKindKeyboard);auto* m=current(input,GameInputKindMouse);CHECK(k&&m);
        CHECK(k->GetKeyCount()==0);
        GameInputMouseState ms{};CHECK(m->GetMouseState(&ms)&&ms.buttons==0&&ms.positionX==5&&ms.positionY==-3&&ms.wheelY==120);
        k->Release();m->Release();
    }
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_FOREGROUND",L"fg")&&pump()==S_OK);
    CHECK(script(L"3|kd:30:42;m:1:1;bd:2;hw:-120")&&pump()==S_OK);
    {
        auto* k=current(input,GameInputKindKeyboard);auto* m=current(input,GameInputKindMouse);CHECK(k&&m);
        GameInputKeyState keys[2]{};CHECK(k->GetKeyState(2,keys)==1&&keys[0].scanCode==0x30);
        GameInputMouseState ms{};CHECK(m->GetMouseState(&ms)&&ms.buttons==GameInputMouseRightButton&&ms.positionX==6&&ms.positionY==-2&&ms.wheelX==-120);
        k->Release();m->Release();
    }
    CHECK(script(L"4|ku:30;bu:2")&&pump()==S_OK);
    {
        auto* k=current(input,GameInputKindKeyboard);CHECK(k&&k->GetKeyCount()==0);k->Release();
    }
    const unsigned before=mouseReadings.calls;
    CHECK(script(L"5|kd:1e:41")&&pump()==S_OK);
    CHECK(mouseReadings.calls==before); // keyboard change does not notify mouse readers
    CHECK(input->UnregisterCallback(readingToken,5000)&&input->UnregisterCallback(token,5000));
    input->Release();
    CHECK(shutdown()==S_OK);
    std::puts("Unified SDK v0/v1 1.8 keyboard/mouse PASS (devices, keys, mouse counters, callbacks, background release, v1 views)");
    return 0;
}
