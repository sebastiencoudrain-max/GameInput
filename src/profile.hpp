// Steam Input profile compiler: VDF document -> immutable profile (portable).
//
// It answers one question: which groups does each action set or
// layer really use, and what do they bind? Inactive groups are never
// compiled, "reference" groups are followed (with cycle detection), and
// everything that cannot be resolved is reported, never guessed.
//
// No output, timing or layer composition here: activators, analog modes and
// the layer stack are applied later, at run time, from this data. Digital native
// actions are not diagnosed one by one: they carry Route::nativeAction and are
// counted in Summary. Diagnostics
// carry a code, a line and a group id only: no key, label or title.
#pragma once
#include "vdf.hpp"
#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace keyb {

constexpr std::size_t npos=static_cast<std::size_t>(-1);

enum class Source {switches,buttonDiamond,leftJoystick,rightJoystick,leftTrigger,rightTrigger,dpad,
                   leftTrackpad,rightTrackpad,centerTrackpad,gyro,unknown};
enum class Mode {disabled,dpad,fourButtons,switches,singleButton,trigger,joystickMove,joystickMouse,joystickCamera,
                 absoluteMouse,mouseRegion,mouseJoystick,scrollWheel,scroll2d,flickStick,radialMenu,touchMenu,hotbar,unknown};
enum class Press {full,soft,longPress,doublePress,start,release,chord,unknown};
enum class Command {empty,keyPress,mouseButton,mouseWheel,xinputButton,gameAction,modeShift,
                    addLayer,holdLayer,removeLayer,changePreset,controllerAction,unknown};
// What a binding needs before it can work. It says nothing about what the
// runtime implements today.
enum class Route {none,output,internal,nativeAction,unresolved};

enum class Severity {info,blocking,fatal};
enum class Issue {notAProfile,noPreset,limit,badGroupId,duplicateGroupId,badPreset,duplicatePreset,   // fatal
                  unverifiedVersion,conditionIgnored,modeShiftUnused,                                // info
                  presetWithoutSet,layerParent,badSource,multipleActiveGroups,missingGroup,          // blocking
                  brokenReference,referenceCycle,unknownMode,unknownPress,unknownCommand,
                  modeShiftTarget,layerTarget,presetSelector,undefinedAction,nativeAnalog,
                  steamCommand};

struct Diagnostic {
    Issue issue=Issue::notAProfile;
    Severity severity=Severity::fatal;
    std::size_t line=0;              // 1-based, 0 when the document as a whole is concerned
    std::uint32_t group=0;           // group id, 0 when not relevant
};

inline const char* describe(Issue i) noexcept {
    switch(i){
    case Issue::notAProfile:return "no controller_mappings block";
    case Issue::noPreset:return "no preset";
    case Issue::limit:return "profile larger than the compiler limits";
    case Issue::badGroupId:return "group without a valid id";
    case Issue::duplicateGroupId:return "two groups share an id";
    case Issue::badPreset:return "preset without a valid id or name";
    case Issue::duplicatePreset:return "two presets share an id or a name";
    case Issue::unverifiedVersion:return "file version other than 2 or 3";
    case Issue::conditionIgnored:return "[condition] not evaluated, entry kept";
    case Issue::modeShiftUnused:return "mode shift group never requested by an active binding";
    case Issue::presetWithoutSet:return "preset declared neither in actions nor in action_layers";
    case Issue::layerParent:return "layer without a valid parent action set";
    case Issue::badSource:return "unreadable or unknown group source binding";
    case Issue::multipleActiveGroups:return "several active groups for one source, first kept";
    case Issue::missingGroup:return "active group does not exist";
    case Issue::brokenReference:return "reference group without a valid target";
    case Issue::referenceCycle:return "reference groups form a loop";
    case Issue::unknownMode:return "unknown group mode";
    case Issue::unknownPress:return "unknown activator type";
    case Issue::unknownCommand:return "unknown binding command";
    case Issue::modeShiftTarget:return "mode shift to a group that is not enabled for this source";
    case Issue::layerTarget:return "layer action whose target cannot be identified";
    case Issue::presetSelector:return "action set change whose target cannot be identified";
    case Issue::undefinedAction:return "native action not declared in this file";
    case Issue::nativeAnalog:return "stick, pad or trigger bound to a native analog action";
    case Issue::steamCommand:return "Steam-only controller action";
    }
    return "unknown";
}

