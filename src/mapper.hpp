// Steam Input profile runtime: compiled profile + pad state -> keyboard and
// mouse events (portable part, no Windows dependency).
//
// The host calls tick() at a steady pace from one thread and implements
// Output. Every key or button is reference counted: two bindings holding the
// same key send one press and one release, and releaseAll() always leaves
// nothing held. Active content this runtime cannot perform is listed by
// unsupported(); it is never replaced by something else.
//
// Supported: every activator but chords; four_buttons, dpad, switches, trigger
// (click), joystick_mouse, joystick_move bound to a native action,
// radial_menu; key, mouse button, wheel, mode_shift, action layers, action set
// change, cycled bindings; native game actions that have an equivalent in an
// ActionMap; and, when the host can present a virtual pad, xinput_button,
// sticks and triggers. Not yet: trackpad and gyro sources.
//
// Layers: the last one applied wins, input by input when its group carries
// "layer" "1" and has the same mode, as a whole otherwise. An input already
// held keeps the binding it started with until it is released.
#pragma once
#include "actions.hpp"
#include "keys.hpp"
#include "labels.hpp"
#include "profile.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace keyb {

// Sticks -1..1 with y up, triggers 0..1.
struct PadState {
    bool a=false,b=false,x=false,y=false,start=false,back=false,lb=false,rb=false,ls=false,rs=false;
    bool up=false,down=false,left=false,right=false;
    double lt=0,rt=0,lx=0,ly=0,rx=0,ry=0;
};

enum class PadButton {a,b,x,y,start,select,shoulderLeft,shoulderRight,stickLeft,stickRight,up,down,left,right,triggerLeft,triggerRight};
constexpr std::size_t padButtonCount=16;
inline std::optional<PadButton> padButtonOf(std::string_view n) noexcept {
    static constexpr detail::Name<int> t[]={{"A",1},{"B",2},{"X",3},{"Y",4},{"START",5},{"SELECT",6},{"SHOULDER_LEFT",7},{"SHOULDER_RIGHT",8},
        {"JOYSTICK_LEFT",9},{"JOYSTICK_RIGHT",10},{"DPAD_UP",11},{"DPAD_DOWN",12},{"DPAD_LEFT",13},{"DPAD_RIGHT",14},{"TRIGGER_LEFT",15},{"TRIGGER_RIGHT",16}};
    const int v=detail::lookup(t,n,0);
    if(!v)return std::nullopt;
    return static_cast<PadButton>(v-1);
}
// Pad presented to the game.
struct VirtualPad {
    std::array<bool,padButtonCount> buttons{};     // PadButton order; the two triggers are also in lt and rt
    double lx=0,ly=0,rx=0,ry=0,lt=0,rt=0;
};

class Output {
public:
    virtual ~Output()=default;
    virtual void key(const KeyCode& key,bool down)=0;
    virtual void button(MouseButton button,bool down)=0;
    virtual void wheel(int horizontal,int vertical)=0;   // notches, up and right positive
    virtual void move(int dx,int dy)=0;                  // pixels, y down
    virtual void pad(const VirtualPad&){}                // every tick with MapperOptions::padOutput, and on release
};

struct MapperOptions {
    double mouseSpeed=1100;                    // pixels per second, stick at full, sensitivity 100
    double deadZone=0.24;                      // joystick_mouse
    double digitalOn=0.5,digitalOff=0.4;       // stick used as a d-pad
    double triggerOn=0.24,triggerOff=0.16;
    double radialOn=0.6,radialOff=0.45;
    double radialDwell=0.04;                   // seconds on an entry before it is highlighted
    double repeat=0.125;                       // hold_repeats without repeat_rate
    double tap=0.05;                           // press sent for an instant event
    double longPress=0.5,doublePress=0.3;      // when the activator does not say
    double fullPull=0.9;                       // trigger "click" next to a soft pull or an analog trigger
    double edge=0.76;                          // outer ring of a stick without edge_binding_radius
    double menuShown=0.3;                      // stick push that shows a radial menu not held by a button
    bool padOutput=false;                      // the host presents VirtualPad to the game
};

enum class Gap {press,mode,command,key,nativeAction,actionSet,source,pad};
constexpr std::size_t gapCount=8;
inline const char* describe(Gap g) noexcept {
    switch(g){
    case Gap::press:return "activator type";
    case Gap::mode:return "group mode";
    case Gap::command:return "command";
    case Gap::key:return "key or button name";
    case Gap::nativeAction:return "native Steam Input action";
    case Gap::actionSet:return "action set or layer target";
    case Gap::source:return "input absent from an XInput pad";
    case Gap::pad:return "XInput output";
    }
    return "unknown";
}
struct Unsupported {Gap gap=Gap::command;std::size_t line=0;std::uint32_t group=0;};

// Radial menu of one stick, for a host able to draw it.
struct MenuView {
    bool open=false;
    int highlight=0;                        // 1..entries.size(), 0 none
    std::vector<const Input*> entries;      // null where the profile has none
    bool operator==(const MenuView& o) const noexcept {return open==o.open&&highlight==o.highlight&&entries==o.entries;}
};

