#pragma once
// 1.6: portable helpers for [SDL3] MappingsFile (SDL_GameControllerDB format)
// and for the "sdl device" diagnostic line. No SDL, no Windows: the facade
// reads the file, hands the buffer to SDL_AddGamepadMappingsFromIO and uses
// these helpers only to summarise and to describe what SDL reports.
//
// SDL 3.4.22 facts this mirrors (src/joystick/SDL_gamepad.c):
//  - SDL_AddGamepadMappingsFromIO keeps only lines carrying "platform:<name>,"
//    whose name matches the running platform ("Windows" for this DLL, even
//    under Wine); lines without a platform field are ignored by SDL.
//  - Mapping GUIDs are matched with the CRC cleared, then without version.
//  - GUID layout: bus(LE16) crc(LE16) vendor(LE16) 0 product(LE16) 0
//    version(LE16) driver_signature driver_data.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace unified {
namespace sdl_mappings {

constexpr std::size_t maxFileBytes=4u*1024u*1024u;   // the community DB is < 1 MiB
constexpr std::size_t maxStoredGuids=20000;
constexpr std::size_t guidHexLength=32;

struct Summary {
    unsigned lines=0;          // non-empty lines, comments included
    unsigned comments=0;
    unsigned windows=0;        // platform:Windows (the only lines SDL keeps here)
    unsigned otherPlatform=0;  // platform:Linux, Mac OS X, Android, iOS...
    unsigned noPlatform=0;     // ignored by SDL_AddGamepadMappingsFromIO
    unsigned malformed=0;      // fewer than two fields or an unterminated platform
    bool bom=false;            // UTF-8 BOM stripped before SDL sees the text
    std::vector<std::string> guids; // lowercase GUIDs of the platform:Windows lines
};

inline char lower(char c) noexcept {return c>='A'&&c<='Z'?static_cast<char>(c-'A'+'a'):c;}
inline bool isHex(char c) noexcept {c=lower(c);return (c>='0'&&c<='9')||(c>='a'&&c<='f');}
inline bool equalsIgnoreCase(std::string_view a,std::string_view b) noexcept {
    if(a.size()!=b.size())return false;
    for(std::size_t i=0;i<a.size();++i)if(lower(a[i])!=lower(b[i]))return false;
    return true;
}
inline bool validGuid(std::string_view g) noexcept {
    return g.size()==guidHexLength&&std::all_of(g.begin(),g.end(),isHex);
}
inline std::string lowerCopy(std::string_view s) {
    std::string out(s);for(auto& c:out)c=lower(c);return out;
}

// Text actually given to SDL: without a leading UTF-8 BOM.
inline std::string_view payload(std::string_view text) noexcept {
    if(text.size()>=3&&static_cast<unsigned char>(text[0])==0xEF&&static_cast<unsigned char>(text[1])==0xBB&&
        static_cast<unsigned char>(text[2])==0xBF)text.remove_prefix(3);
    return text;
}

inline Summary summarize(std::string_view text) {
    Summary s;
    s.bom=payload(text).size()!=text.size();
    text=payload(text);
    std::size_t pos=0;
    while(pos<=text.size()){
        auto end=text.find('\n',pos);if(end==std::string_view::npos)end=text.size();
        auto line=text.substr(pos,end-pos);pos=end+1;
        while(!line.empty()&&(line.back()=='\r'||line.back()==' '||line.back()=='\t'))line.remove_suffix(1);
        auto content=line;
        while(!content.empty()&&(content.front()==' '||content.front()=='\t'))content.remove_prefix(1);
        if(content.empty()){if(end==text.size())break;continue;}
        ++s.lines;
        if(content.front()=='#'){++s.comments;continue;}
        // SDL takes everything before the first comma as the GUID: a leading
        // blank shifts it and the line never matches a device.
        if(content.size()!=line.size()){++s.malformed;continue;}
        const auto first=line.find(',');
        if(first==std::string_view::npos||line.find(',',first+1)==std::string_view::npos){++s.malformed;continue;}
        constexpr std::string_view field="platform:";
        const auto at=line.find(field);
        if(at==std::string_view::npos){++s.noPlatform;continue;}
        const auto value=at+field.size();
        const auto comma=line.find(',',value);
        if(comma==std::string_view::npos){++s.malformed;continue;}   // SDL skips it too
        // SDL_strncasecmp(platform,"Windows",platform_len): a prefix of "Windows" matches.
        constexpr std::string_view windows="Windows";
        const auto platform=line.substr(value,comma-value);
        if(platform.size()>windows.size()||!equalsIgnoreCase(platform,windows.substr(0,platform.size()))){++s.otherPlatform;continue;}
        ++s.windows;
        const auto guid=line.substr(0,first);
        if(validGuid(guid)&&s.guids.size()<maxStoredGuids)s.guids.push_back(lowerCopy(guid));
    }
    return s;
}

// SDL matching rule: device CRC (bytes 2-3, hex 4..7) cleared; a mapping
// written with a CRC only matches that CRC (SDL moves it to a crc: field);
// second pass without version (bytes 12-13) only for vendor+product GUIDs.
inline bool usesVersion(std::string_view g) noexcept;
inline std::string normalized(std::string_view guid,bool clearVersion) {
    auto g=lowerCopy(guid);
    if(g.size()!=guidHexLength)return g;
    for(std::size_t i=4;i<8;++i)g[i]='0';
    if(clearVersion)for(std::size_t i=24;i<28;++i)g[i]='0';
    return g;
}
inline bool fromFile(const std::vector<std::string>& guids,std::string_view deviceGuid) {
    if(!validGuid(deviceGuid))return false;
    const auto crc=lowerCopy(deviceGuid.substr(4,4));
    for(const bool clearVersion:{false,true}){
        if(clearVersion&&!usesVersion(deviceGuid))break;
        const auto device=normalized(deviceGuid,clearVersion);
        for(const auto& g:guids){
            const auto fileCrc=std::string_view(g).substr(4,4);
            if(fileCrc!="0000"&&fileCrc!=crc)continue;
            if(normalized(g,clearVersion)==device)return true;
        }
    }
    return false;
}

inline unsigned hexByte(std::string_view g,std::size_t byte) noexcept {
    const auto digit=[](char c)->unsigned{c=lower(c);return c<='9'?static_cast<unsigned>(c-'0'):static_cast<unsigned>(c-'a'+10);};
    return digit(g[byte*2])*16u+digit(g[byte*2+1]);
}
inline bool usesVersion(std::string_view g) noexcept {
    return validGuid(g)&&(hexByte(g,4)|hexByte(g,5))&&(hexByte(g,8)|hexByte(g,9));
}
// UTF-16 text (Notepad "Unicode") cannot be read by SDL's parser.
inline bool utf16(std::string_view text) noexcept {
    return text.size()>=2&&((static_cast<unsigned char>(text[0])==0xFF&&static_cast<unsigned char>(text[1])==0xFE)||
        (static_cast<unsigned char>(text[0])==0xFE&&static_cast<unsigned char>(text[1])==0xFF));
}
// Bus as declared by the SDL driver (XInput and RawInput always say USB).
inline const char* busName(std::string_view guid) noexcept {
    if(!validGuid(guid))return "unknown";
    switch(static_cast<int>(hexByte(guid,0)|(hexByte(guid,1)<<8))){
    case 0x00:return "unknown";case 0x03:return "usb";case 0x05:return "bluetooth";case 0xff:return "virtual";
    default:return "other";
    }
}
// SDL Windows driver from the GUID signature byte (only meaningful when the
// GUID carries a vendor id; otherwise SDL stores the name there).
inline const char* driverName(std::string_view guid) noexcept {
    if(!validGuid(guid))return "unknown";
    if(!(hexByte(guid,4)|hexByte(guid,5)))return "unknown";
    switch(static_cast<int>(hexByte(guid,14))){
    case 0x00:return "directinput";case 'x':return "xinput";case 'h':return "hidapi";case 'r':return "rawinput";
    case 'w':return "wgi";case 'v':return "virtual";case 'g':return "gameinput";
    default:return "other";
    }
}

// Path option: relative values are resolved next to gameinput.dll.
inline bool absolutePath(std::wstring_view v) noexcept {
    return (v.size()>=2&&v[1]==L':')||(!v.empty()&&(v[0]==L'\\'||v[0]==L'/'));
}
inline std::wstring resolve(std::wstring_view directory,std::wstring_view value) {
    while(!value.empty()&&(value.front()==L' '||value.front()==L'\t'||value.front()==L'"'))value.remove_prefix(1);
    while(!value.empty()&&(value.back()==L' '||value.back()==L'\t'||value.back()==L'"'))value.remove_suffix(1);
    if(value.empty())return {};
    if(absolutePath(value))return std::wstring(value);
    return std::wstring(directory)+std::wstring(value);
}
inline std::wstring_view basename(std::wstring_view path) noexcept {
    const auto slash=path.find_last_of(L"\\/");
    return slash==std::wstring_view::npos?path:path.substr(slash+1);
}

// Device strings are quoted in the log: no quotes, no control characters,
// bounded length (paths can be long HID instance paths).
inline std::string logSafe(std::string_view s,std::size_t max=96) {
    std::string out;
    for(const char c:s){
        if(out.size()>=max){out+="...";break;}
        const auto u=static_cast<unsigned char>(c);
        out.push_back(u<0x20||u==0x7f||c=='"'?'?':c);
    }
    return out;
}

}
}
