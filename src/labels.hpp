// Names shown in the radial menus (portable, UTF-8), found automatically.
//
// Many profiles bind an entry to a bare key. Its name is then looked up from
// what is known of that key. For each entry, in this order:
//   1. menu-labels.ini, when the user wants another name;
//   2. the label of the entry, or the title of its native action;
//   3. the label of the same keys elsewhere in the profile;
//   4. the action of the game using these keys (native-actions.ini);
//   5. the label of the same keys in another profile of the folder;
//   6. the keys themselves.
// Only active content is read: disabled groups often keep names of the
// template they come from ("Weapon 1"), which mean nothing for the game.
//
// menu-labels.ini has one section per menu, named after the group number:
//   [19]
//   1 = Base
#pragma once
#include "actions.hpp"
#include "keys.hpp"
#include "profile.hpp"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace keyb {

using LabelFile=std::map<std::pair<std::uint32_t,int>,std::string>;     // group, entry
struct NamedProfile {const Document* document;const Profile* profile;};
struct MenuLabels {
    std::map<const Input*,std::string> text;
    std::size_t given=0,own=0,actions=0,others=0,keys=0;      // entries by origin
    std::string missing;                    // text to complete, empty when every entry has a real name
};

// "touch_menu_button_7" -> 7, 0 when the name is something else.
inline int menuEntry(const Input& i) noexcept {
    constexpr std::string_view prefix="touch_menu_button_";
    if(i.name.size()<=prefix.size()||!detail::sameKey(std::string_view(i.name).substr(0,prefix.size()),prefix))return 0;
    const auto n=detail::number(std::string_view(i.name).substr(prefix.size()));
    return n&&*n<=64?static_cast<int>(*n):0;
}

// Valid lines are kept; the returned list holds the numbers of refused lines.
inline std::vector<std::size_t> parseLabels(std::string_view text,LabelFile& out){
    out.clear();std::vector<std::size_t> refused;
    if(text.size()>=3&&text.substr(0,3)=="\xEF\xBB\xBF")text.remove_prefix(3);
    if(text.size()>(1u<<16)){refused.push_back(0);return refused;}
    std::size_t line=0;bool inside=false;std::uint32_t group=0;
    while(!text.empty()){
        ++line;const std::size_t cut=text.find('\n');
        const std::string_view row=detail::trim(text.substr(0,cut));
        text.remove_prefix(cut==std::string_view::npos?text.size():cut+1);
        if(row.empty()||row[0]==';'||row[0]=='#')continue;
        if(row[0]=='['){
            const auto id=row.back()==']'?detail::number(detail::trim(row.substr(1,row.size()-2))):std::nullopt;
            inside=id.has_value();group=id.value_or(0);
            if(!inside)refused.push_back(line);
            continue;
        }
        const std::size_t eq=row.find('=');const auto entry=detail::number(detail::trim(row.substr(0,eq)));
        if(!inside||eq==std::string_view::npos||!entry||*entry<1||*entry>64||out.size()>=1024){refused.push_back(line);continue;}
        const std::string_view name=detail::trim(row.substr(eq+1));
        if(name.empty())continue;
        if(name.size()>120||!out.emplace(std::make_pair(group,static_cast<int>(*entry)),std::string(name)).second)refused.push_back(line);
    }
    return refused;
}

