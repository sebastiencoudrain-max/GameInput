// GameInput unified 1.9 (planned): Steam Input profile compiler (portable part).
// Fixtures are synthetic: no real user profile is stored in this repository.
#include "../../unified/vdf_profile.hpp"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"vdf profile FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(false)

using namespace unified::vdf;
namespace {
using Diags=std::vector<Diagnostic>;
std::shared_ptr<const Profile> build(const std::string& body,Diags& d,const CompileLimits& l=CompileLimits{}){
    Document doc;ParseError e;
    CHECK(parse("controller_mappings { version 3 "+body+" }",doc,e));
    return compile(doc,d,l);
}
unsigned count(const Diags& d,Issue i){unsigned n=0;for(const auto& x:d)n+=x.issue==i;return n;}
unsigned blocking(const Diags& d){unsigned n=0;for(const auto& x:d)n+=x.severity==Severity::blocking;return n;}
void fatal(const std::string& body,Issue i,const CompileLimits& l=CompileLimits{}){
    Diags d;CHECK(!build(body,d,l));CHECK(count(d,i)==1&&d.back().severity==Severity::fatal);
}
std::string press(const std::string& value,const std::string& kind="Full_Press"){
    return kind+" { bindings { binding \""+value+"\" } }";
}
std::string group(int id,const std::string& mode,const std::string& input="",const std::string& activators="",const std::string& extra=""){
    return "group { id "+std::to_string(id)+" mode "+mode+" "+(input.empty()?"":"inputs { "+input+" { activators { "+activators+" } } } ")+extra+" } ";
}
std::string preset(int id,const std::string& name,const std::string& list){
    return "preset { id "+std::to_string(id)+" name "+name+" group_source_bindings { "+list+" } } ";
}
const std::string set="actions { Main { legacy_set 1 } } ";
const Binding& first(const Profile& p,std::size_t s,Source src){return p.active(s,src)->inputs.at(0).activators.at(0).bindings.at(0);}

void checkIndices(const Profile& p){
    std::size_t total=0;
    for(const auto& s:p.sets()){
        CHECK(s.parent==npos||(s.layer&&s.parent<p.sets().size()&&!p.sets()[s.parent].layer));
        for(const auto* list:{&s.slots,&s.modeShifts})for(const auto& x:*list)CHECK(x.group<p.groups().size()&&x.source!=Source::unknown);
        for(const auto& x:s.slots)CHECK(s.slot(x.source)==&x);
    }
    for(const auto& g:p.groups())for(const auto& i:g.inputs)for(const auto& a:i.activators)for(const auto& b:a.bindings){
        ++total;
        CHECK(b.targetSet==npos||b.targetSet<p.sets().size());
        CHECK((b.command==Command::unknown)==(b.route==Route::unresolved&&b.command!=Command::controllerAction&&b.targetSet==npos&&
            b.command!=Command::addLayer&&b.command!=Command::holdLayer&&b.command!=Command::removeLayer&&b.command!=Command::changePreset));
    }
    const Summary& s=p.summary();
    CHECK(total==s.bindings&&s.bindings==s.output+s.internal+s.nativeAction+s.unresolved+s.empty);
    CHECK(s.groupsUsed==p.groups().size()&&s.groupsUsed<=s.groupsInFile);
}
}

