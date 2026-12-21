#pragma once
// 1.7: [SDL3Devices] — controllers received as HID (SDL drivers hidapi or
// directinput) are written to gameinput.ini once, as "VVVV:PPPP=driver ; name".
// The player may change the driver; at the next start every "directinput"
// entry is removed from SDL's HIDAPI driver (SDL_HINT_HIDAPI_IGNORE_DEVICES),
// so SDL's DirectInput driver opens it instead and its DirectInput line of
// gamecontrollerdb.txt can apply. An existing key is never rewritten.
// Portable: no SDL, no Windows.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

namespace unified {
namespace hid_preferences {

enum class Driver {hidapi,directinput,invalid};

struct Id {
    std::uint16_t vendor=0,product=0;
    bool operator==(const Id& o) const noexcept {return vendor==o.vendor&&product==o.product;}
};

inline char lower(char c) noexcept {return c>='A'&&c<='Z'?static_cast<char>(c-'A'+'a'):c;}
inline int hexDigit(char c) noexcept {
    c=lower(c);
    if(c>='0'&&c<='9')return c-'0';
    if(c>='a'&&c<='f')return c-'a'+10;
    return -1;
}
inline std::string_view trim(std::string_view s) noexcept {
    while(!s.empty()&&(s.front()==' '||s.front()=='\t'||s.front()=='"'))s.remove_prefix(1);
    while(!s.empty()&&(s.back()==' '||s.back()=='\t'||s.back()=='"'||s.back()=='\r'))s.remove_suffix(1);
    return s;
}

// "0f0d:00ee" (case-insensitive, exactly 4+4 hex digits).
inline std::string key(Id id) {
    char text[10]{};
    std::snprintf(text,sizeof(text),"%04x:%04x",static_cast<unsigned>(id.vendor),static_cast<unsigned>(id.product));
    return text;
}
inline bool parseKey(std::string_view k,Id& out) noexcept {
    k=trim(k);
    if(k.size()!=9||k[4]!=':')return false;
    unsigned v=0,p=0;
    for(std::size_t i=0;i<4;++i){
        const int a=hexDigit(k[i]),b=hexDigit(k[5+i]);
        if(a<0||b<0)return false;
        v=v*16u+static_cast<unsigned>(a);p=p*16u+static_cast<unsigned>(b);
    }
    if(!v||!p)return false;
    out={static_cast<std::uint16_t>(v),static_cast<std::uint16_t>(p)};
    return true;
}

// Value: first word before ';' or blank; the rest (name) is a comment.
inline Driver parseDriver(std::string_view value) noexcept {
    value=trim(value);
    const auto end=value.find_first_of(" \t;");
    const auto word=value.substr(0,end==std::string_view::npos?value.size():end);
    const auto is=[&](std::string_view w){
        if(word.size()!=w.size())return false;
        for(std::size_t i=0;i<w.size();++i)if(lower(word[i])!=w[i])return false;
        return true;
    };
    if(is("hidapi"))return Driver::hidapi;
    if(is("directinput"))return Driver::directinput;
    return Driver::invalid;
}

// Only controllers that reach SDL as HID devices are registered.
inline bool registrable(std::string_view sdlDriver,bool testVirtual=false) noexcept {
    return sdlDriver=="hidapi"||sdlDriver=="directinput"||(testVirtual&&sdlDriver=="virtual");
}

// "hidapi ; HORIPAD mini4" — name kept on one line, bounded, no ';' or '='
// (an INI value must not look like another key).
inline std::string value(std::string_view sdlDriver,std::string_view name,std::size_t max=64) {
    std::string out(sdlDriver);
    out+=" ; ";
    std::size_t kept=0;
    for(const char c:name){
        if(kept>=max){out+="...";break;}
        const auto u=static_cast<unsigned char>(c);
        out.push_back(u<0x20||u==0x7f||c=='='||c==';'||c=='"'?'?':c);
        ++kept;
    }
    return out;
}

struct Preferences {
    std::vector<Id> directinput;   // removed from SDL HIDAPI at startup
    std::vector<Id> known;         // every valid key, whatever the driver
    unsigned entries=0,invalid=0;  // invalid key or driver word
    bool knows(Id id) const noexcept {
        for(const auto& k:known)if(k==id)return true;
        return false;
    }
};

// Text of GetPrivateProfileSection, converted to UTF-8 with '\n' between
// entries: "key=value" lines; comments (';' or '#') and blank lines skipped.
inline Preferences parseSection(std::string_view text) {
    Preferences p;
    std::size_t pos=0;
    while(pos<text.size()){
        auto end=text.find('\n',pos);if(end==std::string_view::npos)end=text.size();
        auto line=trim(text.substr(pos,end-pos));pos=end+1;
        if(line.empty()||line.front()==';'||line.front()=='#')continue;
        ++p.entries;
        const auto eq=line.find('=');
        Id id;
        if(eq==std::string_view::npos||!parseKey(line.substr(0,eq),id)){++p.invalid;continue;}
        const auto driver=parseDriver(line.substr(eq+1));
        if(driver==Driver::invalid){++p.invalid;continue;}
        if(p.knows(id))continue;   // first occurrence wins, like GetPrivateProfileString
        p.known.push_back(id);
        if(driver==Driver::directinput)p.directinput.push_back(id);
    }
    return p;
}

// 1.7.2: classify inventory evidence only. A complete, current SDL scan
// plus two complete provider inventories is required. With mixed inventories
// the same physical pad may appear twice; counts never establish identity.
enum class HintKind {none,hidden,mixed};
inline HintKind classifyHint(bool complete,bool currentScan,std::size_t xinput,std::size_t sdl,
    unsigned hidGamepads,std::size_t visible,bool defaultRoutes) noexcept {
    if(!complete||!currentScan||!sdl||!hidGamepads||!defaultRoutes)return HintKind::none;
    if(xinput&&visible)return HintKind::mixed;
    if(!xinput&&!visible)return HintKind::hidden;
    return HintKind::none;
}
struct HiddenHint {
    static constexpr std::uint64_t delayUs=3000000;
    static constexpr unsigned maxHints=8;
    std::uint64_t since=0;
    HintKind active=HintKind::none;
    bool traced=false;
    unsigned hints=0;
    // One shared cap across both kinds. Partial scans and transitions reset
    // debounce; a backwards clock also restarts the evidence window.
    bool update(HintKind kind,std::uint64_t nowUs) noexcept {
        if(kind!=active||kind==HintKind::none||nowUs<since){
            active=kind;since=nowUs;traced=false;
        }
        if(kind==HintKind::none||traced||hints>=maxHints||nowUs-since<delayUs)return false;
        traced=true;++hints;return true;
    }
    bool update(bool hidden,std::uint64_t nowUs) noexcept {
        return update(hidden?HintKind::hidden:HintKind::none,nowUs);
    }
};

// SDL_HINT_HIDAPI_IGNORE_DEVICES format: "0xVVVV/0xPPPP,0xVVVV/0xPPPP".
inline std::string ignoreList(const std::vector<Id>& ids) {
    std::string out;
    for(const auto& id:ids){
        char item[16]{};
        std::snprintf(item,sizeof(item),"0x%04x/0x%04x",static_cast<unsigned>(id.vendor),static_cast<unsigned>(id.product));
        if(!out.empty())out.push_back(',');
        out+=item;
    }
    return out;
}

}
}
