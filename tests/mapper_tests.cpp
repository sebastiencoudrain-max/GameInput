// keyB-mapping: Steam Input profile runtime.
// Fixtures are synthetic: no real user profile is stored in this repository.
#include "../src/mapper.hpp"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"vdf mapper FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(false)

using namespace keyb;
namespace {
struct Recorder:Output {
    std::string log;std::map<int,int> held;int x=0,y=0,moves=0,largest=0;
    void change(int id,bool down){int& n=held[id];n+=down?1:-1;CHECK(n==0||n==1);}   // never two presses or a lone release
    void key(const KeyCode& k,bool down) override {CHECK(k.vk&&k.scan);change(k.vk,down);log+=(down?"+":"-")+std::to_string(k.vk)+" ";}
    void button(MouseButton b,bool down) override {change(1000+static_cast<int>(b),down);log+=std::string(down?"+":"-")+"m"+std::to_string(static_cast<int>(b))+" ";}
    void wheel(int h,int v) override {CHECK(h||v);log+="w"+std::to_string(h)+","+std::to_string(v)+" ";}
    void move(int dx,int dy) override {CHECK(dx||dy);x+=dx;y+=dy;++moves;largest=std::max(largest,std::max(std::abs(dx),std::abs(dy)));}
    VirtualPad last{};unsigned pads=0;
    void pad(const VirtualPad& p) override {last=p;++pads;}
    bool on(PadButton b)const{return last.buttons[static_cast<std::size_t>(b)];}
    std::string take(){std::string r;r.swap(log);if(!r.empty())r.pop_back();return r;}
    bool idle()const{for(const auto& h:held)if(h.second)return false;return true;}
};
std::shared_ptr<const Profile> build(const std::string& body){
    Document doc;ParseError e;std::vector<Diagnostic> d;
    CHECK(parse("controller_mappings { version 3 "+body+" }",doc,e));
    const auto p=compile(doc,d);CHECK(p);return p;
}
std::string in(const std::string& name,const std::string& bindings,const std::string& settings="",const std::string& press="Full_Press"){
    return name+" { activators { "+press+" { bindings { "+bindings+" } settings { "+settings+" } } } } ";
}
std::string bind(const std::string& v){return "binding \""+v+"\" ";}
std::string group(int id,const std::string& mode,const std::string& inputs,const std::string& settings=""){
    return "group { id "+std::to_string(id)+" mode "+mode+" inputs { "+inputs+" } settings { "+settings+" } } ";
}
std::string preset(int id,const std::string& name,const std::string& list){
    return "preset { id "+std::to_string(id)+" name "+name+" group_source_bindings { "+list+" } } ";
}
constexpr double dt=0.008;
void run(Mapper& m,const PadState& p,double seconds){for(int i=0,n=static_cast<int>(seconds/dt+0.5);i<n;++i)m.tick(p,dt);}
std::string full(const std::string& style){
    return "actions { One { } Two { } } "
        +group(1,"switches",in("button_escape",bind("key_press ESCAPE"))+in("button_menu",bind("key_press TAB"))
            +"left_bumper { activators { Full_Press { bindings { "+bind("mode_shift right_joystick 11")+"} } Full_Press { bindings { "+bind("mode_shift joystick 12")+"} } } } "
            +in("right_bumper",bind("mode_shift right_joystick 11")))
        +group(2,"four_buttons",in("button_a",bind("mouse_button LEFT, ok, , "))+in("button_b",bind("mouse_button RIGHT"))+in("button_x",bind("key_press G"))+in("button_y",bind("key_press LEFT_SHIFT")+bind("key_press D")))
        +group(3,"dpad",in("dpad_north",bind("controller_action CHANGE_PRESET 32766 1 1"))+in("dpad_south",bind("key_press 3"))+in("dpad_east",bind("key_press TAB")))
        +group(4,"trigger",in("click",bind("mouse_wheel SCROLL_DOWN"),"hold_repeats 1"))+group(5,"trigger",in("click",bind("mouse_wheel SCROLL_UP")))
        +group(6,"joystick_mouse",in("click",bind("key_press SPACE")),"sensitivity 100")
        +group(7,"dpad",in("dpad_north",bind("key_press W"))+in("dpad_south",bind("key_press S"))+in("dpad_east",bind("key_press D"))+in("dpad_west",bind("key_press A"))+in("click",bind("key_press F10")))
        +group(11,"radial_menu",in("touch_menu_button_1",bind("key_press 1"))+in("touch_menu_button_2",bind("key_press 2"))+in("touch_menu_button_3",bind("key_press 3"))+in("touch_menu_button_4",bind("key_press 4")),"touchmenu_button_fire_type "+style)
        +group(12,"radial_menu",in("touch_menu_button_1",bind("key_press K"))+in("touch_menu_button_2",bind("key_press INSERT")),"touchmenu_button_fire_type 3")
        +group(21,"four_buttons",in("button_a",bind("key_press Z")))+group(22,"dpad",in("dpad_north",bind("controller_action CHANGE_PRESET 1 1 1")))
        +preset(0,"One","1 \"switch active\" 2 \"button_diamond active\" 3 \"dpad active\" 4 \"left_trigger active\" 5 \"right_trigger active\" 6 \"joystick active\" 7 \"right_joystick active\" 11 \"right_joystick active modeshift\" 12 \"joystick active modeshift\"")
        +preset(3,"Two","21 \"button_diamond active\" 22 \"dpad active\"");
}
}