class Mapper {
    static constexpr std::size_t sourceCount=static_cast<std::size_t>(Source::unknown);
    struct ActivatorState {bool on=false;std::size_t next=0,current=0;double repeat=0;};
    struct InputState {
        bool on=false,longDone=false,doubled=false;double held=0,wait=0;   // wait: short press that may become a double press
        std::vector<ActivatorState> activators;
    };
    // What a source does now: one group, or layer groups over the group below.
    struct Merged {
        Mode mode=Mode::unknown;std::uint32_t id=0;std::size_t line=0;
        std::vector<Setting> settings;                 // topmost first
        std::vector<const Input*> inputs;
        std::vector<std::pair<std::string,std::string>> analogActions;
    };
    struct Live {const Input* input=nullptr;const Input* next=nullptr;bool leaving=false;InputState state;};   // next: takes over once released
    struct SourceState {
        std::vector<std::size_t> stack;std::shared_ptr<const Merged> group;std::vector<Live> inputs;
        int highlight=0,candidate=0;double dwell=0;bool clicked=false;
        const AnalogAction* analog=nullptr;std::array<bool,4> direction{};
    };
    // A mode shift or a held layer. Orphan: its own source changed meanwhile,
    // so the end is read from the pad instead of from the binding.
    struct Hold {
        const Binding* owner=nullptr;Source source=Source::unknown;const Input* input=nullptr;
        Source target=Source::unknown;std::uint32_t id=0;   // mode shift
        std::size_t layer=npos;                             // held layer
        std::shared_ptr<const Merged> orphan;
    };
    struct Layer {std::size_t set;bool added;};
    struct Latch {Source source;const Input* input;std::shared_ptr<const Merged> group;};   // must be released before it acts again
    struct Tap {const Input* input;const Activator* activator;std::size_t which;double left;};
    std::shared_ptr<const Profile> profile_;Output& out_;MapperOptions o_;ActionMap actions_;
    std::size_t set_=0,nextSet_=npos,performable_=0;bool usesPad_=false;
    std::array<SourceState,sourceCount> sources_{};
    std::vector<Hold> holds_;std::vector<Layer> layers_;std::vector<Tap> taps_;std::vector<Latch> latches_;
    std::vector<std::size_t> scratch_;bool switching_=false;
    std::array<MenuView,2> menus_;unsigned menuVersion_=0;
    std::array<unsigned,256> keys_{};std::array<KeyCode,256> keyInfo_{};std::array<unsigned,5> buttons_{};
    std::array<unsigned,padButtonCount> padButtons_{};VirtualPad virtual_{};
    std::vector<Unsupported> gaps_;
    double restX_=0,restY_=0;PadState pad_{};

