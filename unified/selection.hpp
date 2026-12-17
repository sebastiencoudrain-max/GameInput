#pragma once
#include <cstdint>
#include <array>
#include <optional>
#include <string_view>
namespace unified {
enum class Mode { invalid, xinput, sdl3, automatic, hybrid };
constexpr bool space(wchar_t c) noexcept{return c==L' '||c==L'\t'||c==L'\r'||c==L'\n';}
constexpr std::wstring_view trim(std::wstring_view s) noexcept {
    while(!s.empty()&&space(s.front()))s.remove_prefix(1);
    while(!s.empty()&&space(s.back()))s.remove_suffix(1);
    return s;
}
constexpr bool same(std::wstring_view a,std::wstring_view b) noexcept {
    a=trim(a);
    if(a.size()!=b.size())return false;
    for(std::size_t i=0;i<b.size();++i){
        auto c=a[i];if(c>=L'A'&&c<=L'Z')c+=L'a'-L'A';
        if(c!=b[i])return false;
    }
    return true;
}
constexpr Mode parseMode(std::wstring_view value) noexcept {
    return same(value,L"xinput")?Mode::xinput:same(value,L"sdl3")?Mode::sdl3:
        same(value,L"auto")?Mode::automatic:same(value,L"hybrid")?Mode::hybrid:Mode::invalid;
}
constexpr bool exclusive(Mode m)noexcept{return m==Mode::xinput||m==Mode::sdl3;}
constexpr const char* modeName(Mode mode) noexcept {
    return mode==Mode::xinput?"xinput":mode==Mode::sdl3?"sdl3":mode==Mode::automatic?"auto":mode==Mode::hybrid?"hybrid":"invalid";
}
struct Priority {
    Mode first=Mode::invalid,second=Mode::invalid;
    constexpr bool valid()const noexcept{return exclusive(first)&&exclusive(second)&&first!=second;}
};
constexpr Priority parsePriority(std::wstring_view value)noexcept{
    const auto comma=value.find(L',');
    if(comma==std::wstring_view::npos)return {};
    const Priority p{parseMode(value.substr(0,comma)),parseMode(value.substr(comma+1))};
    return p.valid()?p:Priority{};
}
constexpr std::optional<bool> parseFallback(std::wstring_view value)noexcept{
    if(same(value,L"true")||same(value,L"1"))return true;
    if(same(value,L"false")||same(value,L"0"))return false;
    return std::nullopt;
}
// Shared parser for optional INI switches. Invalid values never enable a
// permission such as ShareSDL; caller selects the explicit default.
constexpr bool boolOr(std::wstring_view value,bool fallback)noexcept{
    return parseFallback(value).value_or(fallback);
}
constexpr std::uint32_t parsePulseMs(std::wstring_view value)noexcept{
    value=trim(value);
    if(value.empty()||value.size()>4)return 250;
    std::uint32_t ms=0;
    for(const auto c:value){
        if(c<L'0'||c>L'9')return 250;
        ms=ms*10u+static_cast<std::uint32_t>(c-L'0');
    }
    return ms>=1&&ms<=1000?ms:250;
}
constexpr bool parseHeldMode(std::wstring_view value)noexcept{return same(value,L"held");}
constexpr std::uint32_t parseBoundedMs(std::wstring_view value,std::uint32_t lo,std::uint32_t hi,std::uint32_t fallback)noexcept{
    value=trim(value);
    if(value.empty()||value.size()>6)return fallback;
    std::uint32_t ms=0;
    for(const auto c:value){if(c<L'0'||c>L'9')return fallback;ms=ms*10u+static_cast<std::uint32_t>(c-L'0');}
    return ms>=lo&&ms<=hi?ms:fallback;
}
struct Plan {
    std::array<Mode,2> modes{Mode::invalid,Mode::invalid};
    unsigned count=0;
};
constexpr Plan makePlan(Mode requested,Priority p,bool fallback)noexcept{
    if(exclusive(requested))return {{requested,Mode::invalid},1};
    if(requested==Mode::automatic&&p.valid())return {{p.first,p.second},fallback?2u:1u};
    return {};
}
template<class Result> struct Selection {
    Mode selected=Mode::invalid;
    Result status{};
    unsigned attempts=0;
};
// Probe startup exactly once per permitted backend. A successful startup
// never probes the other provider, even if the current inventory is empty.
// The attempt function owns all per-attempt cleanup on failure.
template<class Result,class Attempt,class Success>
Selection<Result> choose(Plan plan,Result invalid,Attempt&& tryStart,Success&& successful){
    Selection<Result> out{Mode::invalid,invalid,0};
    for(unsigned i=0;i<plan.count&&i<plan.modes.size();++i){
        const auto candidate=plan.modes[i];
        if(!exclusive(candidate))break;
        ++out.attempts;
        out.status=tryStart(candidate);
        if(successful(out.status)){out.selected=candidate;break;}
    }
    return out;
}
}