struct Setting {std::string key,value;};
struct Binding {
    Command command=Command::unknown;
    Route route=Route::unresolved;
    std::vector<std::string> args;   // after the command (after the verb for controller_action), decoded
    std::string label;               // user text, never logged
    Source shiftSource=Source::unknown;  // modeShift
    std::uint32_t shiftGroup=0;          // modeShift: declared group id, see ActionSet::modeShift
    std::size_t targetSet=npos;          // layer / preset commands, npos when not identified
    std::size_t line=0;
};
struct Activator {Press press=Press::unknown;std::vector<Binding> bindings;std::vector<Setting> settings;std::size_t line=0;};
struct Input {std::string name;std::vector<Activator> activators;};
struct Group {
    std::uint32_t id=0;
    Mode mode=Mode::unknown;
    std::vector<Input> inputs;
    std::vector<Setting> settings;
    std::vector<std::pair<std::string,std::string>> analogActions;  // action set -> native analog action
    std::size_t line=0;
};
struct Slot {
    Source source=Source::unknown;
    std::uint32_t declaredId=0;  // id written in the preset (or in a mode_shift binding)
    std::size_t group=npos;      // index in Profile::groups(), references already followed
};
struct ActionSet {
    std::uint32_t id=0;
    std::string name;
    bool legacy=false,layer=false;
    std::size_t parent=npos;         // layer: index of the parent action set
    std::vector<Slot> slots;         // one active group at most per source
    std::vector<Slot> modeShifts;    // enabled mode shift groups
    const Slot* slot(Source s) const noexcept {
        for(const auto& x:slots)if(x.source==s)return &x;
        return nullptr;
    }
    const Slot* modeShift(Source s,std::uint32_t id_) const noexcept {
        for(const auto& x:modeShifts)if(x.source==s&&x.declaredId==id_)return &x;
        return nullptr;
    }
};
// Bindings of the compiled groups, each group counted once.
struct Summary {
    std::size_t groupsInFile=0,groupsUsed=0,bindings=0,output=0,internal=0,nativeAction=0,unresolved=0,empty=0;
};

inline std::optional<std::int64_t> settingInt(const std::vector<Setting>& settings,std::string_view key) noexcept {
    for(const auto& s:settings)if(detail::sameKey(s.key,key)){
        std::int64_t v=0;const char* e=s.value.data()+s.value.size();
        const auto r=std::from_chars(s.value.data(),e,v);
        if(r.ec!=std::errc{}||r.ptr!=e)return std::nullopt;
        return v;
    }
    return std::nullopt;
}

struct CompileLimits {std::size_t maxSets=64,maxSlots=256,maxGroups=8192,maxBindings=8192;};

namespace detail {class Compiler;}

// Read-only after compile(): share it between threads as shared_ptr<const Profile>.
class Profile {
    std::vector<ActionSet> sets_;std::vector<Group> groups_;Summary summary_;
    friend class detail::Compiler;
    Profile()=default;
public:
    const std::vector<ActionSet>& sets() const noexcept {return sets_;}
    const std::vector<Group>& groups() const noexcept {return groups_;}
    const Summary& summary() const noexcept {return summary_;}
    const Group* active(std::size_t set,Source s) const noexcept {
        if(set>=sets_.size())return nullptr;
        const Slot* x=sets_[set].slot(s);
        return x?&groups_[x->group]:nullptr;
    }
};

