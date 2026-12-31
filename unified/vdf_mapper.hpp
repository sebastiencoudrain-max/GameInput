// Steam Input profile runtime: compiled profile + pad state -> keyboard and
// mouse events (portable part, no Windows dependency).
//
// The host calls tick() at a steady pace from one thread and implements
// Output. Every key or button is reference counted: two bindings holding the
// same key send one press and one release, and releaseAll() always leaves
// nothing held. Active content this runtime cannot perform is listed by
// unsupported(); it is never replaced by something else.
//
// Supported: Full_Press; four_buttons, dpad, switches, trigger (click),
// joystick_mouse, radial_menu; key, mouse button, wheel, mode_shift, action
// set change. Not yet: other activators, layers, native game actions, XInput
// output, touch and gyro modes.
#pragma once
#include "vdf_profile.hpp"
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

// Sticks -1..1 with y up, triggers 0..1.
struct PadState {
    bool a=false,b=false,x=false,y=false,start=false,back=false,lb=false,rb=false,ls=false,rs=false;
    bool up=false,down=false,left=false,right=false;
    double lt=0,rt=0,lx=0,ly=0,rx=0,ry=0;
};

class Output {
public:
    virtual ~Output()=default;
    virtual void key(const KeyCode& key,bool down)=0;
    virtual void button(MouseButton button,bool down)=0;
    virtual void wheel(int horizontal,int vertical)=0;   // notches, up and right positive
    virtual void move(int dx,int dy)=0;                  // pixels, y down
};

struct MapperOptions {
    double mouseSpeed=1100;                    // pixels per second, stick at full, sensitivity 100
    double deadZone=0.24;                      // joystick_mouse
    double digitalOn=0.5,digitalOff=0.4;       // stick used as a d-pad
    double triggerOn=0.24,triggerOff=0.16;
    double radialOn=0.6,radialOff=0.45;
    double radialDwell=0.04;                   // seconds on an entry before it is highlighted
    double repeat=0.125;                       // hold_repeats without repeat_rate
    double tap=0.05;                           // radial menu "release" styles
};

enum class Gap {press,mode,command,key,nativeAction,actionSet};
inline const char* describe(Gap g) noexcept {
    switch(g){
    case Gap::press:return "activator type";
    case Gap::mode:return "group mode";
    case Gap::command:return "command";
    case Gap::key:return "key or button name";
    case Gap::nativeAction:return "native Steam Input action";
    case Gap::actionSet:return "action set change target";
    }
    return "unknown";
}
struct Unsupported {Gap gap=Gap::command;std::size_t line=0;std::uint32_t group=0;};

class Mapper {
    static constexpr std::size_t sourceCount=static_cast<std::size_t>(Source::unknown);
    struct InputState {bool on=false;double repeat=0;};
    struct SourceState {
        std::size_t group=npos;std::vector<InputState> inputs;
        int highlight=0,candidate=0;double dwell=0;bool clicked=false;
    };
    struct Shift {Source target;std::uint32_t id;const Binding* owner;};
    struct Tap {const Input* input;double left;};
    std::shared_ptr<const Profile> profile_;Output& out_;MapperOptions o_;
    std::size_t set_=0,nextSet_=npos;
    std::array<SourceState,sourceCount> sources_{};
    std::vector<Shift> shifts_;std::vector<Tap> taps_;
    std::vector<std::pair<Source,std::string>> latched_;   // must be released before it acts again
    std::array<unsigned,256> keys_{};std::array<KeyCode,256> keyInfo_{};std::array<unsigned,5> buttons_{};
    std::vector<Unsupported> gaps_;
    double restX_=0,restY_=0;PadState pad_{};

