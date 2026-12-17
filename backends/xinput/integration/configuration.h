#pragma once
#include <windows.h>
#include <string>
#include <cwchar>

namespace configuration {
enum class LogLevel { Off, Error, Warning, Info, Debug, Trace };
inline LogLevel Level(const wchar_t* value, LogLevel fallback) noexcept {
    if (!value) return fallback;
    if (!_wcsicmp(value,L"off")) return LogLevel::Off;
    if (!_wcsicmp(value,L"error")) return LogLevel::Error;
    if (!_wcsicmp(value,L"warning") || !_wcsicmp(value,L"warn")) return LogLevel::Warning;
    if (!_wcsicmp(value,L"info")) return LogLevel::Info;
    if (!_wcsicmp(value,L"debug")) return LogLevel::Debug;
    if (!_wcsicmp(value,L"trace")) return LogLevel::Trace;
    return fallback;
}
inline unsigned Bounded(const wchar_t* value,unsigned fallback,unsigned lo,unsigned hi) noexcept {
    if (!value || !*value) return fallback;
    unsigned n=0;
    for (;*value;++value) {
        if (*value<L'0' || *value>L'9') return fallback;
        n=n*10+unsigned(*value-L'0');
        if(n>hi) return fallback;
    }
    return n>=lo?n:fallback;
}
struct Settings {
    bool multi = false;
    bool hotplug = false;
    bool logging = true;
    unsigned interval = 100;
    LogLevel level = LogLevel::Info;
    unsigned maxFileSizeMB = 5;
    unsigned maxFiles = 3; // archived files, excluding the active log
    bool console = true;
};

inline bool Boolean(const wchar_t* value, bool fallback) noexcept {
    if (!value) return fallback;
    if (!_wcsicmp(value,L"true") || !_wcsicmp(value,L"yes") || !wcscmp(value,L"1")) return true;
    if (!_wcsicmp(value,L"false") || !_wcsicmp(value,L"no") || !wcscmp(value,L"0")) return false;
    return fallback;
}
inline unsigned Interval(const wchar_t* value, unsigned fallback) noexcept {
    if (!value || !*value) return fallback;
    unsigned n=0;
    for (;*value;++value) {
        if (*value<L'0' || *value>L'9') return fallback;
        n=n*10+unsigned(*value-L'0');
        if (n>5000) return fallback;
    }
    return n>=25?n:fallback;
}
enum class Origin { Default, Ini, Environment, InvalidEnvironment };
struct Origins {
    Origin multi{},hotplug{},logging{},interval{},level{},maxFileSizeMB{},maxFiles{},console{};
};
inline Settings Load(const wchar_t* absolutePath, bool environment = true, Origins* origins = nullptr) noexcept {
    Origins local{};
    auto& o=origins?*origins:local;
    o=Origins{};
    Settings s;
    wchar_t value[32]{};
    if (absolutePath && *absolutePath) {
        auto read=[&](const wchar_t* section,const wchar_t* key) {
            value[0]=0;
            DWORD n=GetPrivateProfileStringW(section,key,L"",value,32,absolutePath);
            if(n>=31) value[0]=0;
            return value;
        };
        { const auto* v=read(L"General",L"MultiPad"); if(Boolean(v,false)==Boolean(v,true)){s.multi=Boolean(v,s.multi);o.multi=Origin::Ini;} }
        { const auto* v=read(L"Hotplug",L"Enabled"); if(Boolean(v,false)==Boolean(v,true)){s.hotplug=Boolean(v,s.hotplug);o.hotplug=Origin::Ini;} }
        { const auto n=Bounded(read(L"Hotplug",L"PollingInterval"),5001,25,5000); if(n<=5000){s.interval=n;o.interval=Origin::Ini;} }
        { const auto* v=read(L"Logging",L"Enabled"); if(Boolean(v,false)==Boolean(v,true)){s.logging=Boolean(v,s.logging);o.logging=Origin::Ini;} }
        { const auto* v=read(L"Logging",L"Level"); if(Level(v,LogLevel::Off)==Level(v,LogLevel::Trace)){s.level=Level(v,s.level);o.level=Origin::Ini;} }
        { const auto n=Bounded(read(L"Logging",L"MaxFileSizeMB"),101,1,100); if(n<=100){s.maxFileSizeMB=n;o.maxFileSizeMB=Origin::Ini;} }
        { const auto n=Bounded(read(L"Logging",L"MaxFiles"),10,0,9); if(n<=9){s.maxFiles=n;o.maxFiles=Origin::Ini;} }
        { const auto* v=read(L"Logging",L"Console"); if(Boolean(v,false)==Boolean(v,true)){s.console=Boolean(v,s.console);o.console=Origin::Ini;} }
    }
    if (!environment) return s;
    // Preserve the original exact 1/0 environment conventions.
    // An explicitly present invalid value keeps the previous legacy behavior.
    auto overrideFlag=[&](const wchar_t* key,bool fallback,bool invalid,Origin& origin) {
        SetLastError(ERROR_SUCCESS);
        const DWORD n=GetEnvironmentVariableW(key,value,32);
        if (!n && GetLastError()==ERROR_ENVVAR_NOT_FOUND) return fallback;
        if (n==1 && value[0]==L'1') {origin=Origin::Environment;return true;}
        if (n==1 && value[0]==L'0') {origin=Origin::Environment;return false;}
        origin=Origin::InvalidEnvironment;
        return invalid;
    };
    s.multi=overrideFlag(L"GAMEINPUT2XINPUT_MULTIPAD",s.multi,false,o.multi);
    s.hotplug=overrideFlag(L"GAMEINPUT2XINPUT_HOTPLUG",s.hotplug,false,o.hotplug);
    s.logging=overrideFlag(L"GAMEINPUT2XINPUT_LOG",s.logging,true,o.logging);
    const DWORD n=GetEnvironmentVariableW(L"GAMEINPUT2XINPUT_HOTPLUG_INTERVAL",value,32);
    if(n && n<32) {const auto v=Interval(value,0);if(v){s.interval=v;o.interval=Origin::Environment;}}
    const DWORD levelSize=GetEnvironmentVariableW(L"GAMEINPUT2XINPUT_LOG_LEVEL",value,32);
    if(levelSize && levelSize<32 && Level(value,LogLevel::Off)==Level(value,LogLevel::Trace)) {s.level=Level(value,s.level);o.level=Origin::Environment;}
    return s;
}
// Empty on failure: do not redirect files to an unrelated working directory.
inline std::wstring ModuleDirectory() noexcept {
    static int anchor;
    HMODULE module=nullptr;
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
        GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&anchor),&module)) return {};
    try {
        std::wstring path(32768,L'\0');
        DWORD n=GetModuleFileNameW(module,&path[0],static_cast<DWORD>(path.size()));
        if(!n || n>=path.size()) return {};
        path.resize(n);
        auto pos=path.find_last_of(L"\\/");
        if(pos==std::wstring::npos) return {};
        path.resize(pos+1);
        return path;
    } catch (...) { return {}; }
}
inline const Settings& Effective() noexcept {
    static const Settings settings=[]() noexcept {
        try {
            auto path=ModuleDirectory();
            if(path.empty()) return Load(nullptr);
            path+=L"gameinput2xinput.ini";
            return Load(path.c_str());
        } catch (...) { return Load(nullptr); }
    }();
    return settings;
}
}
