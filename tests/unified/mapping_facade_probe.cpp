// 1.6: [SDL3] MappingsFile end to end. The facade owns SDL (ShareSDL=false);
// the probe attaches an SDL virtual joystick that SDL does not map by itself
// (type unknown). With "mapped", a platform:Windows line of the mapping file
// turns it into a gamepad visible through the archived SDK v1; with
// "unmapped" (no MappingsFile) it stays invisible (Joysticks=false).
#define NOMINMAX
#define SDL_MAIN_HANDLED
#include <windows.h>
#include <v1/GameInput.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <cstdio>
#include <cstring>
#include <vector>
namespace gi=GameInput::v1;
using Factory=HRESULT(WINAPI*)(IUnknown**);
using Command=HRESULT(WINAPI*)();
template<class T>T proc(HMODULE dll,const char* name){
    auto raw=GetProcAddress(dll,name);T p=nullptr;static_assert(sizeof(p)==sizeof(raw));
    std::memcpy(&p,&raw,sizeof(p));return p;
}
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"mapping probe FAIL line %d: %s\n",__LINE__,#x);return 1;}}while(false)
struct Collected {
    std::vector<gi::IGameInputDevice*> devices;
    ~Collected(){for(auto* d:devices)d->Release();}
    static void CALLBACK callback(gi::GameInputCallbackToken,void* context,gi::IGameInputDevice* device,
        uint64_t,gi::GameInputDeviceStatus now,gi::GameInputDeviceStatus){
        if(device&&(now&gi::GameInputDeviceConnected)){device->AddRef();static_cast<Collected*>(context)->devices.push_back(device);}
    }
};
bool collect(gi::IGameInput* input,gi::GameInputKind kind,Collected& out){
    gi::GameInputCallbackToken token=0;
    return input->RegisterDeviceCallback(nullptr,kind,gi::GameInputDeviceConnected,gi::GameInputBlockingEnumeration,
        &out,Collected::callback,&token)==S_OK&&token&&input->UnregisterCallback(token);
}
// SDL_CreateJoystickGUID(bus=virtual, 0x1234, 0x7a12, version 0, name, 'v', type unknown),
// written as SDL mapping GUIDs are: without CRC.
constexpr char fixtureGuid[]="ff00000034120000127a000000007600";
int main(int argc,char** argv){
    CHECK(argc==2&&(std::strcmp(argv[1],"mapped")==0||std::strcmp(argv[1],"unmapped")==0||std::strcmp(argv[1],"community")==0||
        std::strcmp(argv[1],"hybridhint")==0||std::strcmp(argv[1],"hybridmixed")==0));
    const bool mapped=std::strcmp(argv[1],"mapped")==0;
    // 1.7.1 (fixture DLL, empty XInput): Hybrid with XInput first hides the
    // SDL3-only gamepad and must log the hint after its 3 s debounce.
    const bool mixed=std::strcmp(argv[1],"hybridmixed")==0;
    const bool hint=std::strcmp(argv[1],"hybridhint")==0||mixed;
    const bool mapsFile=mapped||hint;
    const bool community=std::strcmp(argv[1],"community")==0;   // shipped DB copied by CI; fixture not in it
    wchar_t ini[MAX_PATH]{};
    const auto length=GetFullPathNameW(L"gameinput.ini",MAX_PATH,ini,nullptr);
    CHECK(length&&length<MAX_PATH);
    CHECK(WritePrivateProfileStringW(L"Backend",L"Mode",hint?L"Hybrid":L"SDL3",ini));
    if(hint)CHECK(WritePrivateProfileStringW(L"Backend",L"Priority",L"XInput,SDL3",ini));
    CHECK(WritePrivateProfileStringW(L"SDL3",L"ShareSDL",L"false",ini));
    CHECK(WritePrivateProfileStringW(L"Input",L"Joysticks",L"false",ini));
    CHECK(WritePrivateProfileStringW(L"Logging",L"Enabled",L"true",ini));
    if(community){
        CHECK(GetFileAttributesW(L"gamecontrollerdb.txt")!=INVALID_FILE_ATTRIBUTES);
        CHECK(WritePrivateProfileStringW(L"SDL3",L"MappingsFile",L"gamecontrollerdb.txt",ini));
    }
    if(mapsFile){
        CHECK(WritePrivateProfileStringW(L"SDL3",L"MappingsFile",L"gamecontrollerdb.txt",ini));
        char db[1024]{};
        const int n=std::snprintf(db,sizeof(db),
            "\xEF\xBB\xBF# GameInput unified 1.6 mapping fixture\r\n"
            "%s,Unified mapped fixture,a:b0,b:b1,x:b2,y:b3,leftx:a0,lefty:a1,platform:Linux,\r\n"
            "%s,Unified mapped fixture,a:b0,b:b1,x:b2,y:b3,leftx:a0,lefty:a1,platform:Windows,\r\n"
            "not a mapping\r\n",fixtureGuid,fixtureGuid);
        CHECK(n>0&&n<static_cast<int>(sizeof(db)));
        FILE* f=nullptr;CHECK(fopen_s(&f,"gamecontrollerdb.txt","wb")==0&&f);
        CHECK(std::fwrite(db,1,static_cast<size_t>(n),f)==static_cast<size_t>(n));std::fclose(f);
    }
    CHECK(SDL_WasInit(0)==0);                              // the facade must own SDL
    auto dll=LoadLibraryW(L"gameinput.dll");CHECK(dll);
    auto factory=proc<Factory>(dll,"GameInputCreate");
    auto pump=proc<Command>(dll,"GameInputUnifiedPump");
    auto shutdown=proc<Command>(dll,"GameInputUnifiedShutdown");
    CHECK(factory&&pump&&shutdown);
    IUnknown* base=nullptr;CHECK(factory(&base)==S_OK&&base);
    gi::IGameInput* input=nullptr;
    CHECK(SUCCEEDED(base->QueryInterface(__uuidof(gi::IGameInput),reinterpret_cast<void**>(&input)))&&input);
    CHECK(SDL_WasInit(SDL_INIT_JOYSTICK)!=0);              // same SDL3.dll instance as the facade
    SDL_VirtualJoystickDesc d;SDL_INIT_INTERFACE(&d);
    d.type=SDL_JOYSTICK_TYPE_UNKNOWN;d.vendor_id=0x1234;d.product_id=0x7a12;d.name="Unified mapped fixture";
    d.naxes=2;d.nbuttons=4;
    const SDL_JoystickID id=SDL_AttachVirtualJoystick(&d);CHECK(id);
    {
        char guid[33]{};SDL_GUIDToString(SDL_GetJoystickGUIDForID(id),guid,static_cast<int>(sizeof(guid)));
        std::printf("fixture guid=%s gamepad=%d\n",guid,static_cast<int>(SDL_IsGamepad(id)));
    }
    CHECK(SDL_IsGamepad(id)==mapsFile);
    SDL_Joystick* joy=SDL_OpenJoystick(id);CHECK(joy);
    SDL_UpdateJoysticks();
    CHECK(pump()==S_OK);CHECK(pump()==S_OK);
    {
        Collected pads,controllers;
        CHECK(collect(input,gi::GameInputKindGamepad,pads)&&collect(input,gi::GameInputKindController,controllers));
        if(mixed){
            CHECK(pads.devices.size()==2); // fixture XInput slots only
            for(auto* device:pads.devices){
                const gi::GameInputDeviceInfo* info=nullptr;
                CHECK(device->GetDeviceInfo(&info)==S_OK&&info);
                CHECK(info->vendorId!=0x1234||info->productId!=0x7a12);
            }
        }else if(!mapped){
            CHECK(pads.devices.empty()&&controllers.devices.empty());
        }else{
            CHECK(pads.devices.size()==1);
            const gi::GameInputDeviceInfo* info=nullptr;
            CHECK(pads.devices[0]->GetDeviceInfo(&info)==S_OK&&info);
            CHECK(info->vendorId==0x1234&&info->productId==0x7a12&&(info->supportedInput&gi::GameInputKindGamepad));
        }
    }
    if(hint){     // hidden from the game; keep polling past the hint debounce
        for(int i=0;i<40;++i){CHECK(pump()==S_OK);Sleep(100);}
        Collected pads;CHECK(collect(input,gi::GameInputKindGamepad,pads)&&pads.devices.size()==(mixed?2u:0u));
        std::puts(mixed?"Unified SDK v1 1.7.2 mixed Hybrid hint PASS (only the two XInput slots exposed)":
            "Unified SDK v1 1.7.1 Hybrid hint PASS (SDL3-only gamepad hidden with XInput first)");
    }else if(mapped){   // a:b0 and leftx:a0 come from the file.
        CHECK(SDL_SetJoystickVirtualButton(joy,0,true)&&SDL_SetJoystickVirtualAxis(joy,0,SDL_JOYSTICK_AXIS_MAX));
        SDL_UpdateJoysticks();
        CHECK(pump()==S_OK);CHECK(pump()==S_OK);
        gi::IGameInputReading* r=nullptr;
        CHECK(input->GetCurrentReading(gi::GameInputKindGamepad,nullptr,&r)==S_OK&&r);
        gi::GameInputGamepadState pad{};
        const bool got=r->GetGamepadState(&pad);r->Release();
        CHECK(got&&(pad.buttons&gi::GameInputGamepadA)&&!(pad.buttons&gi::GameInputGamepadB)&&pad.leftThumbstickX>0.99f);
        std::puts("Unified SDK v1 1.6 MappingsFile PASS (unmapped SDL joystick exposed as a gamepad by the file)");
    }else{
        std::puts(community?"Unified SDK v1 1.6 shipped community MappingsFile PASS (loaded, unrelated joystick unchanged)":
            "Unified SDK v1 1.6 MappingsFile control PASS (same joystick without the file is not a gamepad)");
    }
    SDL_CloseJoystick(joy);CHECK(SDL_DetachVirtualJoystick(id));
    SDL_UpdateJoysticks();
    CHECK(pump()==S_OK);
    {Collected pads;CHECK(collect(input,gi::GameInputKindGamepad,pads)&&pads.devices.size()==(mixed?2u:0u));}
    input->Release();base->Release();
    CHECK(shutdown()==S_OK);
    FreeLibrary(dll);
    return 0;
}