    static bool stick(Source s) noexcept {return s==Source::leftJoystick||s==Source::rightJoystick;}
    double axisX(Source s) const noexcept {return s==Source::leftJoystick?pad_.lx:pad_.rx;}
    double axisY(Source s) const noexcept {return s==Source::leftJoystick?pad_.ly:pad_.ry;}
    static bool modeSupported(Source s,Mode m) noexcept {
        switch(m){
        case Mode::disabled:return true;
        case Mode::fourButtons:return s==Source::buttonDiamond;
        case Mode::switches:return s==Source::switches;
        case Mode::trigger:return s==Source::leftTrigger||s==Source::rightTrigger;
        case Mode::dpad:return s==Source::dpad||stick(s);
        case Mode::joystickMouse:case Mode::radialMenu:return stick(s);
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
    void survey(){
        std::vector<std::pair<std::size_t,Source>> seen;
        const auto visit=[&](const Slot& slot){
            for(const auto& p:seen)if(p.first==slot.group&&p.second==slot.source)return;
            seen.emplace_back(slot.group,slot.source);
            const Group& g=profile_->groups()[slot.group];
            if(!modeSupported(slot.source,g.mode)){gaps_.push_back({Gap::mode,g.line,g.id});return;}
            for(const auto& i:g.inputs)for(const auto& a:i.activators){
                if(a.bindings.empty())continue;
                if(a.press!=Press::full){gaps_.push_back({Gap::press,a.line,g.id});continue;}
                for(const auto& b:a.bindings){
                    std::optional<Gap> gap;
                    switch(b.command){
                    case Command::empty:case Command::modeShift:break;
                    case Command::keyPress:if(!keyOf(b.args[0]))gap=Gap::key;break;
                    case Command::mouseButton:if(!mouseButtonOf(b.args[0]))gap=Gap::key;break;
                    case Command::mouseWheel:if(!notch(b).first&&!notch(b).second)gap=Gap::key;break;
                    case Command::gameAction:gap=Gap::nativeAction;break;
                    case Command::changePreset:if(targetOf(b)==npos)gap=Gap::actionSet;break;
                    default:gap=Gap::command;break;
                    }
                    if(gap)gaps_.push_back({*gap,b.line,g.id});
                }
            }
        };
        for(const auto& s:profile_->sets()){
            if(s.layer)continue;                       // reached only through layer commands
            for(const auto& x:s.slots)visit(x);
            for(const auto& x:s.modeShifts)visit(x);
        }
    }
    static std::pair<int,int> notch(const Binding& b) noexcept {
        static constexpr detail::Name<int> t[]={{"SCROLL_UP",1},{"SCROLL_DOWN",2},{"SCROLL_RIGHT",3},{"SCROLL_LEFT",4}};
        switch(detail::lookup(t,b.args[0],0)){
        case 1:return {0,1};
        case 2:return {0,-1};
        case 3:return {1,0};
        case 4:return {-1,0};
        default:return {0,0};
        }
    }
    void act(const Binding& b,bool down,Source source,const Input& input){
        switch(b.command){
        case Command::keyPress:
            if(const auto k=keyOf(b.args[0])){
                unsigned& n=keys_[k->vk&0xffu];
                if(down){if(n++==0){keyInfo_[k->vk&0xffu]=*k;out_.key(*k,true);}}
                else if(n&&--n==0)out_.key(keyInfo_[k->vk&0xffu],false);
            }
            break;
        case Command::mouseButton:
            if(const auto m=mouseButtonOf(b.args[0])){
                unsigned& n=buttons_[static_cast<std::size_t>(*m)];
                if(down){if(n++==0)out_.button(*m,true);}
                else if(n&&--n==0)out_.button(*m,false);
            }
            break;
        case Command::mouseWheel:
            if(down){const auto w=notch(b);if(w.first||w.second)out_.wheel(w.first,w.second);}
            break;
        case Command::modeShift:
            if(down)shifts_.push_back({b.shiftSource,b.shiftGroup,&b});
            else shifts_.erase(std::remove_if(shifts_.begin(),shifts_.end(),[&](const Shift& s){return s.owner==&b;}),shifts_.end());
            break;
        case Command::changePreset:
            if(down&&nextSet_==npos){const std::size_t t=targetOf(b);if(t!=npos&&t!=set_){nextSet_=t;latched_.emplace_back(source,input.name);}}
            break;
        default:break;
        }
    }
    void fire(const Input& input,bool down,Source source){
        if(down){for(const auto& a:input.activators)if(a.press==Press::full)for(const auto& b:a.bindings)act(b,true,source,input);}
        else for(auto a=input.activators.rbegin();a!=input.activators.rend();++a)
            if(a->press==Press::full)for(auto b=a->bindings.rbegin();b!=a->bindings.rend();++b)act(*b,false,source,input);
    }
    static double repeatOf(const Input& input,double fallback) noexcept {
        for(const auto& a:input.activators)if(a.press==Press::full&&settingInt(a.settings,"hold_repeats").value_or(0)==1){
            const auto ms=settingInt(a.settings,"repeat_rate");
            return ms&&*ms>=10&&*ms<=2000?static_cast<double>(*ms)/1000.0:fallback;
        }
        return 0;
    }
    void repeat(const Input& input,Source source){
        for(const auto& a:input.activators){
            if(a.press!=Press::full||settingInt(a.settings,"hold_repeats").value_or(0)!=1)continue;
            for(const auto& b:a.bindings){
                if(b.command==Command::mouseWheel)act(b,true,source,input);
                else if(b.command==Command::keyPress||b.command==Command::mouseButton){act(b,false,source,input);act(b,true,source,input);}
            }
        }
    }
    void leave(Source source,bool complete){
        SourceState& s=sources_[static_cast<std::size_t>(source)];
        if(s.group!=npos){
            const Group& g=profile_->groups()[s.group];
            for(std::size_t i=g.inputs.size();i-->0;)if(s.inputs[i].on)fire(g.inputs[i],false,source);
            if(complete&&g.mode==Mode::radialMenu&&style(g)==2)tap(g,s.highlight,source);
        }
        s=SourceState{};
    }
    static std::int64_t style(const Group& g) noexcept {return settingInt(g.settings,"touchmenu_button_fire_type").value_or(0);}
    static int entry(const Input& i) noexcept {
        constexpr std::string_view prefix="touch_menu_button_";
        if(i.name.size()<=prefix.size()||!detail::sameKey(std::string_view(i.name).substr(0,prefix.size()),prefix))return 0;
        const auto n=detail::number(std::string_view(i.name).substr(prefix.size()));
        return n&&*n<=64?static_cast<int>(*n):0;
    }
    void tap(const Group& g,int which,Source source){
        if(which)for(const auto& i:g.inputs)if(entry(i)==which){fire(i,true,source);taps_.push_back({&i,o_.tap});}
    }
    // Entries 1..N clockwise from the top (seen in files, not documented).
    void radial(const Group& g,SourceState& s,Source source,double dt){
        int count=0;for(const auto& i:g.inputs)count=std::max(count,entry(i));
        const double x=axisX(source),y=axisY(source),r=std::sqrt(x*x+y*y);
        const bool inside=r>=(s.candidate?o_.radialOff:o_.radialOn);
        int now=0;
        if(inside&&count){
            constexpr double turn=6.283185307179586;
            double angle=std::atan2(x,y);if(angle<0)angle+=turn;
            const double step=turn/count;
            now=static_cast<int>(std::floor(angle/step+0.5))%count+1;
            if(s.candidate&&now!=s.candidate){         // a small margin avoids flicker between two entries
                double off=std::fabs(angle-(s.candidate-1)*step);if(off>turn/2)off=turn-off;
                if(off<step*0.5+0.06)now=s.candidate;
            }
        }
        if(now!=s.candidate){s.candidate=now;s.dwell=0;}else s.dwell+=dt;
        if(!s.candidate){
            if(s.highlight&&style(g)==2)tap(g,s.highlight,source);
            s.highlight=0;
        }else if(s.highlight!=s.candidate&&s.dwell>=o_.radialDwell)s.highlight=s.candidate;
    }
    bool pressed(const Group& g,const Input& i,const SourceState& s,Source source,bool was) const noexcept {
        const std::string_view n=i.name;
        const auto is=[&](const char* t){return detail::sameKey(n,t);};
        const bool click=source==Source::leftJoystick?pad_.ls:source==Source::rightJoystick&&pad_.rs;
        switch(g.mode){
        case Mode::fourButtons:return is("button_a")?pad_.a:is("button_b")?pad_.b:is("button_x")?pad_.x:is("button_y")&&pad_.y;
        case Mode::switches:return is("button_escape")?pad_.start:is("button_menu")?pad_.back:is("left_bumper")?pad_.lb:is("right_bumper")&&pad_.rb;
        case Mode::trigger:return is("click")&&(source==Source::leftTrigger?pad_.lt:pad_.rt)>=(was?o_.triggerOff:o_.triggerOn);
        case Mode::dpad:{
            const bool n4=is("dpad_north"),s4=is("dpad_south"),e4=is("dpad_east"),w4=is("dpad_west");
            if(source==Source::dpad)return n4?pad_.up:s4?pad_.down:e4?pad_.right:w4&&pad_.left;
            const double t=was?o_.digitalOff:o_.digitalOn;
            return n4?axisY(source)>=t:s4?axisY(source)<=-t:e4?axisX(source)>=t:w4?axisX(source)<=-t:is("click")&&click;}
        case Mode::joystickMouse:return is("click")&&click;
        case Mode::radialMenu:{
            const int k=entry(i);if(!k||k!=s.highlight)return false;
            const auto f=style(g);return f==3||(f==0&&click);}
        default:return false;
        }
    }
    double curve(double v) const noexcept {
        const double m=std::fabs(v);if(!(m>o_.deadZone))return 0;
        const double t=std::min(1.0,(m-o_.deadZone)/(1.0-o_.deadZone));
        return v<0?-t*t:t*t;
    }
    void cursor(const Group& g,Source source,double dt){
        const double k=o_.mouseSpeed*dt*static_cast<double>(std::clamp<std::int64_t>(settingInt(g.settings,"sensitivity").value_or(100),1,1000))/100.0;
        const auto scale=[&](const char* key){return static_cast<double>(std::clamp<std::int64_t>(settingInt(g.settings,key).value_or(100),0,1000))/100.0;};
        restX_+=curve(axisX(source))*k*scale("sensitivity_horiz_scale");
        restY_-=curve(axisY(source))*k*scale("sensitivity_vert_scale");
        const int dx=static_cast<int>(restX_),dy=static_cast<int>(restY_);
        restX_-=dx;restY_-=dy;
        if(dx||dy)out_.move(dx,dy);
    }
    const Slot* effective(Source source) const noexcept {
        const ActionSet& set=profile_->sets()[set_];
        for(auto s=shifts_.rbegin();s!=shifts_.rend();++s)if(s->target==source)if(const Slot* x=set.modeShift(source,s->id))return x;
        return set.slot(source);
    }
    void update(Source source,double dt){
        SourceState& s=sources_[static_cast<std::size_t>(source)];
        const Slot* slot=effective(source);const std::size_t group=slot?slot->group:npos;
        if(group!=s.group){
            leave(source,true);s.group=group;
            if(group!=npos)s.inputs.resize(profile_->groups()[group].inputs.size());
        }
        if(group==npos)return;
        const Group& g=profile_->groups()[group];
        if(!modeSupported(source,g.mode))return;
        if(g.mode==Mode::radialMenu){
            const bool click=source==Source::leftJoystick?pad_.ls:pad_.rs;
            if(s.clicked&&!click&&style(g)==1)tap(g,s.highlight,source);
            s.clicked=click;radial(g,s,source,dt);
        }else if(g.mode==Mode::joystickMouse)cursor(g,source,dt);
        for(int pass=0;pass<2;++pass)for(std::size_t i=0;i<g.inputs.size();++i){   // releases first
            const Input& input=g.inputs[i];InputState& state=s.inputs[i];
            bool now=pressed(g,input,s,source,state.on);
            const auto held=std::find_if(latched_.begin(),latched_.end(),[&](const auto& l){return l.first==source&&detail::sameKey(l.second,input.name);});
            if(held!=latched_.end()&&!state.on){if(now)now=false;else if(nextSet_==npos)latched_.erase(held);}
            if(pass==0){if(state.on&&!now){state.on=false;fire(input,false,source);}continue;}
            if(now&&!state.on){state.on=true;state.repeat=0;fire(input,true,source);}
            else if(now){
                const double every=repeatOf(input,o_.repeat);
                if(every>0&&(state.repeat+=dt)>=every){state.repeat=0;repeat(input,source);}
            }
        }
    }
public:
    Mapper(std::shared_ptr<const Profile> profile,Output& out,const MapperOptions& options=MapperOptions{}):profile_(std::move(profile)),out_(out),o_(options){
        while(set_<profile_->sets().size()&&profile_->sets()[set_].layer)++set_;
        if(set_==profile_->sets().size())set_=0;
        survey();
    }
    Mapper(const Mapper&)=delete;Mapper& operator=(const Mapper&)=delete;
    const std::vector<Unsupported>& unsupported() const noexcept {return gaps_;}
    std::size_t actionSet() const noexcept {return set_;}
    void tick(const PadState& pad,double dt){
        pad_=pad;dt=std::clamp(dt,0.0,0.05);
        for(auto t=taps_.begin();t!=taps_.end();){
            if((t->left-=dt)<=0){const Input* i=t->input;t=taps_.erase(t);fire(*i,false,Source::unknown);}else ++t;
        }
        // Buttons first, so that a mode shift applies to the sticks at once.
        static constexpr Source order[]={Source::switches,Source::buttonDiamond,Source::dpad,Source::leftTrigger,Source::rightTrigger,Source::leftJoystick,Source::rightJoystick};
        for(const Source s:order)update(s,dt);
        if(nextSet_!=npos){releaseAll();set_=nextSet_;nextSet_=npos;}
    }
    // Pad lost, focus lost, end of use: nothing stays held.
    void releaseAll(){
        for(std::size_t s=0;s<sourceCount;++s)leave(static_cast<Source>(s),false);
        while(!taps_.empty()){const Input* i=taps_.back().input;taps_.pop_back();fire(*i,false,Source::unknown);}
        shifts_.clear();restX_=restY_=0;
    }
};

}  // namespace unified::vdf
