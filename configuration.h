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
inline Settings Load(const wchar_t* absolutePath, bool environment = true) noexcept {
    Settings s;
    wchar_t value[32]{};
    if (absolutePath && *absolutePath) {
        auto read=[&](const wchar_t* section,const wchar_t* key) {
            value[0]=0;
            DWORD n=GetPrivateProfileStringW(section,key,L"",value,32,absolutePath);
            if(n>=31) value[0]=0;
            return value;
        };
        s.multi=Boolean(read(L"General",L"MultiPad"),s.multi);
        s.hotplug=Boolean(read(L"Hotplug",L"Enabled"),s.hotplug);
        s.interval=Interval(read(L"Hotplug",L"PollingInterval"),s.interval);
        s.logging=Boolean(read(L"Logging",L"Enabled"),s.logging);
        s.level=Level(read(L"Logging",L"Level"),s.level);
        s.maxFileSizeMB=Bounded(read(L"Logging",L"MaxFileSizeMB"),s.maxFileSizeMB,1,100);
        s.maxFiles=Bounded(read(L"Logging",L"MaxFiles"),s.maxFiles,0,9);
        s.console=Boolean(read(L"Logging",L"Console"),s.console);
    }
    if (!environment) return s;
    // Preserve the original exact 1/0 environment conventions.
    // An explicitly present invalid value keeps the previous legacy behavior.
    auto overrideFlag=[&](const wchar_t* key,bool fallback,bool invalid) {
        SetLastError(ERROR_SUCCESS);
        const DWORD n=GetEnvironmentVariableW(key,value,32);
        if (!n && GetLastError()==ERROR_ENVVAR_NOT_FOUND) return fallback;
        if (n==1 && value[0]==L'1') return true;
        if (n==1 && value[0]==L'0') return false;
        return invalid;
    };
    s.multi=overrideFlag(L"GAMEINPUT2XINPUT_MULTIPAD",s.multi,false);
    s.hotplug=overrideFlag(L"GAMEINPUT2XINPUT_HOTPLUG",s.hotplug,false);
    s.logging=overrideFlag(L"GAMEINPUT2XINPUT_LOG",s.logging,true);
    const DWORD n=GetEnvironmentVariableW(L"GAMEINPUT2XINPUT_HOTPLUG_INTERVAL",value,32);
    if(n && n<32) s.interval=Interval(value,s.interval);
    const DWORD levelSize=GetEnvironmentVariableW(L"GAMEINPUT2XINPUT_LOG_LEVEL",value,32);
    if(levelSize && levelSize<32) s.level=Level(value,s.level);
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
