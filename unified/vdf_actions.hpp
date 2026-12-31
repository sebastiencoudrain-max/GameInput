// Equivalents of native Steam Input actions (portable part).
//
// A game with native Steam Input support binds "game_action" entries that only
// Steam can deliver. This small text file, written per game, says which keys
// or mouse input do the same thing:
//
//   ; comment
//   dig_tool = key_press G
//   radiation_overlay = key_press LEFT_SHIFT + key_press F4
//   camera_zoom_in = mouse_wheel SCROLL_UP hold_repeats
//   Camera = keys W S A D        (up down left right)
//   Cursor = cursor 1100         (pixels per second, optional)
#pragma once
#include "vdf_profile.hpp"
#include "vdf_keys.hpp"
#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace unified::vdf {

struct DigitalAction {std::string name;std::vector<Binding> bindings;bool repeat=false;};
struct AnalogAction {
    std::string name;
    bool cursor=false;                 // otherwise four keys
    double speed=0;                    // cursor: 0 keeps the profile sensitivity
    std::array<KeyCode,4> keys{};      // up, down, left, right
};
struct ActionMap {
    std::vector<DigitalAction> digital;std::vector<AnalogAction> analog;
    const DigitalAction* findDigital(std::string_view n) const noexcept {for(const auto& a:digital)if(detail::sameKey(a.name,n))return &a;return nullptr;}
    const AnalogAction* findAnalog(std::string_view n) const noexcept {for(const auto& a:analog)if(detail::sameKey(a.name,n))return &a;return nullptr;}
};

// Valid lines are kept; the returned list holds the numbers of refused lines.
inline std::vector<std::size_t> parseActions(std::string_view text,ActionMap& out){
    out=ActionMap{};std::vector<std::size_t> refused;
    if(text.size()>=3&&text.substr(0,3)=="\xEF\xBB\xBF")text.remove_prefix(3);
    if(text.size()>(1u<<16)){refused.push_back(0);return refused;}
    static constexpr detail::Name<Command> commands[]={{"key_press",Command::keyPress},{"mouse_button",Command::mouseButton},{"mouse_wheel",Command::mouseWheel}};
    std::size_t line=0;
    while(!text.empty()){
        ++line;const std::size_t cut=text.find('\n');
        const std::string_view row=detail::trim(text.substr(0,cut));
        text.remove_prefix(cut==std::string_view::npos?text.size():cut+1);
        if(row.empty()||row[0]==';'||row[0]=='#'||row[0]=='[')continue;
        const std::size_t eq=row.find('=');
        const std::string name(detail::trim(row.substr(0,eq)));
        if(eq==std::string_view::npos||name.empty()||out.findDigital(name)||out.findAnalog(name)||out.digital.size()+out.analog.size()>=512){refused.push_back(line);continue;}
        const auto first=detail::words(row.substr(eq+1));
        if(first.empty())continue;                     // "name =" : deliberately left out
        if(detail::sameKey(first[0],"keys")||detail::sameKey(first[0],"cursor")){
            AnalogAction a;a.name=name;a.cursor=detail::sameKey(first[0],"cursor");bool ok=true;
            if(a.cursor){
                const auto v=first.size()==2?detail::number(first[1]):std::nullopt;
                ok=first.size()==1||(v&&*v>=50&&*v<=10000);
                if(v)a.speed=static_cast<double>(*v);
            }else{
                ok=first.size()==5;
                for(std::size_t i=0;ok&&i<4;++i){const auto k=keyOf(first[i+1]);if(k)a.keys[i]=*k;else ok=false;}
            }
            if(ok)out.analog.push_back(std::move(a));else refused.push_back(line);
            continue;
        }
        DigitalAction d;d.name=name;bool ok=true;std::vector<std::string> part;
        const auto close=[&]{
            if(part.size()==3&&detail::sameKey(part[2],"hold_repeats")){d.repeat=true;part.pop_back();}
            if(part.size()!=2){ok=false;return;}
            Binding b;b.command=detail::lookup(commands,part[0],Command::unknown);b.route=Route::output;b.args={part[1]};b.line=line;
            ok=ok&&((b.command==Command::keyPress&&keyOf(part[1]))||(b.command==Command::mouseButton&&mouseButtonOf(part[1]))||(b.command==Command::mouseWheel&&wheelOf(part[1])));
            d.bindings.push_back(std::move(b));part.clear();
        };
        for(const auto& w:first){if(w=="+")close();else part.push_back(w);if(!ok)break;}
        if(ok)close();
        if(ok&&d.bindings.size()<=8)out.digital.push_back(std::move(d));else refused.push_back(line);
    }
    return refused;
}

}  // namespace unified::vdf