int main(){
    {   // Key names.
        CHECK(keyOf("w")->vk=='W'&&keyOf("W")->scan==0x11&&keyOf("0")->scan==0x0b&&keyOf("1")->scan==0x02&&keyOf("9")->scan==0x0a);
        CHECK(keyOf("F1")->vk==0x70&&keyOf("F9")->scan==0x43&&keyOf("F10")->scan==0x44&&keyOf("F11")->scan==0x57);
        CHECK(keyOf("INSERT")->extended&&!keyOf("KEYPAD_0")->extended&&keyOf("left_shift")->vk==0xa0);
        CHECK(!keyOf("")&&!keyOf("F0")&&!keyOf("F13")&&!keyOf("NOPE")&&!keyOf("\xc3"));
        CHECK(mouseButtonOf("left")==MouseButton::left&&mouseButtonOf("FORWARD")==MouseButton::forward&&!mouseButtonOf("X"));
    }
    const auto profile=build(full("3"));
    {   // Buttons, combinations (reverse release), shared key counted once.
        Recorder r;Mapper m(profile,r);CHECK(m.unsupported().empty());PadState p;
        p.a=true;run(m,p,0.1);CHECK(r.take()=="+m0");p.a=false;run(m,p,0.1);CHECK(r.take()=="-m0");
        p.y=true;run(m,p,0.05);CHECK(r.take()=="+160 +68");p.y=false;run(m,p,0.05);CHECK(r.take()=="-68 -160");
        p.back=true;run(m,p,0.05);p.right=true;run(m,p,0.05);CHECK(r.take()=="+9");
        p.back=false;run(m,p,0.05);CHECK(r.take().empty());p.right=false;run(m,p,0.05);CHECK(r.take()=="-9"&&r.idle());
    }
    {   // Wheel: repeated only with hold_repeats; trigger hysteresis.
        Recorder r;Mapper m(profile,r);PadState p;
        p.rt=1;run(m,p,1);CHECK(r.take()=="w0,1");
        p.rt=0.2;run(m,p,0.1);p.rt=1;run(m,p,0.1);CHECK(r.take().empty());
        p.rt=0;p.lt=1;run(m,p,1.0);const std::string w=r.take();
        const auto n=std::count(w.begin(),w.end(),'w');CHECK(n>=7&&n<=9&&w.find("w0,-1")==0);
    }
    {   // Cursor: dead zone, direction, speed close to the option, no drift.
        Recorder r;Mapper m(profile,r);PadState p;
        p.lx=0.2;p.ly=-0.2;run(m,p,1);CHECK(r.moves==0);
        p.lx=1;p.ly=0;run(m,p,1);CHECK(r.x>1050&&r.x<1150&&r.y==0);
        r.x=0;p.lx=0;p.ly=1;run(m,p,0.5);CHECK(r.x==0&&r.y<-500&&r.log.empty());
        p.ly=0;r.moves=0;run(m,p,1);CHECK(r.moves==0);
        p.ls=true;run(m,p,0.05);CHECK(r.take()=="+32");
    }
    {   // Stick as d-pad: diagonal, hysteresis, direction change releases first.
        Recorder r;Mapper m(profile,r);PadState p;
        p.rx=0.8;p.ry=0.8;run(m,p,0.05);CHECK(r.take()=="+87 +68");
        p.rx=0.45;run(m,p,0.05);CHECK(r.take().empty());p.rx=0.3;run(m,p,0.05);CHECK(r.take()=="-68");
        p.ry=-0.9;run(m,p,0.05);CHECK(r.take()=="-87 +83");
        m.releaseAll();CHECK(r.take()=="-83"&&r.idle());
    }
    {   // Mode shift: base group released, radial entry held, base group back.
        Recorder r;Mapper m(profile,r);PadState p;
        p.ry=1;run(m,p,0.05);CHECK(r.take()=="+87");
        p.lb=true;m.tick(p,dt);CHECK(r.take()=="-87");       // same tick
        run(m,p,0.1);CHECK(r.take()=="+49");                 // up = entry 1, after the dwell time
        p.ry=0;p.rx=1;run(m,p,0.1);CHECK(r.take()=="-49 +50");
        p.lx=0;p.ly=-1;run(m,p,0.1);CHECK(r.take()=="+45"&&r.moves==0);   // left stick shifted too: no cursor
        p.rb=true;run(m,p,0.1);p.lb=false;run(m,p,0.1);CHECK(r.take()=="-45"&&r.moves>0);   // right bumper still holds its shift
        p.rb=false;p.rx=0;p.ly=0;run(m,p,0.1);CHECK(r.take()=="-50"&&r.idle());
    }
    {   // Radial: a fast sweep does not fire the entries it crosses.
        Recorder r;Mapper m(profile,r);PadState p;p.rb=true;run(m,p,0.05);
        p.ry=1;run(m,p,0.016);p.ry=0;p.rx=1;run(m,p,0.016);p.rx=0;p.ry=-1;run(m,p,0.1);CHECK(r.take()=="+51");
        p.ry=0;run(m,p,0.02);CHECK(r.take()=="-51");
    }
    for(const char* style:{"0","1","2"}){   // Click, click release, stick release or end of the mode shift.
        const auto q=build(full(style));Recorder r;Mapper m(q,r);PadState p;const char k=style[0];
        p.rb=true;p.rx=1;run(m,p,0.2);CHECK(r.take().empty());
        p.rs=true;run(m,p,0.1);CHECK(r.take()==(k=='0'?"+50":""));
        p.rs=false;run(m,p,0.1);CHECK(r.take()==(k=='0'?"-50":k=='1'?"+50 -50":""));
        p.rx=0;run(m,p,0.1);CHECK(r.take()==(k=='2'?"+50 -50":""));
        p.rx=-1;run(m,p,0.2);p.rb=false;p.rx=0;m.tick(p,dt);CHECK(r.take()==(k=='2'?"+52":""));
        m.releaseAll();CHECK(r.take()==(k=='2'?"-52":"")&&r.idle());
    }
    {   // Action sets: held keys released, trigger must be released before acting again.
        Recorder r;Mapper m(profile,r);PadState p;CHECK(m.actionSet()==0);
        p.a=true;run(m,p,0.05);CHECK(r.take()=="+m0");
        p.up=true;run(m,p,0.5);CHECK(m.actionSet()==1&&r.take()=="-m0 +90");
        p.up=false;run(m,p,0.05);p.up=true;run(m,p,0.5);CHECK(m.actionSet()==0&&r.take()=="-90 +m0");
        p=PadState{};run(m,p,0.05);CHECK(r.idle());
    }
    {   // Unsupported active content is listed, never replaced.
        Recorder r;
        const auto q=build("actions { One { Button { jump x } } Two { } Three { } } "
            +group(1,"four_buttons",in("button_a",bind("key_press A"),"","chord")+in("button_b",bind("game_action One jump"))+in("button_x",bind("key_press HYPER"))
                +in("button_y",bind("xinput_button a"))+in("other",bind("controller_action CHANGE_PRESET 32766 1 1")))
            +group(2,"flickstick",in("click",bind("key_press A")))+group(3,"dpad",in("dpad_north",bind("mouse_wheel SIDEWAYS")+bind("mouse_button NINE"))+in("dpad_south",""))
            +preset(0,"One","1 \"button_diamond active\" 2 \"right_joystick active\" 3 \"dpad active\" 3 \"left_trackpad active\"")+preset(1,"Two","")+preset(2,"Three",""));
        Mapper m(q,r);std::map<Gap,int> n;for(const auto& u:m.unsupported()){++n[u.gap];CHECK(u.line&&u.group&&describe(u.gap)[0]);}
        CHECK(n[Gap::press]==1&&n[Gap::nativeAction]==1&&n[Gap::key]==3&&n[Gap::pad]==1&&n[Gap::actionSet]==1&&n[Gap::mode]==1&&n[Gap::source]==1&&m.unsupported().size()==9&&m.performable()==0);
        PadState p;p.a=p.b=p.x=p.y=p.up=p.rs=true;run(m,p,1);CHECK(r.take().empty());
    }
    {   // Equivalents file: valid lines kept, refused lines numbered.
        ActionMap a;
        CHECK(parseActions("\xEF\xBB\xBF; comment\r\n[NativeActions]\r\njump = key_press SPACE\r\nmap=key_press LEFT_SHIFT + key_press F4\nzoom = mouse_wheel SCROLL_UP hold_repeats\nnone =\nPan = keys W S A D\nPoint=cursor 900\nPoint2 = cursor\n",a).empty());
        CHECK(a.digital.size()==3&&a.analog.size()==3&&a.findDigital("MAP")->bindings.size()==2&&a.findDigital("zoom")->repeat&&!a.findDigital("jump")->repeat);
        CHECK(!a.findDigital("none")&&a.findAnalog("pan")->keys[2].vk=='A'&&a.findAnalog("Point")->speed==900&&a.findAnalog("Point2")->cursor&&!a.findAnalog("jump"));
        const auto bad=parseActions("no equal sign\n=key_press A\na=key_press HYPER\nb=key_press\nc=key_press A +\nd=key_press A key_press B\ne=keys W S A\nf=cursor 5\ng=mode_shift joystick 3\nh=key_press A\nh=key_press B\ni=mouse_wheel UP\nj=+\nk=keys W S A NOPE\n",a);
        CHECK(bad.size()==13&&a.digital.size()==1&&a.digital[0].bindings[0].args[0]=="A"&&a.analog.empty());
        CHECK(parseActions(std::string(70000,' '),a).size()==1&&parseActions("",a).empty());
    }
    const auto acts=[](const std::string& text){ActionMap a;CHECK(parseActions(text,a).empty());return a;};
    {   // Native actions, digital and analog, with and without equivalents.
        const auto q=build("actions { Play { Button { jump x zoom x map x } StickPadGyro { Pan { } Point { } } } } "
            +group(1,"four_buttons",in("button_a",bind("game_action Play jump, , "))+in("button_b",bind("game_action Play map"))+in("button_x",bind("game_action Play zoom")))
            +"group { id 2 mode joystick_move inputs { "+in("click",bind("game_action Play jump"))+" } gameactions { Play Pan } } "
            +"group { id 3 mode joystick_mouse gameactions { Play Point } settings { sensitivity 10 } } "
            +group(4,"switches",in("button_back_left",bind("game_action Play jump"))+in("button_menu",bind("game_action Play jump")))
            +preset(0,"Play","1 \"button_diamond active\" 2 \"right_joystick active\" 3 \"joystick active\" 4 \"switch active\""));
        Recorder r;Mapper m(q,r,MapperOptions{},acts("jump=key_press SPACE\nmap=key_press LEFT_SHIFT + key_press F4\nzoom=mouse_wheel SCROLL_UP hold_repeats\nPan=keys W S A D\nPoint=cursor 1000\n"));
        CHECK(m.unsupported().size()==1&&m.unsupported()[0].gap==Gap::source&&m.performable()==7);
        PadState p;p.b=true;run(m,p,0.05);p.b=false;run(m,p,0.05);CHECK(r.take()=="+160 +115 -115 -160");
        p.a=true;run(m,p,0.05);p.rs=true;run(m,p,0.05);p.a=false;run(m,p,0.05);p.rs=false;run(m,p,0.05);CHECK(r.take()=="+32 -32");
        p.x=true;run(m,p,1);p.x=false;run(m,p,0.05);const std::string w=r.take();CHECK(std::count(w.begin(),w.end(),'w')>=7);
        p.ry=1;run(m,p,0.05);p.ry=0;p.rx=-1;run(m,p,0.05);p.rx=0;run(m,p,0.05);CHECK(r.take()=="+87 -87 +65 -65");
        p.lx=1;run(m,p,1);CHECK(r.x>950&&r.x<1050);p.lx=0;p.rx=1;run(m,p,0.05);r.take();m.releaseAll();CHECK(r.take()=="-68"&&r.idle());
        Recorder n;Mapper none(q,n);std::map<Gap,int> g;for(const auto& u:none.unsupported())++g[u.gap];
        CHECK(g[Gap::nativeAction]==6&&g[Gap::source]==1&&none.performable()==1);    // only the stick used as a mouse
        PadState all;all.a=all.b=all.x=all.back=all.rs=true;all.ry=1;run(none,all,1);CHECK(n.take().empty());
    }
    const std::string one=preset(0,"One","1 \"button_diamond active\"");
    const auto several=[&](const std::string& activators,const std::string& other=""){return build("actions { One { } } "+group(1,"four_buttons","button_a { activators { "+activators+" } } "+other)+one);};
    const auto activator=[](const std::string& kind,const std::string& key,const std::string& settings=""){return kind+" { bindings { "+bind("key_press "+key)+" } settings { "+settings+" } } ";};
    {   // Long press: the normal press waits, one of the two only.
        const auto q=several(activator("Full_Press","A")+activator("Long_Press","B"));Recorder r;Mapper m(q,r);CHECK(m.unsupported().empty());PadState p;
        p.a=true;run(m,p,0.2);CHECK(r.take().empty());p.a=false;run(m,p,0.1);CHECK(r.take()=="+65 -65");
        p.a=true;run(m,p,0.6);CHECK(r.take()=="+66");p.a=false;run(m,p,0.1);CHECK(r.take()=="-66"&&r.idle());
        const auto t=several(activator("Full_Press","A","interruptable 0")+activator("Long_Press","B","long_press_time 100"));Mapper n(t,r);
        p.a=true;run(n,p,0.05);CHECK(r.take()=="+65");run(n,p,0.1);CHECK(r.take()=="+66");p.a=false;run(n,p,0.05);CHECK(r.take()=="-66 -65");
    }
    {   // Double press, alone with a normal press, then with a long one.
        const auto q=several(activator("Full_Press","A")+activator("Double_Press","B"));Recorder r;Mapper m(q,r);PadState p;
        const auto tapA=[&](double down,double up){p.a=true;run(m,p,down);p.a=false;run(m,p,up);};
        tapA(0.1,0.1);p.a=true;run(m,p,0.1);CHECK(r.take()=="+66");p.a=false;run(m,p,0.5);CHECK(r.take()=="-66");
        tapA(0.1,0.5);CHECK(r.take()=="+65 -65");
        p.a=true;run(m,p,0.4);CHECK(r.take()=="+65");p.a=false;run(m,p,0.5);CHECK(r.take()=="-65"&&r.idle());
        const auto t=several(activator("Full_Press","A")+activator("Double_Press","B")+activator("Long_Press","C"));Mapper n(t,r);
        p.a=true;run(n,p,0.7);p.a=false;run(n,p,0.5);CHECK(r.take()=="+67 -67");
        p.a=true;run(n,p,0.1);p.a=false;run(n,p,0.5);CHECK(r.take()=="+65 -65");
        p.a=true;run(n,p,0.1);p.a=false;run(n,p,0.1);p.a=true;run(n,p,0.7);p.a=false;run(n,p,0.5);CHECK(r.take()=="+66 -66");
    }
    {   // Start and release presses are short; soft press acts as a normal one.
        const auto q=several(activator("Start_Press","A")+activator("release","B")+activator("Soft_Press","C"));Recorder r;Mapper m(q,r);CHECK(m.unsupported().empty());PadState p;
        p.a=true;run(m,p,0.3);CHECK(r.take()=="+65 +67 -65");p.a=false;run(m,p,0.2);CHECK(r.take()=="-67 +66 -66"&&r.idle());
    }
    {   // Cycle: one binding per press, in turn.
        const auto q=several("Full_Press { bindings { "+bind("key_press A")+bind("key_press B")+bind("key_press C")+" } settings { cycle 1 } } ");Recorder r;Mapper m(q,r);PadState p;std::string all;
        for(int i=0;i<4;++i){p.a=true;run(m,p,0.05);p.a=false;run(m,p,0.05);all+=r.take()+" ";}
        CHECK(all=="+65 -65 +66 -66 +67 -67 +65 -65 ");
    }
    {   // Virtual pad: remapped buttons, sticks, analog triggers, everything neutral on release.
        const auto q=build("actions { One { } } "+group(1,"four_buttons",in("button_a",bind("xinput_button B"))+in("button_b",bind("xinput_button TRIGGER_RIGHT"))+in("button_x",bind("key_press G")+bind("xinput_button shoulder_left"))+in("button_y",bind("xinput_button dpad_up")))
            +group(2,"joystick_move",in("click",bind("xinput_button JOYSTICK_LEFT"))+in("edge",bind("key_press LEFT_SHIFT")),"edge_binding_radius 29000")+group(3,"joystick_camera",in("click",bind("xinput_button JOYSTICK_RIGHT")))
            +group(4,"trigger",in("click",bind("xinput_button TRIGGER_LEFT")),"output_trigger 1")+group(5,"trigger",in("edge",bind("key_press E"))+in("click",bind("key_press F")))
            +group(6,"dpad",in("dpad_north",bind("xinput_button DPAD_UP")))
            +preset(0,"One","1 \"button_diamond active\" 2 \"joystick active\" 3 \"right_joystick active\" 4 \"left_trigger active\" 5 \"right_trigger active\" 6 \"dpad active\""));
        MapperOptions o;o.padOutput=true;Recorder r;Mapper m(q,r,o);CHECK(m.unsupported().empty()&&m.performable()==15);PadState p;
        p.a=true;run(m,p,0.02);CHECK(r.on(PadButton::b)&&!r.on(PadButton::a)&&r.last.rt==0);p.a=false;
        p.b=true;run(m,p,0.02);CHECK(r.last.rt==1&&!r.on(PadButton::b));p.b=false;
        p.y=p.up=true;run(m,p,0.02);p.y=false;run(m,p,0.02);CHECK(r.on(PadButton::up));p.up=false;run(m,p,0.02);CHECK(!r.on(PadButton::up));
        p.x=true;run(m,p,0.02);CHECK(r.on(PadButton::shoulderLeft)&&r.take()=="+71");p.x=false;run(m,p,0.02);CHECK(r.take()=="-71");
        p.lx=0.1;p.ly=-0.5;p.rx=-1;run(m,p,0.02);CHECK(r.last.lx==0.1&&r.last.ly==-0.5&&r.last.rx==-1&&r.last.ry==0&&r.log.empty());   // small values kept: the game has its own dead zone
        p.lx=0.9;run(m,p,0.02);CHECK(r.take()=="+160");p.lx=0;run(m,p,0.02);CHECK(r.take()=="-160");
        p.lt=0.5;run(m,p,0.02);CHECK(r.last.lt==0.5);p.lt=0.95;run(m,p,0.02);CHECK(r.last.lt==1);
        p.rt=0.4;run(m,p,0.02);CHECK(r.take()=="+69"&&r.last.rt==0);p.rt=1;run(m,p,0.02);CHECK(r.take()=="+70");
        m.releaseAll();CHECK(r.idle()&&r.last.lt==0&&r.last.lx==0&&r.last.rx==0);for(const bool b:r.last.buttons)CHECK(!b);
        p.lx=std::nan("");p.ly=1e300;run(m,p,0.02);CHECK(r.last.lx==0&&r.last.ly==1);
        Recorder k;Mapper keys(q,k);std::map<Gap,int> g;for(const auto& u:keys.unsupported())++g[u.gap];       // no virtual pad on this host
        CHECK(g[Gap::pad]==11&&keys.unsupported().size()==11&&keys.performable()==4);run(keys,p,0.1);CHECK(k.pads==0);
    }
    {   // Template of missing native actions, for any game.
        const std::string text="controller_mappings { version 3 actions { Play { StickPadGyro { Move { title \"#mv\" } } Button { jump \"#j\" duck \"Duck now\" hide \"#none\" } } } localization { english { mv \"Walk\" J \"Jump\\nhigh\" } } "
            +group(1,"four_buttons",in("button_a",bind("game_action Play jump"))+in("button_b",bind("game_action Play duck"))+in("button_x",bind("game_action Play hide"))+in("button_y",bind("game_action Play jump")))
            +"group { id 2 mode joystick_move gameactions { Play Move } } "+preset(0,"Play","1 \"button_diamond active\" 2 \"joystick active\"")+" }";
        Document doc;ParseError e;std::vector<Diagnostic> d;CHECK(parse(text,doc,e));const auto q=compile(doc,d);CHECK(q);
        const std::string t=actionTemplate(doc,*q,ActionMap{});
        CHECK(t.find("[NativeActions]\n; sticks (keys or cursor)\n; Walk\nMove =\n; buttons\n; Jump high\njump =\n; Duck now\nduck =\nhide =\n")!=std::string::npos);
        ActionMap a;CHECK(parseActions(t,a).empty()&&a.digital.empty());       // itself a valid file
        CHECK(actionTemplate(doc,*q,acts("jump=key_press A\nduck=key_press B\nhide=key_press C\nMove=keys W S A D\n")).empty());
        CHECK(actionTemplate(doc,*q,acts("jump=key_press A\nMove=cursor\n")).find("jump")==std::string::npos);
    }
    {   // Version 2 files: direct bindings, buttons beside the groups, no preset.
        const std::string body="group { id 0 mode four_buttons bindings { button_A \"key_press W, up\" button_B \"xinput_button B\" } } group { id 1 mode dpad bindings { dpad_north \"key_press 1\" } } ";
        const std::string use="group_source_bindings { 0 \"button_diamond active\" 1 \"dpad inactive\" } switch_bindings { bindings { button_escape \"key_press ESCAPE\" left_bumper \"key_press Q\" } } ";
        for(const std::string& text:{body+use,body+"preset { id 0 name Default "+use+" } "}){
            Document doc;ParseError e;std::vector<Diagnostic> d;CHECK(parse("controller_mappings { version 2 "+text+" }",doc,e));
            const auto q=compile(doc,d);CHECK(q&&q->sets().size()==1&&q->summary().bindings==4);
            for(const auto& x:d)CHECK(x.severity==Severity::info&&x.issue==Issue::presetWithoutSet);
            Recorder r;MapperOptions o;o.padOutput=true;Mapper m(q,r,o);CHECK(m.unsupported().empty()&&m.performable()==4);
            PadState p;p.a=p.b=p.lb=p.start=p.up=true;run(m,p,0.05);CHECK(r.take()=="+27 +81 +87"&&r.on(PadButton::b));m.releaseAll();CHECK(r.idle());
        }
    }
    {   // Random pads: presses and releases always pair up, nothing left held.
        std::uint64_t x=0x9E3779B97F4A7C15ull;
        const auto next=[&]{x^=x<<13;x^=x>>7;x^=x<<17;return x;};
        for(const char* style:{"0","1","2","3"}){
            const auto q=build(full(style));Recorder r;Mapper m(q,r);PadState p;std::size_t changes=0,last=0;
            for(unsigned i=0;i<60000;++i){
                bool* b[]={&p.a,&p.b,&p.x,&p.y,&p.start,&p.back,&p.lb,&p.rb,&p.ls,&p.rs,&p.up,&p.down,&p.left,&p.right};
                double* f[]={&p.lx,&p.ly,&p.rx,&p.ry,&p.lt,&p.rt};
                if(next()%4==0){bool& t=*b[next()%14];t=!t;}
                if(next()%4==0)*f[next()%6]=static_cast<double>(next()%2001)/1000.0-1.0;
                m.tick(p,static_cast<double>(next()%20)/1000.0);
                if(m.actionSet()!=last){last=m.actionSet();++changes;}
                if(next()%997==0){m.releaseAll();CHECK(r.idle());}
                if(r.log.size()>4096)r.log.clear();
            }
            m.releaseAll();CHECK(r.idle()&&changes>50&&r.largest<=60);
        }
    }
    {   // Same check with every activator type, cycles and native actions.
        std::uint64_t x=0xD1B54A32D192ED03ull;
        const auto next=[&]{x^=x<<13;x^=x>>7;x^=x<<17;return x;};
        const auto q=build("actions { Play { Button { jump x } } Two { } } "
            +group(1,"four_buttons","button_a { activators { "+activator("Full_Press","A")+activator("Long_Press","B")+activator("Double_Press","C")+activator("Start_Press","D")+activator("release","E")+" } } "
                +in("button_b",bind("key_press A")+bind("key_press B")+bind("game_action Play jump"),"cycle 1 hold_repeats 1 repeat_rate 20")+in("button_x",bind("mode_shift joystick 3"),"","Double_Press")+in("button_y",bind("controller_action CHANGE_PRESET 32766 1 1"),"","Long_Press"))
            +"group { id 2 mode joystick_move gameactions { Play Pan } } "+group(3,"radial_menu",in("touch_menu_button_1",bind("game_action Play jump"))+in("touch_menu_button_2",bind("key_press A")),"touchmenu_button_fire_type 2")
            +preset(0,"Play","1 \"button_diamond active\" 2 \"joystick active\" 3 \"joystick active modeshift\"")+preset(1,"Two","1 \"button_diamond active\""));
        Recorder r;MapperOptions o;o.longPress=0.1;o.doublePress=0.1;Mapper m(q,r,o,acts("jump=key_press A + key_press LEFT_SHIFT hold_repeats\nPan=keys W A A D\n"));PadState p;std::size_t changes=0,last=0;
        for(unsigned i=0;i<200000;++i){
            bool* b[]={&p.a,&p.b,&p.x,&p.y};
            if(next()%6==0){bool& t=*b[next()%4];t=!t;}
            if(next()%6==0)p.lx=static_cast<double>(next()%2001)/1000.0-1.0;
            if(next()%6==0)p.ly=static_cast<double>(next()%2001)/1000.0-1.0;
            m.tick(p,static_cast<double>(next()%20)/1000.0);
            if(m.actionSet()!=last){last=m.actionSet();++changes;}
            if(next()%997==0){m.releaseAll();CHECK(r.idle());}
            if(r.log.size()>4096)r.log.clear();
        }
        m.releaseAll();CHECK(r.idle()&&changes>50);
        p=PadState{};run(m,p,1);r.take();run(m,p,1);CHECK(r.take().empty()&&r.idle());
    }
    {   // Hostile numbers do not break the arithmetic.
        Recorder r;Mapper m(profile,r);PadState p;p.lx=1e300;p.ly=-1e300;p.rx=p.ry=0;p.rb=true;
        run(m,p,0.1);m.tick(p,-5);m.tick(p,1e9);p.lx=std::nan("");p.ly=std::nan("");p.rx=std::nan("");run(m,p,0.1);
        m.releaseAll();CHECK(r.idle()&&r.largest<=60);
    }
    std::puts("vdf mapper tests OK");
}
