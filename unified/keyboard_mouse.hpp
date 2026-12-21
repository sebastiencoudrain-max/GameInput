// 1.8: keyboard and mouse through Win32 raw input (portable part, no Windows,
// SDL or COM dependency). The facade reads RAWKEYBOARD/RAWMOUSE records on the
// owner thread and feeds them here; this header holds the value types, the
// raw-record normalization, the owner-side trackers and the fixture script
// parser, so they run under the portable sanitizer gates.
//
// One aggregate keyboard and one aggregate mouse: every physical keyboard or
// mouse of the session contributes to the same logical device. Values are
// never logged (no key, character or position reaches the journal).
#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace unified::kbm {

// GameInputKind bits.
constexpr std::uint32_t kindKeyboard=0x10u,kindMouse=0x20u;
// GameInputMouseButtons bits (v0/v1/v2).
constexpr std::uint32_t buttonLeft=0x1u,buttonRight=0x2u,buttonMiddle=0x4u,button4=0x8u,button5=0x10u;
constexpr std::uint32_t supportedButtons=buttonLeft|buttonRight|buttonMiddle|button4|button5;
// Keys held at the same time that a reading can carry (keyboard info reports it).
constexpr std::size_t maxKeys=32;

struct Key {
    std::uint32_t scanCode=0,codePoint=0;
    std::uint8_t virtualKey=0;
    bool deadKey=false;
    bool operator==(const Key& o) const noexcept {
        return scanCode==o.scanCode&&codePoint==o.codePoint&&virtualKey==o.virtualKey&&deadKey==o.deadKey;
    }
    bool operator!=(const Key& o) const noexcept {return !(*this==o);}
};
// Published state of the keyboard or mouse device. Mouse positions and wheels
// are cumulative counters since the device appeared, as in GameInput.
struct State {
    std::array<Key,maxKeys> keys{};
    std::uint32_t keyCount=0;
    std::uint32_t buttons=0;
    std::int64_t x=0,y=0,wheelX=0,wheelY=0;
    bool operator==(const State& o) const noexcept {
        if(keyCount!=o.keyCount||buttons!=o.buttons||x!=o.x||y!=o.y||wheelX!=o.wheelX||wheelY!=o.wheelY)return false;
        for(std::uint32_t i=0;i<keyCount&&i<maxKeys;++i)if(keys[i]!=o.keys[i])return false;
        return true;
    }
    bool operator!=(const State& o) const noexcept {return !(*this==o);}
};
// Rest state while input is withheld (background or focus policy): no key or
// button held. Cumulative counters keep their value, so a game computing
// deltas never sees a jump back to zero.
inline State rest(State s) noexcept {
    s.keys={};s.keyCount=0;s.buttons=0;
    return s;
}

// ---- RAWKEYBOARD normalization ------------------------------------------
// RI_KEY_BREAK, RI_KEY_E0, RI_KEY_E1.
constexpr std::uint16_t flagBreak=0x1u,flagE0=0x2u,flagE1=0x4u;
// Virtual keys used for left/right resolution.
constexpr std::uint8_t vkShift=0x10u,vkControl=0x11u,vkMenu=0x12u;
constexpr std::uint8_t vkLeftShift=0xa0u,vkRightShift=0xa1u,vkLeftControl=0xa2u,vkRightControl=0xa3u,vkLeftMenu=0xa4u,vkRightMenu=0xa5u;
struct RawKey {
    std::uint32_t scanCode=0;
    std::uint8_t virtualKey=0;
    bool down=false;
    bool valid=false;
};
// Make code plus prefix (0xE0xx, 0xE1xx). Generic Shift/Ctrl/Alt are resolved
// to their left/right virtual key. Fake keys (VKey 0xFF, e.g. the shift
// sequences Windows wraps around some extended keys), overrun (make code
// 0xFF) and empty records are ignored.
inline RawKey normalize(std::uint16_t makeCode,std::uint16_t flags,std::uint16_t vkey) noexcept {
    RawKey k;
    if(vkey==0||vkey>=0xffu||makeCode==0||makeCode>=0xffu)return k;
    k.scanCode=makeCode|((flags&flagE0)?0xe000u:0u)|((flags&flagE1)?0xe100u:0u);
    auto vk=static_cast<std::uint8_t>(vkey);
    if(vk==vkShift)vk=makeCode==0x36u?vkRightShift:vkLeftShift;
    else if(vk==vkControl)vk=(flags&flagE0)?vkRightControl:vkLeftControl;
    else if(vk==vkMenu)vk=(flags&flagE0)?vkRightMenu:vkLeftMenu;
    k.virtualKey=vk;
    k.down=!(flags&flagBreak);
    k.valid=true;
    return k;
}
// MAPVK_VK_TO_CHAR result: low word is the character of the key in the active
// layout (letters upper case), the top bit marks a dead key. GameInput's
// codePoint is "the glyph that the system believes is printed on the
// associated keycap" (for key labels, not text input): kept as returned.
inline Key keyFrom(const RawKey& raw,std::uint32_t mapped) noexcept {
    Key k;
    k.scanCode=raw.scanCode;k.virtualKey=raw.virtualKey;
    k.deadKey=(mapped&0x80000000u)!=0;
    k.codePoint=mapped&0xffffu;
    return k;
}