namespace detail {
template<class T> struct Name {const char* text;T value;};
template<class T,std::size_t N> T lookup(const Name<T>(&table)[N],std::string_view key,T fallback) noexcept {
    for(const auto& e:table)if(sameKey(e.text,key))return e.value;
    return fallback;
}
inline Source sourceOf(std::string_view s) noexcept {
    static constexpr Name<Source> t[]={{"switch",Source::switches},{"button_diamond",Source::buttonDiamond},
        {"joystick",Source::leftJoystick},{"right_joystick",Source::rightJoystick},{"left_trigger",Source::leftTrigger},
        {"right_trigger",Source::rightTrigger},{"dpad",Source::dpad},{"left_trackpad",Source::leftTrackpad},
        {"right_trackpad",Source::rightTrackpad},{"center_trackpad",Source::centerTrackpad},{"gyro",Source::gyro}};
    return lookup(t,s,Source::unknown);
}
inline Mode modeOf(std::string_view s) noexcept {
    static constexpr Name<Mode> t[]={{"disabled",Mode::disabled},{"dpad",Mode::dpad},{"four_buttons",Mode::fourButtons},
        {"switches",Mode::switches},{"single_button",Mode::singleButton},{"trigger",Mode::trigger},
        {"joystick_move",Mode::joystickMove},{"joystick_mouse",Mode::joystickMouse},{"joystick_camera",Mode::joystickCamera},
        {"absolute_mouse",Mode::absoluteMouse},{"mouse_region",Mode::mouseRegion},{"mouse_joystick",Mode::mouseJoystick},
        {"scrollwheel",Mode::scrollWheel},{"2dscroll",Mode::scroll2d},{"flickstick",Mode::flickStick},
        {"radial_menu",Mode::radialMenu},{"touch_menu",Mode::touchMenu},{"hotbar",Mode::hotbar}};
    return lookup(t,s,Mode::unknown);
}
inline Press pressOf(std::string_view s) noexcept {
    static constexpr Name<Press> t[]={{"Full_Press",Press::full},{"Soft_Press",Press::soft},{"Long_Press",Press::longPress},
        {"Double_Press",Press::doublePress},{"Start_Press",Press::start},{"release",Press::release},{"chord",Press::chord}};
    return lookup(t,s,Press::unknown);
}
inline std::optional<std::uint32_t> number(std::string_view s) noexcept {
    std::uint32_t v=0;const auto r=std::from_chars(s.data(),s.data()+s.size(),v);
    if(s.empty()||r.ec!=std::errc{}||r.ptr!=s.data()+s.size())return std::nullopt;
    return v;
}
inline std::string_view trim(std::string_view s) noexcept {
    const auto blank=[](char c){return c==' '||c=='\t'||c=='\r'||c=='\n';};
    while(!s.empty()&&blank(s.front()))s.remove_prefix(1);
    while(!s.empty()&&blank(s.back()))s.remove_suffix(1);
    return s;
}
inline std::vector<std::string> words(std::string_view s){
    std::vector<std::string> r;
    for(s=trim(s);!s.empty();s=trim(s)){
        const std::size_t e=std::min(s.find_first_of(" \t\r\n"),s.size());
        r.emplace_back(s.substr(0,e));s.remove_prefix(e);
    }
    return r;
}
inline const Node* blockOf(const std::vector<Node>& nodes,std::string_view key) noexcept {
    for(const auto& n:nodes)if(n.block&&sameKey(n.key,key))return &n;
    return nullptr;
}
inline std::string_view textOf(const std::vector<Node>& nodes,std::string_view key) noexcept {
    for(const auto& n:nodes)if(!n.block&&sameKey(n.key,key))return n.value;
    return {};
}

class Compiler {
    const CompileLimits& limits_;std::vector<Diagnostic>& out_;
    Profile p_;bool failed_=false;
    std::map<std::uint32_t,const Node*> nodes_;     // every group of the file
    std::map<std::uint32_t,std::size_t> compiled_;  // content group id -> index
    const Node* actions_=nullptr;const Node* layers_=nullptr;const Node* root_=nullptr;

    void report(Issue i,Severity s,std::size_t line,std::uint32_t group=0){
        out_.push_back({i,s,line,group});if(s==Severity::fatal)failed_=true;
    }
    void block(Issue i,std::size_t line,std::uint32_t group=0){report(i,Severity::blocking,line,group);}