namespace detail {
inline std::string tidy(std::string s){
    for(char& c:s)if(static_cast<unsigned char>(c)<0x20)c=' ';
    return std::string(trim(s));
}
// "#token" of the profile, in the wanted language, else in English.
inline std::string localized(const Document& doc,const std::string& text,std::string_view language){
    if(text.empty()||text[0]!='#')return tidy(text);
    const Node* root=blockOf(doc.roots,"controller_mappings");const Node* all=root?blockOf(root->children,"localization"):nullptr;
    for(const std::string_view l:{language,std::string_view("english")}){
        const Node* block=all&&!l.empty()?blockOf(all->children,l):nullptr;
        const Node* t=block?find(block->children,std::string_view(text).substr(1)):nullptr;
        if(t&&!t->block&&!t->value.empty())return tidy(unescape(t->value));
    }
    return {};
}
inline std::string actionTitle(const Document& doc,const std::string& set,const std::string& action,std::string_view language){
    const Node* root=blockOf(doc.roots,"controller_mappings");const Node* actions=root?blockOf(root->children,"actions"):nullptr;
    const Node* s=actions?blockOf(actions->children,set):nullptr;
    if(s)for(const auto& kind:s->children)if(kind.block)if(const Node* a=find(kind.children,action))
        return localized(doc,unescape(a->block?textOf(a->children,"title"):std::string_view(a->value)),language);
    return {};
}
inline std::string keyName(const std::string& name){
    static constexpr std::pair<const char*,const char*> short_[]={{"DASH","-"},{"EQUALS","="},{"PERIOD","."},{"COMMA",","},{"SEMICOLON",";"},{"FORWARD_SLASH","/"},
        {"BACKSLASH","\\"},{"BACK_SLASH","\\"},{"LEFT_BRACKET","["},{"RIGHT_BRACKET","]"},{"SINGLE_QUOTE","'"},{"BACK_TICK","`"},{"LEFT_SHIFT","Shift"},{"RIGHT_SHIFT","Shift"},
        {"LEFT_CONTROL","Ctrl"},{"RIGHT_CONTROL","Ctrl"},{"LEFT_ALT","Alt"},{"RIGHT_ALT","Alt"},{"ESCAPE","Esc"},{"UP_ARROW","Up"},{"DOWN_ARROW","Down"},{"LEFT_ARROW","Left"},{"RIGHT_ARROW","Right"}};
    for(const auto& s:short_)if(sameKey(s.first,name))return s.second;
    std::string r=name;bool first=true;
    for(char& c:r){if(c=='_')c=' ';else if(!first)c=lower(c);first=c==' ';}
    if(!r.empty()&&r[0]>='a'&&r[0]<='z')r[0]=static_cast<char>(r[0]-'a'+'A');
    return r;
}
// Keys, mouse buttons and wheel of a binding list, whatever their order; empty
// when something else is bound too.
inline std::string signature(const std::vector<const Binding*>& list){
    std::vector<std::string> parts;
    for(const Binding* b:list){
        if(b->command==Command::keyPress){const auto k=keyOf(b->args[0]);if(!k)return {};parts.push_back("k"+std::to_string(k->vk)+(k->extended?"e":""));}
        else if(b->command==Command::mouseButton||b->command==Command::mouseWheel){std::string t=b->args[0];for(char& c:t)c=lower(c);parts.push_back((b->command==Command::mouseButton?"m":"w")+t);}
        else if(b->command!=Command::empty)return {};
    }
    std::sort(parts.begin(),parts.end());std::string r;
    for(const auto& p:parts)r+=p+" ";
    return r;
}
// What one press of an input sends, by kind of press. A cycle sends one
// binding at a time.
inline std::vector<std::vector<const Binding*>> pressesOf(const Input& i){
    std::vector<std::pair<Press,std::vector<const Binding*>>> found;
    for(const auto& a:i.activators){
        const bool cycle=a.bindings.size()>1&&settingInt(a.settings,"cycle").value_or(0)==1;
        for(const auto& b:a.bindings){
            auto at=std::find_if(found.begin(),found.end(),[&](const auto& f){return !cycle&&f.first==a.press;});
            if(at==found.end())at=found.insert(found.end(),{a.press,{}});
            at->second.push_back(&b);
        }
    }
    std::vector<std::vector<const Binding*>> r;for(auto& f:found)r.push_back(std::move(f.second));
    return r;
}
using KeyNames=std::map<std::string,std::string>;           // signature, name; the first one found stays
inline void namesOf(const NamedProfile& p,std::string_view language,KeyNames& out){
    for(const auto& g:p.profile->groups())for(const auto& i:g.inputs)for(const auto& press:pressesOf(i)){
        const std::string keys=signature(press);if(keys.empty())continue;
        for(const Binding* b:press)if(!b->label.empty()){const std::string t=localized(*p.document,b->label,language);if(!t.empty()){out.emplace(keys,t);break;}}
    }
}
// Title of a native action in any set of a file.
inline std::string anyTitle(const Document& doc,const std::string& action,std::string_view language){
    const Node* root=blockOf(doc.roots,"controller_mappings");const Node* actions=root?blockOf(root->children,"actions"):nullptr;
    if(actions)for(const auto& set:actions->children){const std::string t=set.block?actionTitle(doc,set.key,action,language):std::string();if(!t.empty())return t;}
    return {};
}
// "Oxygen overlay", "Power overlay", ... -> "Oxygen", "Power", ...
inline void dropCommonWord(std::vector<std::string*>& names){
    std::map<std::string,std::size_t> last;
    const auto tail=[](const std::string& s){const std::size_t at=s.rfind(' ');std::string w=at==std::string::npos||at==0?std::string():s.substr(at+1);for(char& c:w)c=lower(c);return w;};
    for(const auto* n:names){const std::string w=tail(*n);if(!w.empty())++last[w];}
    for(const auto& l:last){
        const bool word=std::none_of(l.first.begin(),l.first.end(),[](char c){return c>='0'&&c<='9';});
        if(word&&l.second>=3&&l.second*2>=names.size())for(auto* n:names)if(tail(*n)==l.first)n->resize(n->rfind(' '));
    }
}
}  // namespace detail