// Owner-side set of held keys, in press order. Auto-repeat (a second make of
// a held key) changes nothing. Beyond maxKeys, further keys are counted, not
// stored, until a key is released.
class Keyboard {
    std::vector<Key> held_;
public:
    std::uint64_t overflow=0;
    bool press(const Key& k) {
        for(const auto& h:held_)if(h.scanCode==k.scanCode)return false;
        if(held_.size()>=maxKeys){++overflow;return false;}
        held_.push_back(k);return true;
    }
    bool release(std::uint32_t scanCode) {
        const auto it=std::find_if(held_.begin(),held_.end(),[scanCode](const Key& h){return h.scanCode==scanCode;});
        if(it==held_.end())return false;
        held_.erase(it);return true;
    }
    void clear() noexcept {held_.clear();}
    std::size_t size() const noexcept {return held_.size();}
    void fill(State& s) const noexcept {
        s.keys={};s.keyCount=static_cast<std::uint32_t>(held_.size());
        for(std::size_t i=0;i<held_.size();++i)s.keys[i]=held_[i];
    }
};

// ---- RAWMOUSE ----------------------------------------------------------
// usFlags: MOUSE_MOVE_ABSOLUTE, MOUSE_VIRTUAL_DESKTOP.
constexpr std::uint16_t moveAbsolute=0x1u,virtualDesktop=0x2u;
// usButtonFlags.
constexpr std::uint16_t leftDown=0x1u,leftUp=0x2u,rightDown=0x4u,rightUp=0x8u,middleDown=0x10u,middleUp=0x20u,
    b4Down=0x40u,b4Up=0x80u,b5Down=0x100u,b5Up=0x200u,wheelFlag=0x400u,hwheelFlag=0x800u;
class Mouse {
    bool absoluteKnown_=false;
    std::int64_t lastX_=0,lastY_=0;
public:
    std::uint32_t buttons=0;
    std::int64_t x=0,y=0,wheelX=0,wheelY=0;
    void move(std::int32_t dx,std::int32_t dy) noexcept {x+=dx;y+=dy;}
    // Absolute records (remote desktop, tablets, some virtual machines):
    // 0..65535 over the screen (or virtual desktop) in pixels, converted to
    // a relative motion from the previous absolute record. The first record
    // only sets the reference.
    void absolute(std::int32_t nx,std::int32_t ny,std::int32_t width,std::int32_t height) noexcept {
        if(width<=0||height<=0)return;
        const auto px=static_cast<std::int64_t>(nx)*width/65535;
        const auto py=static_cast<std::int64_t>(ny)*height/65535;
        if(absoluteKnown_){x+=px-lastX_;y+=py-lastY_;}
        absoluteKnown_=true;lastX_=px;lastY_=py;
    }
    void buttonFlags(std::uint16_t flags,std::int16_t data) noexcept {
        const auto edge=[&](std::uint16_t down,std::uint16_t up,std::uint32_t bit){
            if(flags&down)buttons|=bit;
            if(flags&up)buttons&=~bit;
        };
        edge(leftDown,leftUp,buttonLeft);edge(rightDown,rightUp,buttonRight);edge(middleDown,middleUp,buttonMiddle);
        edge(b4Down,b4Up,button4);edge(b5Down,b5Up,button5);
        if(flags&wheelFlag)wheelY+=data;
        if(flags&hwheelFlag)wheelX+=data;
    }
    // Background or lost focus: nothing stays held, the next absolute record
    // starts a new reference. Counters are kept.
    void release() noexcept {buttons=0;absoluteKnown_=false;}
    void fill(State& s) const noexcept {s.buttons=buttons;s.x=x;s.y=y;s.wheelX=wheelX;s.wheelY=wheelY;}
};

// Owner-side activity counters (journal: counts only, never values).
struct Stats {
    std::uint64_t keyEvents=0,mouseEvents=0,ignoredBackground=0,ignoredRecords=0,backgroundReleases=0;
    bool operator==(const Stats& o) const noexcept {
        return keyEvents==o.keyEvents&&mouseEvents==o.mouseEvents&&ignoredBackground==o.ignoredBackground&&
            ignoredRecords==o.ignoredRecords&&backgroundReleases==o.backgroundReleases;
    }
    bool operator!=(const Stats& o) const noexcept {return !(*this==o);}
};

