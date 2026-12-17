#pragma once
namespace center_navigation {
enum class Page { Controllers, Hotplug, Configuration, Performance, Logs, Compatibility, About };
constexpr int Count=7;
constexpr int Sidebar=176;
inline const wchar_t* Name(Page p){
    switch(p){
    case Page::Controllers:return L"Controllers";
    case Page::Hotplug:return L"Hotplug";
    case Page::Configuration:return L"Configuration";
    case Page::Performance:return L"Performance";
    case Page::Logs:return L"Logs";
    case Page::Compatibility:return L"Compatibility";
    default:return L"About";
    }
}
inline const wchar_t* Description(Page p){
    switch(p){
    case Page::Controllers:return L"Live buttons, axes and vibration";
    case Page::Hotplug:return L"Connections, reconnects and event history";
    case Page::Configuration:return L"Local INI and effective settings";
    case Page::Performance:return L"Read-only API benchmarks";
    case Page::Logs:return L"Local logs, archives and filtering";
    case Page::Compatibility:return L"PE architecture, integrity and dependencies";
    default:return L"Build, architecture and project information";
    }
}
}