inline MenuLabels menuLabels(const NamedProfile& chosen,const LabelFile& file,const ActionMap& actions,const std::vector<NamedProfile>& others,std::string_view language){
    MenuLabels out;const Document& doc=*chosen.document;std::vector<std::size_t> done;
    detail::KeyNames own,game,elsewhere;detail::namesOf(chosen,language,own);
    for(const auto& a:actions.digital){
        std::vector<const Binding*> list;for(const auto& b:a.bindings)list.push_back(&b);
        const std::string keys=detail::signature(list);if(keys.empty()||game.count(keys))continue;
        std::string t=detail::anyTitle(doc,a.name,language);
        for(const auto& o:others)if(t.empty())t=detail::anyTitle(*o.document,a.name,language);
        game.emplace(keys,t.empty()?detail::keyName(a.name):t);
    }
    for(const auto& o:others)detail::namesOf(o,language,elsewhere);
    static constexpr const char* sources[]={"","","left stick","right stick"};
    for(const auto& set:chosen.profile->sets())for(const auto* list:{&set.slots,&set.modeShifts})for(const auto& slot:*list){
        const Group& g=chosen.profile->groups()[slot.group];
        if(g.mode!=Mode::radialMenu||(slot.source!=Source::leftJoystick&&slot.source!=Source::rightJoystick)||std::find(done.begin(),done.end(),slot.group)!=done.end())continue;
        done.push_back(slot.group);bool named=true;std::vector<std::pair<int,const Input*>> entries;std::vector<std::string*> automatic;
        for(const auto& i:g.inputs){
            const int n=menuEntry(i);if(!n)continue;
            std::string& text=out.text[&i];entries.emplace_back(n,&i);
            const auto given=file.find({g.id,n});
            if(given!=file.end()&&!(text=detail::tidy(given->second)).empty()){++out.given;continue;}
            const auto presses=detail::pressesOf(i);
            for(const auto& press:presses)for(const Binding* b:press){
                if(text.empty()&&!b->label.empty())text=detail::localized(doc,b->label,language);
                if(text.empty()&&b->command==Command::gameAction){text=detail::actionTitle(doc,b->args[0],b->args[1],language);if(text.empty())text=detail::keyName(b->args[1]);}
            }
            const std::string keys=presses.empty()?std::string():detail::signature(presses.front());
            const auto look=[&](const detail::KeyNames& names){const auto at=names.find(keys);if(text.empty()&&!keys.empty()&&at!=names.end())text=at->second;return !text.empty();};
            if(!text.empty()||look(own))++out.own;
            else if(look(game))++out.actions;
            else if(look(elsewhere))++out.others;
            else{
                ++out.keys;named=false;
                if(!presses.empty())for(const Binding* b:presses.front())if(!b->args.empty()&&(b->route==Route::output))text+=(text.empty()?"":" + ")+detail::keyName(b->args[0]);
                if(text.empty())text=std::to_string(n);
                continue;
            }
            automatic.push_back(&text);
        }
        detail::dropCommonWord(automatic);
        if(named)continue;
        out.missing+="\n; "+detail::tidy(set.name)+", "+sources[static_cast<int>(slot.source)]+"\n["+std::to_string(g.id)+"]\n";
        for(const auto& e:entries)out.missing+=std::to_string(e.first)+" = "+out.text[e.second]+"\n";
    }
    if(!out.missing.empty())out.missing="; Names shown in the radial menus of this profile. Some keys have no known name.\n; Optional: change the right side, then save as menu-labels.ini (UTF-8).\n"+out.missing;
    return out;
}

}  // namespace keyb
