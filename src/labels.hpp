// Names shown in the radial menus (portable, UTF-8).
//
// For each entry, in this order: the name given by the user in
// menu-labels.ini, the label written in the profile, the title of the native
// action, the key itself. The file has one section per menu, named after the
// group number, and one line per entry:
//
//   [19]
//   1 = Base
//   2 = Oxygen
#pragma once
#include "actions.hpp"
#include "keys.hpp"
#include "profile.hpp"
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace keyb {

using LabelFile=std::map<std::pair<std::uint32_t,int>,std::string>;     // group, entry
struct MenuLabels {
    std::map<const Input*,std::string> text;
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
}  // namespace detail

inline MenuLabels menuLabels(const Document& doc,const Profile& profile,const LabelFile& file,std::string_view language){
    MenuLabels out;std::vector<std::size_t> done;
    static constexpr const char* sources[]={"","","left stick","right stick"};
    for(const auto& set:profile.sets())for(const auto* list:{&set.slots,&set.modeShifts})for(const auto& slot:*list){
        const Group& g=profile.groups()[slot.group];
        if(g.mode!=Mode::radialMenu||(slot.source!=Source::leftJoystick&&slot.source!=Source::rightJoystick)||std::find(done.begin(),done.end(),slot.group)!=done.end())continue;
        done.push_back(slot.group);std::string lines;bool named=true;
        for(const auto& i:g.inputs){
            const int n=menuEntry(i);if(!n)continue;
            std::string text,keys;
            const auto given=file.find({g.id,n});
            if(given!=file.end())text=detail::tidy(given->second);
            for(const auto& a:i.activators)for(const auto& b:a.bindings){
                if(text.empty()&&!b.label.empty())text=detail::localized(doc,b.label,language);
                if(text.empty()&&b.command==Command::gameAction){text=detail::actionTitle(doc,b.args[0],b.args[1],language);if(text.empty())text=detail::keyName(b.args[1]);}
                if(a.press==i.activators.front().press&&(b.command==Command::keyPress||b.command==Command::mouseButton||b.command==Command::mouseWheel||b.command==Command::xinputButton))
                    keys+=(keys.empty()?"":" + ")+detail::keyName(b.args[0]);
            }
            named=named&&!text.empty();
            if(text.empty())text=keys.empty()?std::to_string(n):keys;
            lines+=std::to_string(n)+" = "+text+"\n";out.text[&i]=std::move(text);
        }
        if(!named)out.missing+="\n; "+detail::tidy(set.name)+", "+sources[static_cast<int>(slot.source)]+"\n["+std::to_string(g.id)+"]\n"+lines;
    }
    if(!out.missing.empty())out.missing="; Names shown in the radial menus of this profile.\n; Change the right side, then save as menu-labels.ini (UTF-8).\n"+out.missing;
    return out;
}

}  // namespace keyb