    std::size_t firstCondition(const std::vector<Node>& nodes) const noexcept {
        for(const auto& n:nodes){
            if(!n.condition.empty())return n.line;
            if(const std::size_t l=firstCondition(n.children))return l;
        }
        return 0;
    }
    // Follow "reference" groups to the one holding the content.
    const Node* content(std::uint32_t id,std::uint32_t& contentId,std::size_t line){
        std::vector<std::uint32_t> seen;
        for(;;){
            const auto it=nodes_.find(id);
            if(it==nodes_.end()){block(seen.empty()?Issue::missingGroup:Issue::brokenReference,line,seen.empty()?id:seen.back());return nullptr;}
            const Node* g=it->second;
            if(!sameKey(textOf(g->children,"mode"),"reference")){contentId=id;return g;}
            if(std::find(seen.begin(),seen.end(),id)!=seen.end()){block(Issue::referenceCycle,g->line,id);return nullptr;}
            seen.push_back(id);
            const Node* s=blockOf(g->children,"settings");
            const auto next=s?number(textOf(s->children,"referenced_mode")):std::nullopt;
            if(!next){block(Issue::brokenReference,g->line,id);return nullptr;}
            id=*next;
        }
    }
    static std::vector<Setting> settingsOf(const Node& n){
        std::vector<Setting> r;
        for(const auto& b:n.children)if(b.block&&sameKey(b.key,"settings"))
            for(const auto& s:b.children)if(!s.block)r.push_back({s.key,unescape(s.value)});
        return r;
    }
    bool declared(const std::string& set,const std::string& action) const noexcept {
        for(const Node* root:{actions_,layers_}){
            const Node* s=root?blockOf(root->children,set):nullptr;
            if(!s)continue;
            for(const auto& kind:s->children)if(kind.block&&find(kind.children,action))return true;
        }
        return false;
    }
    Binding binding(const Node& n,std::uint32_t group){
        static constexpr Name<Command> commands[]={{"key_press",Command::keyPress},{"mouse_button",Command::mouseButton},
            {"mouse_wheel",Command::mouseWheel},{"xinput_button",Command::xinputButton},{"game_action",Command::gameAction},
            {"mode_shift",Command::modeShift},{"controller_action",Command::controllerAction}};
        static constexpr Name<Command> verbs[]={{"add_layer",Command::addLayer},{"hold_layer",Command::holdLayer},
            {"remove_layer",Command::removeLayer},{"change_preset",Command::changePreset}};
        Binding b;b.line=n.line;
        const std::string text=unescape(n.value);
        const std::string_view v=text;const std::size_t c1=v.find(',');
        if(c1!=std::string_view::npos){
            const std::string_view rest=v.substr(c1+1);
            b.label=std::string(trim(rest.substr(0,rest.find(','))));
        }
        b.args=words(v.substr(0,c1));
        if(b.args.empty()){b.command=Command::empty;b.route=Route::none;return b;}
        b.command=lookup(commands,b.args[0],Command::unknown);
        if(b.command==Command::unknown){block(Issue::unknownCommand,n.line,group);return b;}   // args keep the verb
        b.args.erase(b.args.begin());
        const auto malformed=[&]{block(Issue::unknownCommand,n.line,group);b.command=Command::unknown;b.route=Route::unresolved;return b;};
        switch(b.command){
        case Command::keyPress:case Command::mouseButton:case Command::mouseWheel:case Command::xinputButton:
            if(b.args.size()!=1)return malformed();
            b.route=Route::output;break;
        case Command::gameAction:
            if(b.args.size()!=2)return malformed();
            b.route=Route::nativeAction;
            if(!declared(b.args[0],b.args[1]))block(Issue::undefinedAction,n.line,group);
            break;
        case Command::modeShift:{
            const auto id=b.args.size()==2?number(b.args[1]):std::nullopt;
            if(!id)return malformed();
            b.shiftSource=sourceOf(b.args[0]);b.shiftGroup=*id;b.route=Route::internal;break;}
        case Command::controllerAction:{
            if(b.args.empty())return malformed();
            const Command verb=lookup(verbs,b.args[0],Command::controllerAction);
            if(sameKey(b.args[0],"empty_binding")||sameKey(b.args[0],"empty_sub_command")){   // unbinds an input in a layer
                b.command=Command::empty;b.route=Route::none;b.args.clear();return b;
            }
            if(verb==Command::controllerAction){block(Issue::steamCommand,n.line,group);break;}   // camera_reset, system_key_1...: kept, unresolved
            b.command=verb;b.args.erase(b.args.begin());
            target(b,group);break;}
        default:break;
        }
        return b;
    }
    // The number is taken as "preset id + 1". That is what the known files
    // show, but it is not documented: when the id and the position in the file
    // would give different presets, or none, the target stays unidentified.
    void target(Binding& b,std::uint32_t group){
        const bool layer=b.command!=Command::changePreset;
        const auto n=b.args.empty()?std::nullopt:number(b.args[0]);
        if(n&&*n>0){
            const std::size_t at=*n-1;
            if(at<p_.sets_.size()&&p_.sets_[at].id==at&&p_.sets_[at].layer==layer)b.targetSet=at;
        }
        if(b.targetSet==npos)block(layer?Issue::layerTarget:Issue::presetSelector,b.line,group);
        else b.route=Route::internal;
    }
    std::size_t compileGroup(std::uint32_t declaredId,std::size_t line){
        std::uint32_t id=0;const Node* n=content(declaredId,id,line);
        if(!n)return npos;
        const auto known=compiled_.find(id);
        if(known!=compiled_.end())return known->second;
        Group g;g.id=id;g.line=n->line;g.mode=modeOf(textOf(n->children,"mode"));g.settings=settingsOf(*n);
        if(g.mode==Mode::unknown)block(Issue::unknownMode,n->line,id);
        for(const auto& c:n->children){
            if(!c.block)continue;
            if(sameKey(c.key,"gameactions")){
                for(const auto& a:c.children)if(!a.block){g.analogActions.emplace_back(a.key,unescape(a.value));block(Issue::nativeAnalog,a.line,id);}
            }else if(sameKey(c.key,"inputs")){
                for(const auto& i:c.children){
                    if(!i.block)continue;
                    Input input;input.name=i.key;
                    for(const auto& list:i.children){
                        if(!list.block||!sameKey(list.key,"activators"))continue;   // disabled_activators: ignored
                        for(const auto& a:list.children){
                            if(!a.block)continue;
                            Activator act;act.press=pressOf(a.key);act.line=a.line;act.settings=settingsOf(a);
                            if(act.press==Press::unknown)block(Issue::unknownPress,a.line,id);
                            for(const auto& bl:a.children)if(bl.block&&sameKey(bl.key,"bindings"))
                                for(const auto& b:bl.children)if(!b.block&&sameKey(b.key,"binding")){
                                    if(p_.summary_.bindings>=limits_.maxBindings){report(Issue::limit,Severity::fatal,b.line);return npos;}
                                    ++p_.summary_.bindings;
                                    act.bindings.push_back(binding(b,id));
                                    count(act.bindings.back().route);
                                }
                            input.activators.push_back(std::move(act));
                        }
                    }
                    g.inputs.push_back(std::move(input));
                }
            }
        }
        if(const Node* direct=blockOf(n->children,"bindings"))if(!simple(*direct,g))return npos;
        const std::size_t index=p_.groups_.size();
        p_.groups_.push_back(std::move(g));compiled_.emplace(id,index);return index;
    }
    // Version 2: "input" "command" pairs, each one a normal press.
    bool simple(const Node& list,Group& g){
        for(const auto& b:list.children){
            if(b.block)continue;
            if(p_.summary_.bindings>=limits_.maxBindings){report(Issue::limit,Severity::fatal,b.line);return false;}
            ++p_.summary_.bindings;
            Activator a;a.press=Press::full;a.line=b.line;a.bindings.push_back(binding(b,g.id));count(a.bindings.back().route);
            Input i;i.name=b.key;i.activators.push_back(std::move(a));g.inputs.push_back(std::move(i));
        }
        return true;
    }
    // Version 2 keeps the buttons of the "switch" source beside the groups.
    bool readSwitches(std::size_t index,const Node& preset){
        const Node* n=blockOf(preset.children,"switch_bindings");
        const Node* list=n?blockOf(n->children,"bindings"):nullptr;
        if(!list||p_.sets_[index].slot(Source::switches))return true;
        Group g;g.mode=Mode::switches;g.line=n->line;
        if(!simple(*list,g))return false;
        p_.sets_[index].slots.push_back({Source::switches,0,p_.groups_.size()});p_.groups_.push_back(std::move(g));
        return true;
    }
    void count(Route r) noexcept {
        Summary& s=p_.summary_;
        switch(r){
        case Route::none:++s.empty;break;
        case Route::output:++s.output;break;
        case Route::internal:++s.internal;break;
        case Route::nativeAction:++s.nativeAction;break;
        case Route::unresolved:++s.unresolved;break;
        }
    }
    bool readGroups(const Node& root){
        for(const auto& n:root.children){
            if(!n.block||!sameKey(n.key,"group"))continue;
            const auto id=number(textOf(n.children,"id"));
            if(!id){report(Issue::badGroupId,Severity::fatal,n.line);return false;}
            if(!nodes_.emplace(*id,&n).second){report(Issue::duplicateGroupId,Severity::fatal,n.line,*id);return false;}
            if(nodes_.size()>limits_.maxGroups){report(Issue::limit,Severity::fatal,n.line);return false;}
        }
        p_.summary_.groupsInFile=nodes_.size();return true;
    }
    bool readSets(const std::vector<const Node*>& presets){
        std::vector<std::string_view> parents;
        for(const Node* n:presets){
            const bool implicit=n==root_;               // version 2 without preset: the file is the only set
            const auto id=implicit?std::optional<std::uint32_t>(0):number(textOf(n->children,"id"));
            const std::string_view name=implicit?std::string_view("Default"):textOf(n->children,"name");
            if(!n->block||!id||name.empty()){report(Issue::badPreset,Severity::fatal,n->line);return false;}
            for(const auto& s:p_.sets_)if(s.id==*id||sameKey(s.name,name)){report(Issue::duplicatePreset,Severity::fatal,n->line);return false;}
            if(p_.sets_.size()>=limits_.maxSets){report(Issue::limit,Severity::fatal,n->line);return false;}
            ActionSet s;s.id=*id;s.name=std::string(name);
            const Node* def=layers_?blockOf(layers_->children,name):nullptr;
            s.layer=def!=nullptr;
            if(!def&&actions_)def=blockOf(actions_->children,name);
            if(!def){s.legacy=true;report(Issue::presetWithoutSet,actions_||layers_?Severity::blocking:Severity::info,n->line);}   // older files declare no set
            else s.legacy=textOf(def->children,"legacy_set")=="1";
            parents.push_back(s.layer?textOf(def->children,"parent_set_name"):std::string_view{});
            p_.sets_.push_back(std::move(s));
        }
        for(std::size_t i=0;i<p_.sets_.size();++i){
            if(!p_.sets_[i].layer)continue;
            for(std::size_t k=0;k<p_.sets_.size();++k)
                if(!p_.sets_[k].layer&&!parents[i].empty()&&sameKey(p_.sets_[k].name,parents[i]))p_.sets_[i].parent=k;
            if(p_.sets_[i].parent==npos)block(Issue::layerParent,presets[i]->line);
        }
        return true;
    }
    bool readSlots(std::size_t index,const Node& preset){
        const Node* list=blockOf(preset.children,"group_source_bindings");
        if(!list)return true;                      // an empty layer or set is valid
        if(list->children.size()>limits_.maxSlots){report(Issue::limit,Severity::fatal,list->line);return false;}
        for(const auto& n:list->children){
            const auto id=number(n.key);
            const auto w=n.block?std::vector<std::string>{}:words(n.value);
            const bool on=w.size()>=2&&sameKey(w[1],"active"),off=w.size()>=2&&sameKey(w[1],"inactive");
            const bool shift=w.size()==3&&sameKey(w[2],"modeshift");
            if(off&&id&&(w.size()==2||shift))continue;     // disabled: nothing below it is looked at
            const Source source=w.empty()?Source::unknown:sourceOf(w[0]);
            if(!id||!on||source==Source::unknown||(w.size()!=2&&!shift)){block(Issue::badSource,n.line,id.value_or(0));continue;}
            if(!shift&&p_.sets_[index].slot(source)){block(Issue::multipleActiveGroups,n.line,*id);continue;}
            const std::size_t g=compileGroup(*id,n.line);
            if(failed_)return false;
            if(g==npos)continue;
            auto& to=shift?p_.sets_[index].modeShifts:p_.sets_[index].slots;
            to.push_back({source,*id,g});
        }
        return true;
    }
    // Every mode_shift reachable from a set must name a group enabled for the
    // same source in that set or, for a layer, in its parent.
    void linkModeShifts(std::size_t index,std::size_t line){
        const ActionSet& s=p_.sets_[index];
        const ActionSet* parent=s.parent==npos?nullptr:&p_.sets_[s.parent];
        std::vector<const Slot*> requested;std::vector<std::size_t> visited;
        const auto scan=[&](const Slot& slot){
            if(std::find(visited.begin(),visited.end(),slot.group)!=visited.end())return;
            visited.push_back(slot.group);
            const Group& g=p_.groups_[slot.group];
            for(const auto& i:g.inputs)for(const auto& a:i.activators)for(const auto& b:a.bindings){
                if(b.command!=Command::modeShift)continue;
                const Slot* t=s.modeShift(b.shiftSource,b.shiftGroup);
                if(t)requested.push_back(t);
                else if(!parent||!parent->modeShift(b.shiftSource,b.shiftGroup))block(Issue::modeShiftTarget,b.line,g.id);
            }
        };
        for(const auto& x:s.slots)scan(x);
        for(const auto& x:s.modeShifts)scan(x);
        for(const auto& x:s.modeShifts)
            if(std::find(requested.begin(),requested.end(),&x)==requested.end())report(Issue::modeShiftUnused,Severity::info,line,x.declaredId);
    }
public:
    Compiler(const CompileLimits& l,std::vector<Diagnostic>& out):limits_(l),out_(out){}
    std::shared_ptr<const Profile> run(const Document& doc){
        const Node* root=blockOf(doc.roots,"controller_mappings");
        if(!root){report(Issue::notAProfile,Severity::fatal,0);return nullptr;}
        const std::string_view version=textOf(root->children,"version");
        if(version!="3"&&version!="2")report(Issue::unverifiedVersion,Severity::info,root->line);
        if(const std::size_t l=firstCondition(doc.roots))report(Issue::conditionIgnored,Severity::info,l);
        actions_=blockOf(root->children,"actions");layers_=blockOf(root->children,"action_layers");
        root_=root;auto presets=findAll(root->children,"preset");
        if(presets.empty()&&blockOf(root->children,"group_source_bindings"))presets.push_back(root);
        if(presets.empty()){report(Issue::noPreset,Severity::fatal,root->line);return nullptr;}
        if(!readGroups(*root)||!readSets(presets))return nullptr;
        for(std::size_t i=0;i<presets.size();++i)if(!readSlots(i,*presets[i])||!readSwitches(i,*presets[i]))return nullptr;
        for(std::size_t i=0;i<presets.size();++i)linkModeShifts(i,presets[i]->line);
        p_.summary_.groupsUsed=p_.groups_.size();
        return std::shared_ptr<const Profile>(new Profile(std::move(p_)));
    }
};
}  // namespace detail

// Null when the file is not usable at all (a fatal diagnostic says why).
// Otherwise the profile is usable for what it resolves; the caller must show
// blocking diagnostics instead of silently dropping an active binding.
inline std::shared_ptr<const Profile> compile(const Document& doc,std::vector<Diagnostic>& diagnostics,
                                              const CompileLimits& limits=CompileLimits{}){
    diagnostics.clear();
    return detail::Compiler(limits,diagnostics).run(doc);
}

}  // namespace keyb
