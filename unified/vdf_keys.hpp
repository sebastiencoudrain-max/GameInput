// Steam Input key, mouse button and wheel names (portable, no Windows header).
#pragma once
#include "vdf_profile.hpp"
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

namespace unified::vdf {

// Windows virtual key and US set 1 scan code. The host prefers the scan code
// of the active layout and falls back to this one.
struct KeyCode {
    std::uint16_t vk=0,scan=0;
    bool extended=false;
};
inline std::optional<KeyCode> keyOf(std::string_view name) noexcept {
    struct Entry {const char* name;KeyCode key;};
    static constexpr Entry named[]={
        {"RETURN",{0x0d,0x1c}},{"ENTER",{0x0d,0x1c}},{"ESCAPE",{0x1b,0x01}},{"BACKSPACE",{0x08,0x0e}},{"TAB",{0x09,0x0f}},{"SPACE",{0x20,0x39}},
        {"DASH",{0xbd,0x0c}},{"EQUALS",{0xbb,0x0d}},{"LEFT_BRACKET",{0xdb,0x1a}},{"RIGHT_BRACKET",{0xdd,0x1b}},{"BACKSLASH",{0xdc,0x2b}},{"BACK_SLASH",{0xdc,0x2b}},
        {"SEMICOLON",{0xba,0x27}},{"SINGLE_QUOTE",{0xde,0x28}},{"BACK_TICK",{0xc0,0x29}},{"COMMA",{0xbc,0x33}},{"PERIOD",{0xbe,0x34}},{"FORWARD_SLASH",{0xbf,0x35}},
        {"CAPSLOCK",{0x14,0x3a}},{"CAPS_LOCK",{0x14,0x3a}},{"SCROLL_LOCK",{0x91,0x46}},{"NUM_LOCK",{0x90,0x45,true}},{"PRINT_SCREEN",{0x2c,0x37,true}},
        {"INSERT",{0x2d,0x52,true}},{"DELETE",{0x2e,0x53,true}},{"HOME",{0x24,0x47,true}},{"END",{0x23,0x4f,true}},{"PAGE_UP",{0x21,0x49,true}},{"PAGE_DOWN",{0x22,0x51,true}},
        {"UP_ARROW",{0x26,0x48,true}},{"DOWN_ARROW",{0x28,0x50,true}},{"LEFT_ARROW",{0x25,0x4b,true}},{"RIGHT_ARROW",{0x27,0x4d,true}},
        {"LEFT_SHIFT",{0xa0,0x2a}},{"RIGHT_SHIFT",{0xa1,0x36}},{"LEFT_CONTROL",{0xa2,0x1d}},{"RIGHT_CONTROL",{0xa3,0x1d,true}},{"LEFT_ALT",{0xa4,0x38}},{"RIGHT_ALT",{0xa5,0x38,true}},
        {"LEFT_WINDOWS",{0x5b,0x5b,true}},{"RIGHT_WINDOWS",{0x5c,0x5c,true}},
        {"KEYPAD_0",{0x60,0x52}},{"KEYPAD_1",{0x61,0x4f}},{"KEYPAD_2",{0x62,0x50}},{"KEYPAD_3",{0x63,0x51}},{"KEYPAD_4",{0x64,0x4b}},{"KEYPAD_5",{0x65,0x4c}},
        {"KEYPAD_6",{0x66,0x4d}},{"KEYPAD_7",{0x67,0x47}},{"KEYPAD_8",{0x68,0x48}},{"KEYPAD_9",{0x69,0x49}},{"KEYPAD_PERIOD",{0x6e,0x53}},{"KEYPAD_PLUS",{0x6b,0x4e}},
        {"KEYPAD_DASH",{0x6d,0x4a}},{"KEYPAD_ASTERISK",{0x6a,0x37}},{"KEYPAD_FORWARD_SLASH",{0x6f,0x35,true}},{"KEYPAD_ENTER",{0x0d,0x1c,true}},
        {"F11",{0x7a,0x57}},{"F12",{0x7b,0x58}}};
    static constexpr std::uint16_t letters[]={0x1e,0x30,0x2e,0x20,0x12,0x21,0x22,0x23,0x17,0x24,0x25,0x26,0x32,0x31,0x18,0x19,0x10,0x13,0x1f,0x14,0x16,0x2f,0x11,0x2d,0x15,0x2c};
    if(name.size()==1){
        const char c=detail::lower(name[0]);
        if(c>='a'&&c<='z')return KeyCode{static_cast<std::uint16_t>('A'+(c-'a')),letters[c-'a'],false};
        if(c>='0'&&c<='9')return KeyCode{static_cast<std::uint16_t>(c),static_cast<std::uint16_t>(c=='0'?0x0b:0x02+(c-'1')),false};
    }
    if(name.size()==2&&detail::lower(name[0])=='f'&&name[1]>='1'&&name[1]<='9')
        return KeyCode{static_cast<std::uint16_t>(0x70+(name[1]-'1')),static_cast<std::uint16_t>(0x3b+(name[1]-'1')),false};
    if(detail::sameKey(name,"F10"))return KeyCode{0x79,0x44,false};
    for(const auto& e:named)if(detail::sameKey(name,e.name))return e.key;
    return std::nullopt;
}

enum class MouseButton {left,right,middle,back,forward};
inline std::optional<MouseButton> mouseButtonOf(std::string_view n) noexcept {
    static constexpr detail::Name<int> t[]={{"LEFT",1},{"RIGHT",2},{"MIDDLE",3},{"BACK",4},{"FORWARD",5}};
    const int v=detail::lookup(t,n,0);
    if(!v)return std::nullopt;
    return static_cast<MouseButton>(v-1);
}

// Notches, right and up positive.
inline std::optional<std::pair<int,int>> wheelOf(std::string_view n) noexcept {
    static constexpr detail::Name<int> t[]={{"SCROLL_UP",1},{"SCROLL_DOWN",2},{"SCROLL_RIGHT",3},{"SCROLL_LEFT",4}};
    switch(detail::lookup(t,n,0)){
    case 1:return std::pair<int,int>{0,1};
    case 2:return std::pair<int,int>{0,-1};
    case 3:return std::pair<int,int>{1,0};
    case 4:return std::pair<int,int>{-1,0};
    default:return std::nullopt;
    }
}

}  // namespace unified::vdf