// ---- Fixture script (test DLL only) -------------------------------------
// "kd:<scan>:<vk>" key down, "ku:<scan>" key up (hex), "m:<dx>:<dy>",
// "bd:<bit>" / "bu:<bit>" (GameInputMouseButtons bit, hex), "w:<delta>",
// "hw:<delta>". Tokens are separated by ';'. Unknown tokens make the whole
// script invalid (nothing applied).
struct ScriptEvent {
    enum class Kind {keyDown,keyUp,move,buttonDown,buttonUp,wheel,hwheel} kind=Kind::move;
    std::int64_t a=0,b=0;
};
namespace detail {
inline std::optional<std::int64_t> number(std::string_view text,int base) {
    if(text.empty()||text.size()>16)return std::nullopt;
    const std::string copy(text);
    char* end=nullptr;
    const long long v=std::strtoll(copy.c_str(),&end,base);
    if(!end||*end!='\0')return std::nullopt;
    return static_cast<std::int64_t>(v);
}
inline std::vector<std::string_view> split(std::string_view text,char separator) {
    std::vector<std::string_view> out;
    std::size_t start=0;
    while(start<=text.size()){
        const auto next=text.find(separator,start);
        out.push_back(text.substr(start,next==std::string_view::npos?std::string_view::npos:next-start));
        if(next==std::string_view::npos)break;
        start=next+1;
    }
    return out;
}
}
inline std::optional<std::vector<ScriptEvent>> parseScript(std::string_view text) {
    std::vector<ScriptEvent> out;
    if(text.size()>4096)return std::nullopt;
    for(const auto token:detail::split(text,';')){
        if(token.empty())continue;
        const auto parts=detail::split(token,':');
        const auto op=parts[0];
        ScriptEvent e;
        const auto arg=[&](std::size_t i,int base){return i<parts.size()?detail::number(parts[i],base):std::nullopt;};
        if(op=="kd"&&parts.size()==3){
            const auto s=arg(1,16),v=arg(2,16);
            if(!s||!v||*s<=0||*s>0xffff||*v<=0||*v>0xfe)return std::nullopt;
            e.kind=ScriptEvent::Kind::keyDown;e.a=*s;e.b=*v;
        }else if(op=="ku"&&parts.size()==2){
            const auto s=arg(1,16);
            if(!s||*s<=0||*s>0xffff)return std::nullopt;
            e.kind=ScriptEvent::Kind::keyUp;e.a=*s;
        }else if(op=="m"&&parts.size()==3){
            const auto dx=arg(1,10),dy=arg(2,10);
            if(!dx||!dy||*dx<-100000||*dx>100000||*dy<-100000||*dy>100000)return std::nullopt;
            e.kind=ScriptEvent::Kind::move;e.a=*dx;e.b=*dy;
        }else if((op=="bd"||op=="bu")&&parts.size()==2){
            const auto bit=arg(1,16);
            if(!bit||*bit<=0||(static_cast<std::uint64_t>(*bit)&~static_cast<std::uint64_t>(supportedButtons)))return std::nullopt;
            e.kind=op=="bd"?ScriptEvent::Kind::buttonDown:ScriptEvent::Kind::buttonUp;e.a=*bit;
        }else if((op=="w"||op=="hw")&&parts.size()==2){
            const auto d=arg(1,10);
            if(!d||*d<-32768||*d>32767)return std::nullopt;
            e.kind=op=="w"?ScriptEvent::Kind::wheel:ScriptEvent::Kind::hwheel;e.a=*d;
        }else return std::nullopt;
        out.push_back(e);
    }
    return out;
}
// Applies a parsed script through the same trackers as raw input.
inline void apply(const std::vector<ScriptEvent>& events,Keyboard& keyboard,Mouse& mouse,Stats& stats) {
    for(const auto& e:events){
        switch(e.kind){
        case ScriptEvent::Kind::keyDown:{
            Key k;k.scanCode=static_cast<std::uint32_t>(e.a);k.virtualKey=static_cast<std::uint8_t>(e.b);
            ++stats.keyEvents;keyboard.press(k);break;}
        case ScriptEvent::Kind::keyUp:++stats.keyEvents;keyboard.release(static_cast<std::uint32_t>(e.a));break;
        case ScriptEvent::Kind::move:++stats.mouseEvents;mouse.move(static_cast<std::int32_t>(e.a),static_cast<std::int32_t>(e.b));break;
        case ScriptEvent::Kind::buttonDown:++stats.mouseEvents;mouse.buttons|=static_cast<std::uint32_t>(e.a);break;
        case ScriptEvent::Kind::buttonUp:++stats.mouseEvents;mouse.buttons&=~static_cast<std::uint32_t>(e.a);break;
        case ScriptEvent::Kind::wheel:++stats.mouseEvents;mouse.wheelY+=e.a;break;
        case ScriptEvent::Kind::hwheel:++stats.mouseEvents;mouse.wheelX+=e.a;break;
        }
    }
}

} // namespace unified::kbm
