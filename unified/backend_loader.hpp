#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <delayimp.h>
#include <cstring>
#include <string>
#include <memory>
#include <vector>
#include "selection.hpp"
#include "hybrid_config.hpp"
#include "xinput_win32.hpp"
#include "held_rumble.hpp"
#include "session_metrics.hpp"
#include "sdl_mappings.hpp"
#include "hid_preferences.hpp"

namespace unified {
struct Config {
    std::wstring directory;
    Mode mode=Mode::invalid;
    Priority priority{Mode::xinput,Mode::sdl3};
    bool fallback=true;
    HybridConfig hybrid;
    bool share=false,logging=false;
    std::uint32_t rumblePulseMs=250,logCap=64,logHeartbeat=5000;
    HeldConfig held;
    bool envMode=false,envLogging=false;
    // [Input] FocusPolicy=Ignore (default since 1.4) or Honor (1.3 behaviour, opt-in).
    bool focusHonor=false;
    // 1.5: [Input] Joysticks=true|false (SDL3/Hybrid: wheels, sticks, other
    // controllers SDL does not map as gamepads) and [Wheel] InvertPedals.
    bool joysticks=true;
    bool invertPedals=false;
    // 1.8: [Input] Keyboard / Mouse (default false): present an aggregate
    // keyboard and mouse read through Win32 raw input, in every mode.
    bool keyboard=false,mouse=false;
    // 1.6: [SDL3] MappingsFile (SDL_GameControllerDB text), resolved next to
    // the DLL when relative; empty = off. Read once, SDL3/Hybrid only.
    std::wstring mappingsFile;
    bool mappingsPathTooLong=false;
    // 1.7: [SDL3] RegisterDevices (default true) and [SDL3Devices] entries.
    std::wstring ini;
    bool registerDevices=true;
    hid_preferences::Preferences hidPreferences;
    bool hidSectionTruncated=false;
};
// Wide INI text to UTF-8 (device keys and driver words are ASCII).
inline std::string narrow(std::wstring_view text) {
    if(text.empty())return {};
    const int n=WideCharToMultiByte(CP_UTF8,0,text.data(),static_cast<int>(text.size()),nullptr,0,nullptr,nullptr);
    if(n<=0)return {};
    std::string out(static_cast<std::size_t>(n),'\0');
    WideCharToMultiByte(CP_UTF8,0,text.data(),static_cast<int>(text.size()),out.data(),n,nullptr,nullptr);
    return out;
}
inline std::wstring modulePath(HMODULE module) {
    std::wstring name(32768,L'\0');
    const auto n=GetModuleFileNameW(module,name.data(),static_cast<DWORD>(name.size()));
    if(!n||n>=name.size())return {};
    name.resize(n);return name;
}
inline Config loadConfig(const void* anchor) {
    Config cfg;
    HMODULE self=nullptr;
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(anchor),&self))return cfg;
    const auto path=modulePath(self);
    const auto slash=path.find_last_of(L"\\/");
    if(slash==std::wstring::npos)return cfg;
    cfg.directory=path.substr(0,slash+1);
    const auto ini=cfg.directory+L"gameinput.ini";
    cfg.ini=ini;
    const auto readBool=[&](const wchar_t* section,const wchar_t* key,bool fallback){
        wchar_t value[32]{};
        const auto n=GetPrivateProfileStringW(section,key,fallback?L"true":L"false",value,32,ini.c_str());
        return n<31?boolOr(std::wstring_view(value,n),fallback):fallback;
    };
    cfg.logging=readBool(L"Logging",L"Enabled",true);
    // 1.4: SetFocusPolicy is honoured only when explicitly enabled (Honor).
    // Any other value keeps the default; restart required like every setting.
    wchar_t focus[16]{};
    const auto focusN=GetPrivateProfileStringW(L"Input",L"FocusPolicy",L"Ignore",focus,16,ini.c_str());
    if(focusN<15&&same(std::wstring_view(focus,focusN),L"honor"))cfg.focusHonor=true;
    cfg.joysticks=readBool(L"Input",L"Joysticks",true);
    cfg.invertPedals=readBool(L"Wheel",L"InvertPedals",false);
    cfg.keyboard=readBool(L"Input",L"Keyboard",false);
    cfg.mouse=readBool(L"Input",L"Mouse",false);
    {
        std::wstring mappings(1024,L'\0');
        const auto mn=GetPrivateProfileStringW(L"SDL3",L"MappingsFile",L"",mappings.data(),static_cast<DWORD>(mappings.size()),ini.c_str());
        if(mn>=mappings.size()-1)cfg.mappingsPathTooLong=true;
        else cfg.mappingsFile=sdl_mappings::resolve(cfg.directory,std::wstring_view(mappings.data(),mn));
    }
    cfg.registerDevices=readBool(L"SDL3",L"RegisterDevices",true);
    {
        // "key=value\0key=value\0\0"; at most 64 KiB of entries.
        std::wstring section(32768,L'\0');
        const auto sn=GetPrivateProfileSectionW(L"SDL3Devices",section.data(),static_cast<DWORD>(section.size()),ini.c_str());
        if(sn>=section.size()-2)cfg.hidSectionTruncated=true;
        std::wstring lines(section.data(),sn);
        for(auto& c:lines)if(c==L'\0')c=L'\n';
        cfg.hidPreferences=hid_preferences::parseSection(narrow(lines));
    }
    wchar_t logCap[32]{},logBeat[32]{};
    const auto logCapN=GetPrivateProfileStringW(L"Logging",L"MaxFileMiB",L"64",logCap,32,ini.c_str());
    const auto logBeatN=GetPrivateProfileStringW(L"Logging",L"HeartbeatMs",L"5000",logBeat,32,ini.c_str());
    if(logCapN<31)cfg.logCap=logCapMiB(std::wstring_view(logCap,logCapN));
    if(logBeatN<31)cfg.logHeartbeat=heartbeatMs(std::wstring_view(logBeat,logBeatN));
    wchar_t pulse[32]{};
    const auto pulseLength=GetPrivateProfileStringW(L"Rumble",L"PulseMs",L"250",pulse,32,ini.c_str());
    if(pulseLength<31)cfg.rumblePulseMs=parsePulseMs(std::wstring_view(pulse,pulseLength));
    wchar_t heldMode[32]{},liveness[32]{},cap[32]{};
    const auto hn=GetPrivateProfileStringW(L"Rumble",L"Mode",L"Pulse",heldMode,32,ini.c_str());
    const auto ln=GetPrivateProfileStringW(L"Rumble",L"HoldLivenessMs",L"300",liveness,32,ini.c_str());
    const auto capLength=GetPrivateProfileStringW(L"Rumble",L"HoldCapMs",L"30000",cap,32,ini.c_str());
    cfg.held.enabled=hn<31&&parseHeldMode(std::wstring_view(heldMode,hn));
    if(ln<31)cfg.held.livenessMs=parseBoundedMs(std::wstring_view(liveness,ln),100,2000,300);
    if(capLength<31)cfg.held.capMs=parseBoundedMs(std::wstring_view(cap,capLength),1000,600000,30000);
    // Only explicit valid, whitelisted per-process overrides. Never override
    // ownership or experimental options through the environment.
    wchar_t loggingEnv[32]{};
    const auto enLog=GetEnvironmentVariableW(L"GAMEINPUT_LOGGING",loggingEnv,32);
    if(enLog&&enLog<32)if(const auto v=parseFallback(std::wstring_view(loggingEnv,enLog))){
        cfg.logging=*v;cfg.envLogging=true;
    }

    wchar_t mode[64]{};
    const auto n=GetPrivateProfileStringW(L"Backend",L"Mode",L"xinput",mode,
        static_cast<DWORD>(sizeof(mode)/sizeof(mode[0])),ini.c_str());
    if(n<sizeof(mode)/sizeof(mode[0])-1)cfg.mode=parseMode(std::wstring_view(mode,n));
    wchar_t backendEnv[64]{};
    const auto enMode=GetEnvironmentVariableW(L"GAMEINPUT_BACKEND",backendEnv,64);
    if(enMode&&enMode<64){
        const auto parsed=parseMode(std::wstring_view(backendEnv,enMode));
        if(parsed!=Mode::invalid){cfg.mode=parsed;cfg.envMode=true;}
    }
    // Manual selection never consults Auto-only options; this preserves
    // beta.2 behavior even if a stale Auto configuration has bad values.
    if(cfg.mode==Mode::automatic||cfg.mode==Mode::hybrid){
        wchar_t priority[64]{},fallback[32]{};
        const auto pn=GetPrivateProfileStringW(L"Backend",L"Priority",L"XInput,SDL3",
            priority,static_cast<DWORD>(sizeof(priority)/sizeof(priority[0])),ini.c_str());
        const auto fn=GetPrivateProfileStringW(L"Backend",L"Fallback",L"true",
            fallback,static_cast<DWORD>(sizeof(fallback)/sizeof(fallback[0])),ini.c_str());
        if(pn>=sizeof(priority)/sizeof(priority[0])-1||(cfg.mode==Mode::automatic&&fn>=sizeof(fallback)/sizeof(fallback[0])-1)){
            cfg.mode=Mode::invalid;return cfg;
        }
        cfg.priority=parsePriority(std::wstring_view(priority,pn));
        const auto parsed=parseFallback(std::wstring_view(fallback,fn));
        if(!cfg.priority.valid()||(cfg.mode==Mode::automatic&&!parsed)){cfg.mode=Mode::invalid;return cfg;}
        if(cfg.mode==Mode::automatic)cfg.fallback=*parsed;
        else {
            cfg.fallback=false;
            cfg.hybrid.primary=cfg.priority.first;
            wchar_t manual[32]{},exclude[256]{},include[256]{};
            const auto mn=GetPrivateProfileStringW(L"Hybrid",L"ManualOwnership",L"false",manual,32,ini.c_str());
            const auto en=GetPrivateProfileStringW(L"Hybrid",L"PrimaryExclude",L"none",exclude,256,ini.c_str());
            const auto in=GetPrivateProfileStringW(L"Hybrid",L"SecondaryInclude",L"none",include,256,ini.c_str());
            const auto enabled=parseFallback(std::wstring_view(manual,mn));
            if(mn>=31||en>=255||in>=255||!enabled||
                !parseIds(std::wstring_view(exclude,en),cfg.hybrid.excludePrimary)||
                !parseIds(std::wstring_view(include,in),cfg.hybrid.includeSecondary)){
                cfg.mode=Mode::invalid;return cfg;
            }
            cfg.hybrid.manual=*enabled;
            wchar_t correlation[32]{},pairedOwner[32]{};
            const auto cn=GetPrivateProfileStringW(L"Hybrid",L"Correlation",L"observe",correlation,32,ini.c_str());
            const auto on=GetPrivateProfileStringW(L"Hybrid",L"PairedOwner",L"primary",pairedOwner,32,ini.c_str());
            if(cn>=31||on>=31){cfg.mode=Mode::invalid;return cfg;}
            cfg.hybrid.correlation=parseCorrelation(std::wstring_view(correlation,cn));
            cfg.hybrid.pairedOwner=parsePairedOwner(std::wstring_view(pairedOwner,on));
            if(!validHybrid(cfg.hybrid)){cfg.mode=Mode::invalid;return cfg;}
        }
    }
    cfg.share=readBool(L"SDL3",L"ShareSDL",false);
    return cfg;
}
template<class T> T getProc(HMODULE module,const char* name) noexcept {
    const auto raw=GetProcAddress(module,name);T func=nullptr;
    static_assert(sizeof(raw)==sizeof(func));
    std::memcpy(&func,&raw,sizeof(func));return func;
}
struct XInputBinding {
    HMODULE module=nullptr;
    GetState get=nullptr;
    SetState set=nullptr;
    // 1.5: get is XInputGetStateEx (Guide reported); battery may be null.
    bool guide=false;
    GetBattery battery=nullptr;
};
#ifdef GAMEINPUT_UNIFIED_TEST_TRANSPORT
// Compiled only into the isolated CI fixture. Never shipped in runtime package.
inline DWORD WINAPI fixtureEmpty(DWORD,XINPUT_STATE*) {return ERROR_DEVICE_NOT_CONNECTED;}
inline DWORD WINAPI fixtureGet(DWORD slot,XINPUT_STATE* sample) {
    if(slot>=2)return ERROR_DEVICE_NOT_CONNECTED;
    *sample={};
    sample->dwPacketNumber=1;
    sample->Gamepad.wButtons=slot==0?XINPUT_GAMEPAD_A:XINPUT_GAMEPAD_B;
    sample->Gamepad.sThumbLX=-32768;sample->Gamepad.sThumbLY=32767;
    sample->Gamepad.bLeftTrigger=255;
    // 1.5: Guide (XInputGetStateEx bit) on slot 0 while the variable is "1".
    wchar_t guide[4]{};
    if(slot==0&&GetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_GUIDE",guide,4)==1&&guide[0]==L'1')
        sample->Gamepad.wButtons|=xinputGuide;
    return ERROR_SUCCESS;
}
// 1.5: slot 0 on alkaline batteries at medium level, slot 1 wired.
inline DWORD WINAPI fixtureBattery(DWORD slot,BYTE,XINPUT_BATTERY_INFORMATION* info) {
    if(slot>=2)return ERROR_DEVICE_NOT_CONNECTED;
    *info={};
    info->BatteryType=slot==0?BATTERY_TYPE_ALKALINE:BATTERY_TYPE_WIRED;
    info->BatteryLevel=slot==0?BATTERY_LEVEL_MEDIUM:BATTERY_LEVEL_FULL;
    return ERROR_SUCCESS;
}
inline DWORD WINAPI fixtureControlledGet(DWORD slot,XINPUT_STATE* sample) {
    if(slot>=2)return ERROR_DEVICE_NOT_CONNECTED;
    *sample={};
    if(slot==0){
        wchar_t value[4]{};
        if(GetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_BUTTONS",value,4)==1){
            switch(value[0]){
            case L'A':sample->Gamepad.wButtons=XINPUT_GAMEPAD_A;break;
            case L'B':sample->Gamepad.wButtons=XINPUT_GAMEPAD_B;break;
            case L'X':sample->Gamepad.wButtons=XINPUT_GAMEPAD_X;break;
            case L'Y':sample->Gamepad.wButtons=XINPUT_GAMEPAD_Y;break;
            default:break;
            }
        }
    }
    return ERROR_SUCCESS;
}
// Partial inventory fault injection; only the isolated test DLL can use it.
inline DWORD WINAPI fixturePartialGet(DWORD slot,XINPUT_STATE* sample) {
    if(slot>=2)return ERROR_DEVICE_NOT_CONNECTED;
    wchar_t status[8]{};
    const auto key=slot==0?L"GAMEINPUT_UNIFIED_TEST_SLOT0":L"GAMEINPUT_UNIFIED_TEST_SLOT1";
    const auto n=GetEnvironmentVariableW(key,status,8);
    const auto value=n<8?std::wstring_view(status,n):std::wstring_view{};
    if(value==L"error")return ERROR_GEN_FAILURE;
    if(value==L"off")return ERROR_DEVICE_NOT_CONNECTED;
    const auto result=fixtureGet(slot,sample);
    if(value==L"x")sample->Gamepad.wButtons=XINPUT_GAMEPAD_X;
    if(value==L"y")sample->Gamepad.wButtons=XINPUT_GAMEPAD_Y;
    return result;
}
inline DWORD WINAPI fixtureSet(DWORD slot,XINPUT_VIBRATION* value) {
    if(slot>=2)return ERROR_DEVICE_NOT_CONNECTED;
    wchar_t capture[4]{};
    if(GetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_CAPTURE_RUMBLE",capture,4)==1&&capture[0]==L'1')
        SetEnvironmentVariableW(slot==0?L"GAMEINPUT_UNIFIED_TEST_MOTOR0":L"GAMEINPUT_UNIFIED_TEST_MOTOR1",
            value->wLeftMotorSpeed||value->wRightMotorSpeed?L"1":L"0");
    return ERROR_SUCCESS;
}
#endif
inline XInputBinding loadXInput() noexcept {
#ifdef GAMEINPUT_UNIFIED_TEST_TRANSPORT
    // Fixture-only environment selector; not compiled into shipping DLL.
    wchar_t kind[16]{};
    const auto n=GetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_XINPUT",kind,16);
    if(n==7&&std::wstring_view(kind,n)==L"missing")return {};
    if(n==5&&std::wstring_view(kind,n)==L"empty")return {nullptr,fixtureEmpty,fixtureSet,true,fixtureBattery};
    if(n==10&&std::wstring_view(kind,n)==L"controlled")return {nullptr,fixtureControlledGet,fixtureSet,true,fixtureBattery};
    if(n==7&&std::wstring_view(kind,n)==L"partial")return {nullptr,fixturePartialGet,fixtureSet,true,fixtureBattery};
    return {nullptr,fixtureGet,fixtureSet,true,fixtureBattery};
#else
    for(const auto* name:{L"xinput1_4.dll",L"xinput1_3.dll",L"xinput9_1_0.dll"}) {
        const auto mod=LoadLibraryExW(name,nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!mod)continue;
        const auto get=getProc<GetState>(mod,"XInputGetState");
        const auto set=getProc<SetState>(mod,"XInputSetState");
        // 1.5: XInputGetStateEx is exported by ordinal 100 only (xinput1_3/1_4);
        // same signature, plus the Guide bit. Fall back to XInputGetState.
        const auto raw=GetProcAddress(mod,MAKEINTRESOURCEA(100));GetState ex=nullptr;
        static_assert(sizeof(raw)==sizeof(ex));std::memcpy(&ex,&raw,sizeof(ex));
        const auto battery=getProc<GetBattery>(mod,"XInputGetBatteryInformation");
        if(get)return {mod,ex?ex:get,set,ex!=nullptr,battery};
        FreeLibrary(mod);
    }
    return {};
#endif
}
// Only the selected SDL backend may resolve SDL imports. Retain the module
// reference for the pinned facade's life (delay-IAT addresses remain valid).
inline HMODULE sdlModule=nullptr;
inline bool samePath(HMODULE module,const std::wstring& expected) {
    const auto actual=modulePath(module);
    return !actual.empty()&&CompareStringOrdinal(actual.c_str(),-1,expected.c_str(),-1,TRUE)==CSTR_EQUAL;
}
inline HRESULT resolveSdlImports() noexcept {
    // Delay helper may raise SEH on a missing entry point. No C++ objects in
    // this function: failure is returned instead of crossing the factory ABI.
    __try {return __HrLoadAllImportsForDll("SDL3.dll");}
    __except(EXCEPTION_EXECUTE_HANDLER) {return HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND);}
}
inline HRESULT loadSdl(const std::wstring& directory) {
    if(directory.empty())return E_INVALIDARG;
    const auto full=directory+L"SDL3.dll";
    if(sdlModule)return samePath(sdlModule,full)?resolveSdlImports():HRESULT_FROM_WIN32(ERROR_BUSY);
    if(auto existing=GetModuleHandleW(L"SDL3.dll");existing&&!samePath(existing,full))
        return HRESULT_FROM_WIN32(ERROR_BUSY);
    const auto module=LoadLibraryExW(full.c_str(),nullptr,
        LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    if(!module)return HRESULT_FROM_WIN32(GetLastError());
    if(!samePath(module,full)){FreeLibrary(module);return HRESULT_FROM_WIN32(ERROR_INVALID_DLL);}
    sdlModule=module;
    return resolveSdlImports();
}
inline FARPROC WINAPI delayHook(unsigned notification,PDelayLoadInfo info) noexcept {
    if(notification==dliNotePreLoadLibrary&&info&&info->szDll&&
        _stricmp(info->szDll,"SDL3.dll")==0) {
        // The facade has explicitly admitted the local module. All SDL calls
        // are guarded by successful selection. No unqualified search intended.
        if(!sdlModule)RaiseException(ERROR_MOD_NOT_FOUND,EXCEPTION_NONCONTINUABLE,0,nullptr);
        FARPROC value=nullptr;static_assert(sizeof(value)==sizeof(sdlModule));
        std::memcpy(&value,&sdlModule,sizeof(value));return value;
    }
    return nullptr;
}
}


