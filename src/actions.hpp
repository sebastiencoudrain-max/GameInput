// Equivalents of native Steam Input actions.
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
#include "profile.hpp"
#include "keys.hpp"
#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace keyb {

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

// Text to complete for any game: the native actions of a profile that have no
// equivalent yet, with their English title when the file gives one. Empty when
// nothing is missing.
inline std::string actionTemplate(const Document& doc,const Profile& profile,const ActionMap& known){
    std::vector<std::pair<std::string,std::string>> names;     // action, action set
    std::vector<std::pair<std::string,std::string>> sticks;
    const auto add=[](auto& list,const std::string& action,const std::string& set){
        for(const auto& n:list)if(detail::sameKey(n.first,action))return;
        list.emplace_back(action,set);
    };
    for(const auto& g:profile.groups()){
        for(const auto& a:g.analogActions)if(!known.findAnalog(a.second))add(sticks,a.second,a.first);
        for(const auto& i:g.inputs)for(const auto& a:i.activators)for(const auto& b:a.bindings)
            if(b.command==Command::gameAction&&!known.findDigital(b.args[1]))add(names,b.args[1],b.args[0]);
    }
    if(names.empty()&&sticks.empty())return {};
    const Node* root=detail::blockOf(doc.roots,"controller_mappings");
    const Node* actions=root?detail::blockOf(root->children,"actions"):nullptr;
    const Node* english=root?findPath(root->children,"localization/english"):nullptr;
    const auto title=[&](const std::string& action,const std::string& set){
        std::string text;const Node* s=actions?detail::blockOf(actions->children,set):nullptr;
        if(s)for(const auto& kind:s->children)if(kind.block)if(const Node* a=find(kind.children,action))
            text=unescape(a->block?detail::textOf(a->children,"title"):std::string_view(a->value));
        if(!text.empty()&&text[0]=='#'){const Node* t=english&&english->block?find(english->children,std::string_view(text).substr(1)):nullptr;text=t&&!t->block?unescape(t->value):std::string();}
        for(char& c:text)if(static_cast<unsigned char>(c)<0x20)c=' ';
        return text;
    };
    std::string out="; Native actions of this profile without a keyboard or mouse equivalent.\n"
        "; Fill the right side with the keys of the game, then save as native-actions.ini.\n"
        "; Examples: key_press G    key_press LEFT_SHIFT + key_press F4    mouse_button LEFT\n"
        ";           mouse_wheel SCROLL_UP hold_repeats    keys W S A D    cursor 1100\n[NativeActions]\n";
    if(!sticks.empty())out+="; sticks (keys or cursor)\n";
    for(const auto* list:{&sticks,&names}){
        for(const auto& n:*list){const std::string t=title(n.first,n.second);if(!t.empty())out+="; "+t+"\n";out+=n.first+" =\n";}
        if(list==&sticks&&!names.empty())out+="; buttons\n";
    }
    return out;
}

}  // namespace keyb