int main(){
    {   // Only active groups are compiled; labels and icons are not arguments.
        Diags d;
        const auto p=build(set+group(1,"four_buttons","button_a",press("key_press W, Move up, icon.png, "))
            +group(2,"dpad","dpad_north",press("nonsense X"))+group(3,"switches","left_bumper",press("mouse_wheel SCROLL_UP"))
            +preset(0,"Main","1 \"button_diamond active\" 2 \"dpad inactive\" 3 \"switch active\""),d);
        CHECK(p&&d.empty());checkIndices(*p);
        CHECK(p->summary().groupsInFile==3&&p->summary().groupsUsed==2&&p->summary().output==2);
        CHECK(p->active(0,Source::dpad)==nullptr&&p->active(9,Source::dpad)==nullptr);
        CHECK(p->active(0,Source::buttonDiamond)->mode==Mode::fourButtons);
        const Binding& b=first(*p,0,Source::buttonDiamond);
        CHECK(b.command==Command::keyPress&&b.route==Route::output&&b.args==std::vector<std::string>{"W"}&&b.label=="Move up");
        CHECK(first(*p,0,Source::switches).label.empty());
        CHECK(p->sets()[0].legacy&&!p->sets()[0].layer);
    }
    {   // Activator types, several activators of one type, combinations, settings.
        Diags d;
        const auto p=build(set+group(1,"dpad","dpad_north",
            "Full_Press { bindings { binding \"key_press LEFT_SHIFT, , \" binding \"key_press F4, , \" } settings { hold_repeats 1 repeat_rate 99 } } "
            +press("key_press A","long_press")+" "+press("key_press B","Double_Press")+" "+press("key_press C","release")+" "
            +press("key_press D","Soft_Press")+" "+press("key_press E","Full_Press")+" Start_Press { bindings { } }",
            "settings { requires_click 0 edge_binding_radius 24995 odd 12x }")+preset(0,"Main","1 \"dpad active\""),d);
        CHECK(p&&d.empty());checkIndices(*p);
        const Group& g=*p->active(0,Source::dpad);const auto& a=g.inputs[0].activators;
        CHECK(a.size()==7&&a[0].press==Press::full&&a[1].press==Press::longPress&&a[2].press==Press::doublePress&&a[3].press==Press::release&&
              a[4].press==Press::soft&&a[5].press==Press::full&&a[6].press==Press::start&&a[6].bindings.empty());
        CHECK(a[0].bindings.size()==2&&a[0].bindings[1].args[0]=="F4");
        CHECK(settingInt(a[0].settings,"Repeat_Rate")==99&&!settingInt(a[0].settings,"none"));
        CHECK(settingInt(g.settings,"edge_binding_radius")==24995&&!settingInt(g.settings,"odd"));
    }
    {   // disabled_activators never reach the profile.
        Diags d;
        const auto p=build(set+"group { id 1 mode trigger inputs { click { activators { } disabled_activators { "+press("key_press A")+" } } } } "
            +preset(0,"Main","1 \"left_trigger active\""),d);
        CHECK(p&&d.empty()&&p->summary().bindings==0&&p->active(0,Source::leftTrigger)->inputs[0].activators.empty());
    }
    {   // References: chain through inactive groups, shared content compiled once.
        Diags d;
        const std::string ref="settings { referenced_mode ";
        const auto p=build(set+group(1,"reference","","",ref+"2 }")+group(2,"reference","","",ref+"3 }")
            +group(3,"radial_menu","touch_menu_button_1",press("key_press 1"))+group(4,"reference","","",ref+"3 }")
            +preset(0,"Main","1 \"joystick active\" 4 \"right_joystick active\" 3 \"dpad inactive\""),d);
        CHECK(p&&d.empty());checkIndices(*p);
        CHECK(p->groups().size()==1&&p->active(0,Source::leftJoystick)==p->active(0,Source::rightJoystick));
        CHECK(p->sets()[0].slots[0].declaredId==1&&p->groups()[0].id==3&&p->summary().bindings==1);
    }
    {   // Broken references: loop, missing target, no setting, missing group.
        Diags d;
        const std::string ref="settings { referenced_mode ";
        const auto p=build(set+group(1,"reference","","",ref+"2 }")+group(2,"reference","","",ref+"1 }")
            +group(3,"reference","","",ref+"99 }")+group(4,"reference")
            +preset(0,"Main","1 \"joystick active\" 3 \"dpad active\" 4 \"gyro active\" 77 \"switch active\""),d);
        CHECK(p&&p->sets()[0].slots.empty());checkIndices(*p);
        CHECK(count(d,Issue::referenceCycle)==1&&count(d,Issue::brokenReference)==2&&count(d,Issue::missingGroup)==1&&blocking(d)==4);
    }
    {   // Mode shifts: enabled group linked, disabled one refused, unused one reported.
        Diags d;
        const auto p=build(set+group(1,"switches","left_bumper",press("mode_shift joystick 2")+" "+press("mode_shift joystick 3")+" "+press("mode_shift dpad 2"))
            +group(2,"radial_menu","touch_menu_button_1",press("key_press 1"))+group(3,"dpad")+group(4,"dpad")
            +preset(0,"Main","1 \"switch active\" 2 \"joystick active modeshift\" 3 \"joystick inactive modeshift\" 4 \"gyro active modeshift\""),d);
        CHECK(p);checkIndices(*p);
        CHECK(p->active(0,Source::leftJoystick)==nullptr);          // a mode shift is not the base group
        const Binding& b=first(*p,0,Source::switches);
        CHECK(b.command==Command::modeShift&&b.route==Route::internal&&b.shiftSource==Source::leftJoystick&&b.shiftGroup==2);
        CHECK(p->sets()[0].modeShift(b.shiftSource,b.shiftGroup)->group<p->groups().size());
        CHECK(count(d,Issue::modeShiftTarget)==2&&count(d,Issue::modeShiftUnused)==1&&d.size()==3);
    }
    {   // Layers: parent, target number = preset id + 1, mode shift inherited from the parent.
        Diags d;
        const std::string layers="action_layers { L1 { legacy_set 1 set_layer 1 parent_set_name Main } L2 { parent_set_name nowhere } } ";
        const auto p=build(set+layers+group(1,"switches","left_bumper",press("controller_action hold_layer 2 0 0, , ")+" "+press("controller_action add_layer 3 1 1")
                +" "+press("controller_action remove_layer 1 1 1")+" "+press("controller_action hold_layer 9 0 0")+" "+press("controller_action hold_layer"))
            +group(2,"dpad","dpad_north",press("mode_shift joystick 3"))+group(3,"dpad","dpad_north",press("mode_shift joystick 3"))
            +preset(0,"Main","1 \"switch active\" 3 \"joystick active modeshift\"")+preset(1,"L1","2 \"dpad active\"")+"preset { id 2 name L2 } ",d);
        CHECK(p);checkIndices(*p);
        CHECK(p->sets()[1].layer&&p->sets()[1].parent==0&&p->sets()[2].layer&&p->sets()[2].parent==npos&&p->sets()[2].slots.empty());
        const auto& a=p->active(0,Source::switches)->inputs[0].activators;
        CHECK(a[0].bindings[0].command==Command::holdLayer&&a[0].bindings[0].targetSet==1&&a[0].bindings[0].args.size()==3);
        CHECK(a[1].bindings[0].command==Command::addLayer&&a[1].bindings[0].targetSet==2);
        CHECK(a[2].bindings[0].targetSet==npos);                    // 1 is an action set, not a layer
        CHECK(count(d,Issue::layerTarget)==3&&count(d,Issue::layerParent)==1&&count(d,Issue::modeShiftTarget)==0&&blocking(d)==4);
    }
    {   // Action set change: identified only when id and position agree.
        Diags d;
        const std::string sets="actions { Main { } Other { } Third { } } ";
        const auto p=build(sets+group(1,"switches","left_bumper",press("controller_action CHANGE_PRESET 2 1 1")+" "+press("controller_action CHANGE_PRESET 32766 1 1")
                +" "+press("controller_action CHANGE_PRESET 3 1 1")+" "+press("controller_action CHANGE_PRESET 0 1 1")+" "+press("controller_action CHANGE_PRESET 4294967296 1 1"))
            +preset(0,"Main","1 \"switch active\"")+preset(1,"Other","")+preset(5,"Third",""),d);
        CHECK(p);checkIndices(*p);
        const auto& a=p->active(0,Source::switches)->inputs[0].activators;
        CHECK(a[0].bindings[0].targetSet==1&&a[0].bindings[0].route==Route::internal);
        for(unsigned i=1;i<5;++i)CHECK(a[i].bindings[0].targetSet==npos&&a[i].bindings[0].route==Route::unresolved);
        CHECK(count(d,Issue::presetSelector)==4&&blocking(d)==4);
    }
    {   // Native actions: declared, undeclared, analog; Steam-only commands.
        Diags d;
        const auto p=build("actions { Main { legacy_set 0 Button { jump \"#Jump\" } StickPadGyro { Camera { input_mode joystick_move } } } } "
            +group(1,"four_buttons","button_a",press("game_action Main jump, , ")+" "+press("game_action Main fly")+" "+press("controller_action camera_reset 180 66 90, , "))
            +group(2,"joystick_move","","","gameactions { Main Camera }")+preset(0,"Main","1 \"button_diamond active\" 2 \"joystick active\""),d);
        CHECK(p&&!p->sets()[0].legacy);checkIndices(*p);
        CHECK(p->summary().nativeAction==2&&p->summary().unresolved==1);
        CHECK(p->active(0,Source::leftJoystick)->analogActions[0].second=="Camera");
        CHECK(count(d,Issue::undefinedAction)==1&&count(d,Issue::nativeAnalog)==1&&count(d,Issue::steamCommand)==1&&blocking(d)==3);
    }
    {   // Unknown or malformed active content is reported, never dropped silently.
        Diags d;
        const auto p=build(set+group(1,"brand_new_mode","x",press("teleport A")+" "+press("key_press")+" "+press("key_press A B")+" "+press("mode_shift joystick x")+" "+press("")
                +" "+press("key_press A","Triple_Press"))
            +preset(0,"Main","1 \"dpad active\" 1 \"dpad active\" 1 \"left_paddle active\" 1 \"switch\" 1 \"switch maybe\" x \"switch active\" 1 \"switch active other\"")
            +preset(1,"Ghost",""),d);
        CHECK(p);checkIndices(*p);
        CHECK(count(d,Issue::unknownMode)==1&&count(d,Issue::unknownCommand)==4&&count(d,Issue::unknownPress)==1&&p->summary().empty==1);
        CHECK(count(d,Issue::multipleActiveGroups)==1&&count(d,Issue::badSource)==5&&count(d,Issue::presetWithoutSet)==1);
        CHECK(p->active(0,Source::dpad)->inputs[0].activators[0].bindings[0].args[0]=="teleport");
    }
    {   // Informative diagnostics keep the profile usable.
        Document doc;ParseError e;Diags d;
        CHECK(parse("controller_mappings { version 2 "+set+group(1,"dpad","dpad_north",press("key_press A"))+"preset { id 0 name Main group_source_bindings { 1 \"dpad active\" [$WIN32] } } }",doc,e));
        const auto p=compile(doc,d);
        CHECK(p&&p->summary().output==1&&count(d,Issue::unverifiedVersion)==1&&count(d,Issue::conditionIgnored)==1&&blocking(d)==0);
    }
    {   // Fatal cases and limits.
        Diags d;Document doc;ParseError e;
        CHECK(!compile(doc,d)&&d.size()==1&&d[0].issue==Issue::notAProfile);
        CHECK(parse("controller_mappings value",doc,e)&&!compile(doc,d)&&d[0].issue==Issue::notAProfile);
        fatal(set,Issue::noPreset);
        fatal("group { mode dpad } "+preset(0,"Main",""),Issue::badGroupId);
        fatal(group(1,"dpad")+group(1,"dpad")+preset(0,"Main",""),Issue::duplicateGroupId);
        fatal("preset { id 0 } ",Issue::badPreset);fatal("preset { id -1 name A } ",Issue::badPreset);fatal("preset value",Issue::badPreset);
        fatal(set+preset(0,"Main","")+preset(0,"B",""),Issue::duplicatePreset);
        fatal(set+preset(0,"Main","")+preset(1,"main",""),Issue::duplicatePreset);
        const std::string two=set+group(1,"dpad","dpad_north",press("key_press A")+" "+press("key_press B"))+group(2,"dpad")
            +preset(0,"Main","1 \"dpad active\" 2 \"switch active\"")+preset(1,"B","");
        CompileLimits l;CHECK(build(two,d,l));
        l.maxBindings=1;fatal(two,Issue::limit,l);
        l=CompileLimits{};l.maxGroups=1;fatal(two,Issue::limit,l);
        l=CompileLimits{};l.maxSets=1;fatal(two,Issue::limit,l);
        l=CompileLimits{};l.maxSlots=1;fatal(two,Issue::limit,l);
        for(int i=0;i<=static_cast<int>(Issue::steamCommand);++i)CHECK(std::string(describe(static_cast<Issue>(i)))!="unknown");
    }
    {   // Deterministic mutation run: never crash, indices always valid.
        const std::string base="controller_mappings { version 3 actions { Main { Button { jump x } } B { } } action_layers { L { parent_set_name Main } } "
            +group(1,"switches","left_bumper",press("mode_shift joystick 2")+" "+press("controller_action hold_layer 3 0 0"))
            +group(2,"reference","","","settings { referenced_mode 3 }")+group(3,"radial_menu","touch_menu_button_1",press("key_press 1"))
            +group(4,"four_buttons","button_a",press("game_action Main jump")+" "+press("controller_action CHANGE_PRESET 2 1 1"))
            +preset(0,"Main","1 \"switch active\" 2 \"joystick active modeshift\" 4 \"button_diamond active\"")+preset(1,"B","4 \"dpad active\"")+preset(2,"L","3 \"dpad active\"")+" }";
        {Document doc;ParseError e;Diags d;CHECK(parse(base,doc,e));const auto p=compile(doc,d);CHECK(p&&d.empty());checkIndices(*p);}
        std::uint64_t x=0x9E3779B97F4A7C15ull;
        const auto next=[&]{x^=x<<13;x^=x>>7;x^=x<<17;return x;};
        const char alphabet[]="\"{} 01234\\,a_";
        unsigned built=0,refused=0,reported=0;
        for(unsigned i=0;i<20000;++i){
            std::string t=base;
            const unsigned edits=1+static_cast<unsigned>(next()%3);
            for(unsigned k=0;k<edits;++k){
                const std::size_t at=static_cast<std::size_t>(next()%t.size());
                if(next()%2)t[at]=alphabet[next()%(sizeof(alphabet)-1)];else t.erase(at,1+static_cast<std::size_t>(next()%4));
            }
            Document doc;ParseError e;
            if(!parse(t,doc,e))continue;
            Diags d;const auto p=compile(doc,d);
            if(p){++built;reported+=!d.empty();checkIndices(*p);for(const auto& g:d)CHECK(g.severity!=Severity::fatal);}
            else{++refused;CHECK(!d.empty()&&d.back().severity==Severity::fatal);}
        }
        CHECK(built>1000&&refused>10&&reported>1000);
    }
    std::puts("vdf profile tests OK");
}