    static bool stick(Source s) noexcept {return s==Source::leftJoystick||s==Source::rightJoystick;}
    double axisX(Source s) const noexcept {return s==Source::leftJoystick?pad_.lx:pad_.rx;}
    double axisY(Source s) const noexcept {return s==Source::leftJoystick?pad_.ly:pad_.ry;}
    static bool onPad(Source s) noexcept {
        return s!=Source::leftTrackpad&&s!=Source::rightTrackpad&&s!=Source::centerTrackpad&&s!=Source::gyro&&s!=Source::unknown;
    }
    static bool onPad(Mode m,const Input& i) noexcept {
        if(detail::sameKey(i.name,"touch")||(m==Mode::radialMenu&&!entry(i)))return false;
        return m!=Mode::switches||detail::sameKey(i.name,"button_escape")||detail::sameKey(i.name,"button_menu")||
            detail::sameKey(i.name,"left_bumper")||detail::sameKey(i.name,"right_bumper");
    }
    static bool bound(const Input& i) noexcept {
        for(const auto& a:i.activators)if(!a.bindings.empty())return true;
        return false;
    }
    static Merged only(const Group& g){
        Merged m;m.mode=g.mode;m.id=g.id;m.line=g.line;m.settings=g.settings;m.analogActions=g.analogActions;
        for(const auto& i:g.inputs)m.inputs.push_back(&i);
        return m;
    }
    Merged merge(const std::vector<std::size_t>& stack) const {
        Merged m;bool first=true;
        for(const std::size_t index:stack){
            const Group& g=profile_->groups()[index];
            const bool over=!first&&settingInt(g.settings,"layer").value_or(0)==1;first=false;
            const bool same=g.mode==m.mode,plainButtons=g.mode==Mode::fourButtons||g.mode==Mode::switches||g.mode==Mode::dpad||g.mode==Mode::trigger;
            const bool nothing=std::none_of(g.inputs.begin(),g.inputs.end(),bound);
            if(over&&!same&&plainButtons&&nothing)continue;       // empty shell: everything inherited
            if(!over||!same){m=only(g);continue;}
            m.settings.insert(m.settings.begin(),g.settings.begin(),g.settings.end());
            if(!g.analogActions.empty())m.analogActions=g.analogActions;
            for(const auto& i:g.inputs){
                if(!bound(i))continue;
                const auto at=std::find_if(m.inputs.begin(),m.inputs.end(),[&](const Input* x){return detail::sameKey(x->name,i.name);});
                if(at==m.inputs.end())m.inputs.push_back(&i);else *at=&i;
            }
        }
        return m;
    }
    // Native analog action of a group for an action set or its layers.
    const AnalogAction* analogOf(const Merged& g,std::size_t set) const noexcept {
        const auto& sets=profile_->sets();
        for(const auto& a:g.analogActions){
            bool ours=detail::sameKey(a.first,sets[set].name)||(sets[set].parent!=npos&&detail::sameKey(a.first,sets[sets[set].parent].name));
            for(const auto& l:layers_)ours=ours||detail::sameKey(a.first,sets[l.set].name);
            if(ours)return actions_.findAnalog(a.second);
        }
        return nullptr;
    }
    // Stick a group feeds on the virtual pad: 0 left, 1 right, -1 none.
    int stickOutput(Source s,const Merged& g) const noexcept {
        if(!o_.padOutput||!stick(s)||!g.analogActions.empty())return -1;
        if(g.mode!=Mode::joystickMove&&g.mode!=Mode::joystickCamera&&g.mode!=Mode::mouseJoystick)return -1;
        const auto v=settingInt(g.settings,"output_joystick").value_or(g.mode==Mode::joystickMove&&s==Source::leftJoystick?0:1);
        return v==0||v==1?static_cast<int>(v):-1;
    }
    static std::int64_t triggerOutput(const Merged& g) noexcept {   // 1 left, 2 right, 0 none
        const auto v=settingInt(g.settings,"output_trigger").value_or(0);return v==1||v==2?v:0;
    }
    bool modeSupported(Source s,const Merged& g,const AnalogAction* analog) const noexcept {
        switch(g.mode){
        case Mode::disabled:return true;
        case Mode::fourButtons:return s==Source::buttonDiamond;
        case Mode::switches:return s==Source::switches;
        case Mode::trigger:return s==Source::leftTrigger||s==Source::rightTrigger;
        case Mode::dpad:return s==Source::dpad||stick(s);
        case Mode::joystickMouse:case Mode::radialMenu:return stick(s);
        case Mode::joystickMove:case Mode::joystickCamera:case Mode::mouseJoystick:return stick(s)&&(analog||stickOutput(s,g)>=0);
        default:return false;
        }
    }
    // Two action sets: any "other set" selector can only mean the other one.
    std::size_t targetOf(const Binding& b) const noexcept {
        if(b.targetSet!=npos)return b.targetSet;
        std::size_t plain=0,other=npos;
        for(std::size_t i=0;i<profile_->sets().size();++i)if(!profile_->sets()[i].layer){++plain;if(i!=set_)other=i;}
        const auto n=b.args.empty()?std::nullopt:detail::number(b.args[0]);
        return plain==2&&n&&*n>=0x7ff0u&&*n<=0x7fffu?other:npos;
    }
    // A layer belongs to one action set.
    bool layerOf(std::size_t layer,std::size_t set) const noexcept {
        const auto& sets=profile_->sets();
        if(layer>=sets.size()||!sets[layer].layer||sets[layer].parent==npos)return false;
        return sets[layer].parent==(sets[set].layer?sets[set].parent:set);
    }
    std::optional<Gap> gapOf(const Binding& b,std::size_t set) const noexcept {
        switch(b.command){
        case Command::empty:case Command::modeShift:return std::nullopt;
        case Command::keyPress:return keyOf(b.args[0])?std::nullopt:std::optional<Gap>(Gap::key);
        case Command::mouseButton:return mouseButtonOf(b.args[0])?std::nullopt:std::optional<Gap>(Gap::key);
        case Command::mouseWheel:return wheelOf(b.args[0])?std::nullopt:std::optional<Gap>(Gap::key);
        case Command::gameAction:return actions_.findDigital(b.args[1])?std::nullopt:std::optional<Gap>(Gap::nativeAction);
        case Command::xinputButton:return !o_.padOutput?std::optional<Gap>(Gap::pad):padButtonOf(b.args[0])?std::nullopt:std::optional<Gap>(Gap::key);
        case Command::addLayer:case Command::holdLayer:case Command::removeLayer:return layerOf(b.targetSet,set)?std::nullopt:std::optional<Gap>(Gap::actionSet);
        case Command::changePreset:return targetOf(b)!=npos?std::nullopt:std::optional<Gap>(Gap::actionSet);
        default:return Gap::command;
        }
    }
    void survey(){
        std::vector<std::pair<std::size_t,Source>> seen;
        const auto visit=[&](std::size_t set,const Slot& slot){
            for(const auto& p:seen)if(p.first==slot.group&&p.second==slot.source)return;
            seen.emplace_back(slot.group,slot.source);
            const Merged g=only(profile_->groups()[slot.group]);
            if(!onPad(slot.source)){gaps_.push_back({Gap::source,g.line,g.id});return;}
            const AnalogAction* analog=analogOf(g,set);
            const bool analogStick=g.mode==Mode::joystickMove||g.mode==Mode::joystickCamera||g.mode==Mode::mouseJoystick;
            if(!modeSupported(slot.source,g,analog)){
                gaps_.push_back({analogStick&&!g.analogActions.empty()?Gap::nativeAction:analogStick&&stick(slot.source)&&!o_.padOutput?Gap::pad:Gap::mode,g.line,g.id});
                if(!analogStick||!stick(slot.source))return;   // the stick click still works
            }else if(analog||analogStick||g.mode==Mode::joystickMouse)++performable_;
            usesPad_=usesPad_||(!analog&&stickOutput(slot.source,g)>=0)||(o_.padOutput&&g.mode==Mode::trigger&&triggerOutput(g));
            if(g.mode==Mode::trigger&&triggerOutput(g)){if(o_.padOutput)++performable_;else gaps_.push_back({Gap::pad,g.line,g.id});}
            for(const Input* i:g.inputs)for(const auto& a:i->activators){
                if(a.bindings.empty())continue;
                if(!onPad(g.mode,*i)){gaps_.push_back({Gap::source,a.line,g.id});continue;}
                if(a.press==Press::chord||a.press==Press::unknown){gaps_.push_back({Gap::press,a.line,g.id});continue;}
                for(const auto& b:a.bindings){
                    if(const auto gap=gapOf(b,set))gaps_.push_back({*gap,b.line,g.id});
                    else if(b.command!=Command::empty){++performable_;usesPad_=usesPad_||b.command==Command::xinputButton;}
                }
            }
        };
        for(std::size_t i=0;i<profile_->sets().size();++i){
            for(const auto& x:profile_->sets()[i].slots)visit(i,x);
            for(const auto& x:profile_->sets()[i].modeShifts)visit(i,x);
        }
    }
    void press(const KeyCode& k,bool down){
        unsigned& n=keys_[k.vk&0xffu];
        if(down){if(n++==0){keyInfo_[k.vk&0xffu]=k;out_.key(k,true);}}
        else if(n&&--n==0)out_.key(keyInfo_[k.vk&0xffu],false);
    }
    void apply(std::size_t layer,bool added){       // already active: keeps its place
        for(auto& l:layers_)if(l.set==layer){l.added=l.added||added;return;}
        layers_.push_back({layer,added});
    }
    void dropLayers(){
        layers_.erase(std::remove_if(layers_.begin(),layers_.end(),[&](const Layer& l){
            return !l.added&&std::none_of(holds_.begin(),holds_.end(),[&](const Hold& h){return h.layer==l.set;});}),layers_.end());
    }
    void latch(Source source,const Input& input){
        const auto n=static_cast<std::size_t>(source);
        if(n<sourceCount&&sources_[n].group)latches_.push_back({source,&input,sources_[n].group});
    }
    // Still held on the pad, whatever the source does now.
    bool physical(Source source,const Input& input,const Merged& g) const noexcept {
        if(g.mode==Mode::radialMenu){const double x=axisX(source),y=axisY(source);return std::sqrt(x*x+y*y)>=o_.radialOff;}
        return pressed(g,input,SourceState{},source,true);
    }
    void act(const Binding& b,bool down,Source source,const Input& input){
        switch(b.command){
        case Command::keyPress:
            if(const auto k=keyOf(b.args[0]))press(*k,down);
            break;
        case Command::mouseButton:
            if(const auto m=mouseButtonOf(b.args[0])){
                unsigned& n=buttons_[static_cast<std::size_t>(*m)];
                if(down){if(n++==0)out_.button(*m,true);}
                else if(n&&--n==0)out_.button(*m,false);
            }
            break;
        case Command::mouseWheel:
            if(down)if(const auto w=wheelOf(b.args[0]))out_.wheel(w->first,w->second);
            break;
        case Command::xinputButton:
            if(!o_.padOutput)break;
            if(const auto x=padButtonOf(b.args[0])){
                unsigned& n=padButtons_[static_cast<std::size_t>(*x)];
                if(down)++n;else if(n)--n;
            }
            break;
        case Command::gameAction:
            if(const DigitalAction* d=actions_.findDigital(b.args[1])){
                if(down)for(const auto& x:d->bindings)act(x,true,source,input);
                else for(auto x=d->bindings.rbegin();x!=d->bindings.rend();++x)act(*x,false,source,input);
            }
            break;
        case Command::modeShift:case Command::holdLayer:
            if(down){
                Hold h;h.owner=&b;h.source=source;h.input=&input;
                if(b.command==Command::modeShift){h.target=b.shiftSource;h.id=b.shiftGroup;}
                else if(layerOf(b.targetSet,set_)){h.layer=b.targetSet;apply(b.targetSet,false);}
                else break;
                holds_.push_back(std::move(h));
            }else for(auto h=holds_.begin();h!=holds_.end();){
                if(h->owner!=&b||h->orphan)++h;
                else if(switching_){h->orphan=sources_[static_cast<std::size_t>(source)].group;++h;}
                else h=holds_.erase(h);
            }
            break;
        case Command::addLayer:
            if(down&&layerOf(b.targetSet,set_))apply(b.targetSet,true);
            break;
        case Command::removeLayer:
            if(down){
                for(auto& l:layers_)if(l.set==b.targetSet)l.added=false;
                holds_.erase(std::remove_if(holds_.begin(),holds_.end(),[&](const Hold& h){return h.layer!=npos&&h.layer==b.targetSet;}),holds_.end());
            }
            break;
        case Command::changePreset:
            if(down&&nextSet_==npos){const std::size_t t=targetOf(b);if(t!=npos&&t!=set_){nextSet_=t;latch(source,input);}}
            break;
        default:break;
        }
    }
    // One activator: all its bindings, or only the current one of a cycle.
    static bool cycled(const Activator& a) noexcept {return a.bindings.size()>1&&settingInt(a.settings,"cycle").value_or(0)==1;}
    void fire(const Input& input,const Activator& a,std::size_t which,bool down,Source source){
        if(cycled(a)){act(a.bindings[which%a.bindings.size()],down,source,input);return;}
        if(down)for(const auto& b:a.bindings)act(b,true,source,input);
        else for(auto b=a.bindings.rbegin();b!=a.bindings.rend();++b)act(*b,false,source,input);
    }
    void begin(const Input& input,const Activator& a,ActivatorState& s,Source source){
        if(s.on||a.bindings.empty())return;
        s.on=true;s.repeat=0;s.current=s.next++;fire(input,a,s.current,true,source);
    }
    void end(const Input& input,const Activator& a,ActivatorState& s,Source source){
        if(s.on){s.on=false;fire(input,a,s.current,false,source);}
    }
    void instant(const Input& input,const Activator& a,ActivatorState& s,Source source){
        if(a.bindings.empty())return;
        const std::size_t which=s.next++;fire(input,a,which,true,source);taps_.push_back({&input,&a,which,o_.tap});
    }
    static bool plain(const Activator& a) noexcept {return a.press==Press::full||a.press==Press::soft;}
    double repeatOf(const Activator& a) const noexcept {
        if(settingInt(a.settings,"hold_repeats").value_or(0)==1){
            const auto ms=settingInt(a.settings,"repeat_rate");
            return ms&&*ms>=10&&*ms<=2000?static_cast<double>(*ms)/1000.0:o_.repeat;
        }
        for(const auto& b:a.bindings)if(b.command==Command::gameAction){const DigitalAction* d=actions_.findDigital(b.args[1]);if(d&&d->repeat)return o_.repeat;}
        return 0;
    }
    void again(const Binding& b,Source source,const Input& input){
        if(b.command==Command::mouseWheel)act(b,true,source,input);
        else if(b.command==Command::keyPress||b.command==Command::mouseButton){act(b,false,source,input);act(b,true,source,input);}
        else if(b.command==Command::gameAction){if(const DigitalAction* d=actions_.findDigital(b.args[1]))for(const auto& x:d->bindings)again(x,source,input);}
    }
    static double seconds(const Activator& a,const char* key,double fallback) noexcept {
        const auto ms=settingInt(a.settings,key);return ms&&*ms>=20&&*ms<=5000?static_cast<double>(*ms)/1000.0:fallback;
    }
    // Activators of one input. A normal press waits when a long or double press
    // of the same input could still win, unless it is set as not interruptable.
    void step(const Input& input,InputState& s,bool now,Source source,double dt,bool releasing){
        const Activator* lng=nullptr;const Activator* dbl=nullptr;
        for(const auto& a:input.activators)if(!a.bindings.empty()){if(a.press==Press::longPress)lng=&a;else if(a.press==Press::doublePress)dbl=&a;}
        const double longAt=lng?seconds(*lng,"long_press_time",o_.longPress):0,window=dbl?seconds(*dbl,"double_tap_time",o_.doublePress):0;
        const auto each=[&](auto&& f){for(std::size_t i=0;i<input.activators.size();++i)f(input.activators[i],s.activators[i]);};
        const auto waits=[&](const Activator& a){return plain(a)&&(lng||dbl)&&settingInt(a.settings,"interruptable").value_or(1)!=0;};
        const auto settle=[&]{each([&](const Activator& a,ActivatorState& t){if(waits(a)&&!t.on)instant(input,a,t,source);});};
        if(releasing){
            if(!s.on||now)return;
            s.on=false;bool acted=s.longDone||s.doubled;
            for(std::size_t i=input.activators.size();i-->0;){acted=acted||(waits(input.activators[i])&&s.activators[i].on);end(input,input.activators[i],s.activators[i],source);}
            each([&](const Activator& a,ActivatorState& t){if(a.press==Press::release)instant(input,a,t,source);});
            if(!acted&&(lng||dbl)){if(dbl)s.wait=window;else settle();}
            s.longDone=s.doubled=false;return;
        }
        if(!s.on&&!now){
            if(s.wait>0&&(s.wait-=dt)<=0){s.wait=0;settle();}
            return;
        }
        if(now&&!s.on){
            s.on=true;s.held=0;s.doubled=dbl&&s.wait>0;s.wait=0;
            each([&](const Activator& a,ActivatorState& t){
                if(a.press==Press::start)instant(input,a,t,source);
                else if((plain(a)&&!waits(a))||(a.press==Press::doublePress&&s.doubled))begin(input,a,t,source);
            });
            return;
        }
        s.held+=dt;
        if(lng&&!s.longDone&&!s.doubled&&s.held>=longAt){
            s.longDone=true;each([&](const Activator& a,ActivatorState& t){if(a.press==Press::longPress)begin(input,a,t,source);});
        }
        if(!lng&&dbl&&!s.doubled&&s.held>=window)each([&](const Activator& a,ActivatorState& t){if(waits(a))begin(input,a,t,source);});
        each([&](const Activator& a,ActivatorState& t){
            if(!t.on)return;
            const double every=repeatOf(a);
            if(every<=0||(t.repeat+=dt)<every)return;
            t.repeat=0;
            if(cycled(a))again(a.bindings[t.current%a.bindings.size()],source,input);else for(const auto& b:a.bindings)again(b,source,input);
        });
    }
    void leave(Source source,bool complete){
        SourceState& s=sources_[static_cast<std::size_t>(source)];
        if(s.group){
            const Merged& g=*s.group;switching_=complete;
            for(std::size_t i=s.inputs.size();i-->0;){
                const Input& input=*s.inputs[i].input;InputState& state=s.inputs[i].state;
                if(complete&&state.on)latch(source,input);
                for(std::size_t k=input.activators.size();k-->0;)end(input,input.activators[k],state.activators[k],source);
            }
            switching_=false;
            if(s.analog)for(std::size_t i=0;i<4;++i)if(s.direction[i])press(s.analog->keys[i],false);
            if(complete&&g.mode==Mode::radialMenu&&style(g)==2)tap(s,s.highlight,source);
        }
        s=SourceState{};
    }
    static std::int64_t style(const Merged& g) noexcept {return settingInt(g.settings,"touchmenu_button_fire_type").value_or(0);}
    static int entry(const Input& i) noexcept {return menuEntry(i);}
    void tap(SourceState& s,int which,Source source){
        if(!which)return;
        for(auto& l:s.inputs)if(entry(*l.input)==which)
            for(std::size_t k=0;k<l.input->activators.size();++k)if(plain(l.input->activators[k]))instant(*l.input,l.input->activators[k],l.state.activators[k],source);
    }
    static int entries(const Merged& g) noexcept {int n=0;for(const Input* i:g.inputs)n=std::max(n,entry(*i));return n;}
    // Entries 1..N clockwise from the top (seen in files, not documented).
    void radial(const Merged& g,SourceState& s,Source source,double dt){
        const int count=entries(g);
        const double x=axisX(source),y=axisY(source),r=std::sqrt(x*x+y*y);
        const bool inside=r>=(s.candidate?o_.radialOff:o_.radialOn);
        int now=0;
        if(inside&&count){
            constexpr double turn=6.283185307179586;
            double angle=std::atan2(x,y);if(angle<0)angle+=turn;
            const double step_=turn/count;
            now=static_cast<int>(std::floor(angle/step_+0.5))%count+1;
            if(s.candidate&&now!=s.candidate){         // a small margin avoids flicker between two entries
                double off=std::fabs(angle-(s.candidate-1)*step_);if(off>turn/2)off=turn-off;
                if(off<step_*0.5+0.06)now=s.candidate;
            }
        }
        if(now!=s.candidate){s.candidate=now;s.dwell=0;}else s.dwell+=dt;
        if(!s.candidate){
            if(s.highlight&&style(g)==2)tap(s,s.highlight,source);
            s.highlight=0;
        }else if(s.highlight!=s.candidate&&s.dwell>=o_.radialDwell)s.highlight=s.candidate;
    }
    bool pressed(const Merged& g,const Input& i,const SourceState& s,Source source,bool was) const noexcept {
        const std::string_view n=i.name;
        const auto is=[&](const char* t){return detail::sameKey(n,t);};
        const bool click=source==Source::leftJoystick?pad_.ls:source==Source::rightJoystick&&pad_.rs;
        switch(g.mode){
        case Mode::fourButtons:return is("button_a")?pad_.a:is("button_b")?pad_.b:is("button_x")?pad_.x:is("button_y")&&pad_.y;
        case Mode::switches:return is("button_escape")?pad_.start:is("button_menu")?pad_.back:is("left_bumper")?pad_.lb:is("right_bumper")&&pad_.rb;
        case Mode::trigger:{
            const double v=source==Source::leftTrigger?pad_.lt:pad_.rt;
            if(is("edge"))return v>=(was?o_.triggerOff:o_.triggerOn);
            if(!is("click"))return false;
            const bool deep=(o_.padOutput&&triggerOutput(g))||std::any_of(g.inputs.begin(),g.inputs.end(),[](const Input* x){return detail::sameKey(x->name,"edge")&&!x->activators.empty();});
            return v>=(deep?(was?o_.fullPull-0.05:o_.fullPull):(was?o_.triggerOff:o_.triggerOn));}
        case Mode::dpad:{
            const bool n4=is("dpad_north"),s4=is("dpad_south"),e4=is("dpad_east"),w4=is("dpad_west");
            if(source==Source::dpad)return n4?pad_.up:s4?pad_.down:e4?pad_.right:w4&&pad_.left;
            if(is("edge"))return ring(g,source,was);
            const double t=was?o_.digitalOff:o_.digitalOn;
            return n4?axisY(source)>=t:s4?axisY(source)<=-t:e4?axisX(source)>=t:w4?axisX(source)<=-t:is("click")&&click;}
        case Mode::joystickMouse:case Mode::joystickMove:case Mode::joystickCamera:case Mode::mouseJoystick:
            return (is("click")&&click)||(is("edge")&&ring(g,source,was));
        case Mode::radialMenu:{
            const int k=entry(i);if(!k||k!=s.highlight)return false;
            const auto f=style(g);return f==3||(f==0&&click);}
        default:return false;
        }
    }
    bool ring(const Merged& g,Source source,bool was) const noexcept {
        const auto v=settingInt(g.settings,"edge_binding_radius");
        const double at=v&&*v>0&&*v<=32767?static_cast<double>(*v)/32767.0:o_.edge,x=axisX(source),y=axisY(source);
        return std::sqrt(x*x+y*y)>=(was?at-0.05:at);
    }
    double curve(double v) const noexcept {
        const double m=std::fabs(v);if(!(m>o_.deadZone))return 0;
        const double t=std::min(1.0,(m-o_.deadZone)/(1.0-o_.deadZone));
        return v<0?-t*t:t*t;
    }
    void cursor(const Merged& g,const AnalogAction* analog,Source source,double dt){
        const double k=analog&&analog->speed>0?analog->speed*dt:
            o_.mouseSpeed*dt*static_cast<double>(std::clamp<std::int64_t>(settingInt(g.settings,"sensitivity").value_or(100),1,1000))/100.0;
        const auto scale=[&](const char* key){return static_cast<double>(std::clamp<std::int64_t>(settingInt(g.settings,key).value_or(100),0,1000))/100.0;};
        restX_+=curve(axisX(source))*k*scale("sensitivity_horiz_scale");
        restY_-=curve(axisY(source))*k*scale("sensitivity_vert_scale");
        const int dx=static_cast<int>(restX_),dy=static_cast<int>(restY_);
        restX_-=dx;restY_-=dy;
        if(dx||dy)out_.move(dx,dy);
    }
    void directions(SourceState& s,Source source){
        const double v[4]={axisY(source),-axisY(source),-axisX(source),axisX(source)};
        for(int pass=0;pass<2;++pass)for(std::size_t i=0;i<4;++i){
            const bool now=v[i]>=(s.direction[i]?o_.digitalOff:o_.digitalOn);
            if(now!=s.direction[i]&&now==(pass==1)){s.direction[i]=now;press(s.analog->keys[i],now);}
        }
    }
    // Groups of a source, bottom first. A mode shift replaces them all.
    bool stackOf(Source source,std::vector<std::size_t>& out) const {
        const auto& sets=profile_->sets();out.clear();
        for(auto h=holds_.rbegin();h!=holds_.rend();++h){
            if(h->layer!=npos||h->target!=source)continue;
            const Slot* x=nullptr;
            for(auto l=layers_.rbegin();!x&&l!=layers_.rend();++l)x=sets[l->set].modeShift(source,h->id);
            if(!x)x=sets[set_].modeShift(source,h->id);
            if(x){out.push_back(x->group);return true;}
        }
        bool held=false;
        if(const Slot* x=sets[set_].slot(source))out.push_back(x->group);
        for(const auto& l:layers_)if(const Slot* x=sets[l.set].slot(source)){
            out.push_back(x->group);
            held=std::any_of(holds_.begin(),holds_.end(),[&](const Hold& h){return h.layer==l.set;});
        }
        return held;                     // on top only while a button is held
    }
    static Live fresh(const Input* i){Live l;l.input=i;l.state.activators.resize(i->activators.size());return l;}
    static bool busy(const Live& l) noexcept {
        if(l.state.on||l.state.wait>0)return true;
        for(const auto& a:l.state.activators)if(a.on)return true;
        return false;
    }
    void recompose(Source source){
        SourceState& s=sources_[static_cast<std::size_t>(source)];
        std::shared_ptr<const Merged> next;
        if(!scratch_.empty())next=std::make_shared<const Merged>(merge(scratch_));
        if(!s.group||!next||next->mode!=s.group->mode||next->mode==Mode::radialMenu){
            const std::vector<std::size_t> stack=scratch_;
            leave(source,true);s.stack=stack;s.group=next;
            if(next)for(const Input* i:next->inputs)s.inputs.push_back(fresh(i));
        }else{                           // same mode: held inputs finish what they started
            std::vector<Live> old;old.swap(s.inputs);std::vector<bool> used(old.size(),false);
            for(const Input* i:next->inputs){
                std::size_t at=old.size();
                for(std::size_t k=0;k<old.size();++k)if(!used[k]&&detail::sameKey(old[k].input->name,i->name)&&(at==old.size()||old[k].input==i))at=k;
                if(at==old.size()||(old[at].input!=i&&!busy(old[at]))){if(at!=old.size())used[at]=true;s.inputs.push_back(fresh(i));continue;}
                used[at]=true;old[at].next=old[at].input==i?nullptr:i;old[at].leaving=false;s.inputs.push_back(std::move(old[at]));
            }
            for(std::size_t k=0;k<old.size();++k)if(!used[k]&&busy(old[k])){old[k].next=nullptr;old[k].leaving=true;s.inputs.push_back(std::move(old[k]));}
            s.stack=scratch_;s.group=next;
        }
        if(!next)return;
        const AnalogAction* a=analogOf(*next,set_);
        if(a&&!a->cursor&&next->mode==Mode::joystickMouse)a=nullptr;
        if(a!=s.analog){
            if(s.analog)for(std::size_t i=0;i<4;++i)if(s.direction[i]){s.direction[i]=false;press(s.analog->keys[i],false);}
            s.analog=a;
        }
    }
    void update(Source source,double dt){
        SourceState& s=sources_[static_cast<std::size_t>(source)];
        const bool held=stackOf(source,scratch_);
        if(scratch_!=s.stack)recompose(source);
        if(stick(source))look(source,held);
        if(!s.group)return;
        const std::shared_ptr<const Merged> keep=s.group;const Merged& g=*keep;
        const bool analogStick=stick(source)&&(g.mode==Mode::joystickMove||g.mode==Mode::joystickCamera||g.mode==Mode::mouseJoystick);
        if(!modeSupported(source,g,s.analog)&&!analogStick)return;
        if(g.mode==Mode::radialMenu){
            const bool click=source==Source::leftJoystick?pad_.ls:pad_.rs;
            if(s.clicked&&!click&&style(g)==1)tap(s,s.highlight,source);
            s.clicked=click;radial(g,s,source,dt);look(source,held);
        }else if(g.mode==Mode::joystickMouse||(s.analog&&s.analog->cursor))cursor(g,s.analog,source,dt);
        else if(s.analog)directions(s,source);
        else if(const int to=stickOutput(source,g);to>=0)feed(to==0?virtual_.lx:virtual_.rx,to==0?virtual_.ly:virtual_.ry,axisX(source),axisY(source));
        if(o_.padOutput&&g.mode==Mode::trigger){
            const double v=std::clamp(source==Source::leftTrigger?pad_.lt:pad_.rt,0.0,1.0);const auto to=triggerOutput(g);
            if(to==1)virtual_.lt=std::max(virtual_.lt,v);else if(to==2)virtual_.rt=std::max(virtual_.rt,v);
        }
        for(int pass=0;pass<2;++pass)for(auto& l:s.inputs){         // releases first
            bool now=pressed(g,*l.input,s,source,l.state.on);
            if(now&&!l.state.on)for(const auto& x:latches_)if(x.source==source&&detail::sameKey(x.input->name,l.input->name))now=false;
            step(*l.input,l.state,now,source,dt,pass==0);
        }
        for(std::size_t i=0;i<s.inputs.size();){
            Live& l=s.inputs[i];
            if(busy(l)||(!l.next&&!l.leaving)){++i;continue;}
            if(l.next){l=fresh(l.next);++i;}else s.inputs.erase(s.inputs.begin()+static_cast<std::ptrdiff_t>(i));
        }
    }
    // Menu of a stick: at once while a button holds it, else once pushed.
    void look(Source source,bool held){
        MenuView v;const SourceState& s=sources_[static_cast<std::size_t>(source)];
        if(s.group&&s.group->mode==Mode::radialMenu){
            const double x=axisX(source),y=axisY(source);
            v.open=held||std::sqrt(x*x+y*y)>=o_.menuShown;
            if(v.open){
                v.highlight=s.highlight;v.entries.resize(static_cast<std::size_t>(entries(*s.group)),nullptr);
                for(const Input* i:s.group->inputs)if(const int n=entry(*i))v.entries[static_cast<std::size_t>(n-1)]=i;
                if(v.entries.empty())v.open=false;
            }
        }
        MenuView& m=menus_[source==Source::leftJoystick?0:1];
        if(!(m==v)){m=std::move(v);++menuVersion_;}
    }
    // Two sources on one virtual stick: the one pushed further wins.
    static void feed(double& x,double& y,double nx,double ny) noexcept {
        const auto unit=[](double v){return v>=-1?std::min(v,1.0):v<-1?-1.0:0.0;};   // not a number: 0
        nx=unit(nx);ny=unit(ny);
        if(nx*nx+ny*ny>x*x+y*y){x=nx;y=ny;}
    }
    void present(){
        for(std::size_t i=0;i<padButtonCount;++i)virtual_.buttons[i]=padButtons_[i]!=0;
        if(virtual_.buttons[static_cast<std::size_t>(PadButton::triggerLeft)])virtual_.lt=1;
        if(virtual_.buttons[static_cast<std::size_t>(PadButton::triggerRight)])virtual_.rt=1;
        out_.pad(virtual_);
    }
    void finish(const Tap& t){fire(*t.input,*t.activator,t.which,false,Source::unknown);}
public:
    Mapper(std::shared_ptr<const Profile> profile,Output& out,const MapperOptions& options=MapperOptions{},ActionMap actions=ActionMap{})
        :profile_(std::move(profile)),out_(out),o_(options),actions_(std::move(actions)){
        while(set_<profile_->sets().size()&&profile_->sets()[set_].layer)++set_;
        if(set_==profile_->sets().size())set_=0;
        survey();
    }
    Mapper(const Mapper&)=delete;Mapper& operator=(const Mapper&)=delete;
    const std::vector<Unsupported>& unsupported() const noexcept {return gaps_;}
    std::size_t performable() const noexcept {return performable_;}   // bindings and stick movements that work
    bool usesPad() const noexcept {return usesPad_;}                         // the profile feeds the virtual pad
    std::size_t actionSet() const noexcept {return set_;}
    std::size_t layers() const noexcept {return layers_.size();}
    // Left and right stick; the version changes with their content.
    const std::array<MenuView,2>& menus() const noexcept {return menus_;}
    unsigned menuVersion() const noexcept {return menuVersion_;}
    void tick(const PadState& pad,double dt){
        pad_=pad;dt=std::clamp(dt,0.0,0.05);virtual_=VirtualPad{};
        for(std::size_t i=0;i<taps_.size();){
            if((taps_[i].left-=dt)<=0){const Tap t=taps_[i];taps_.erase(taps_.begin()+static_cast<std::ptrdiff_t>(i));finish(t);}else ++i;
        }
        holds_.erase(std::remove_if(holds_.begin(),holds_.end(),[&](const Hold& h){return h.orphan&&!physical(h.source,*h.input,*h.orphan);}),holds_.end());
        latches_.erase(std::remove_if(latches_.begin(),latches_.end(),[&](const Latch& l){return !physical(l.source,*l.input,*l.group);}),latches_.end());
        dropLayers();
        // Buttons first, so that a layer or a mode shift applies to the sticks at once.
        static constexpr Source order[]={Source::switches,Source::buttonDiamond,Source::dpad,Source::leftTrigger,Source::rightTrigger,Source::leftJoystick,Source::rightJoystick};
        for(const Source s:order){update(s,dt);dropLayers();}
        if(nextSet_!=npos){layers_.clear();releaseAll();set_=nextSet_;nextSet_=npos;}
        else if(o_.padOutput)present();
    }
    // Pad lost, focus lost, end of use: nothing stays held. Layers that were
    // added, not held, stay.
    void releaseAll(){
        for(std::size_t s=0;s<sourceCount;++s)leave(static_cast<Source>(s),false);
        while(!taps_.empty()){const Tap t=taps_.back();taps_.pop_back();finish(t);}
        holds_.clear();dropLayers();restX_=restY_=0;virtual_=VirtualPad{};
        for(auto& m:menus_)if(m.open){m=MenuView{};++menuVersion_;}
        if(o_.padOutput)present();
    }
};

}  // namespace keyb
