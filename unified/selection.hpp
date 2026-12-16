#pragma once
#include <string_view>
namespace unified {
enum class Mode { invalid, xinput, sdl3 };
constexpr Mode parseMode(std::wstring_view value) noexcept {
    // INI parser supplies a trimmed value; accept ASCII upper/lower case.
    auto same=[value](std::wstring_view s){
        if(value.size()!=s.size())return false;
        for(std::size_t i=0;i<s.size();++i){
            auto c=value[i];if(c>=L'A'&&c<=L'Z')c+=L'a'-L'A';
            if(c!=s[i])return false;
        }
        return true;
    };
    return same(L"xinput")?Mode::xinput:same(L"sdl3")?Mode::sdl3:Mode::invalid;
}
constexpr const char* modeName(Mode mode) noexcept {
    return mode==Mode::xinput?"xinput":mode==Mode::sdl3?"sdl3":"invalid";
}
}
