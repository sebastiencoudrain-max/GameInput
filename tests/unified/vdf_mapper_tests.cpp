// GameInput unified 1.9 (planned): Steam Input profile runtime (portable part).
// Fixtures are synthetic: no real user profile is stored in this repository.
#include "../../unified/vdf_mapper.hpp"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"vdf mapper FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(false)

using namespace unified::vdf;
namespace {
struct Recorder:Output {
    std::string log;std::map<int,int> held;int x=0,y=0,moves=0,largest=0;
    void change(int id,bool down){int& n=held[id];n+=down?1:-1;CHECK(n==0||n==1);}   // never two presses or a lone release
    void key(const KeyCode& k,bool down) override {CHECK(k.vk&&k.scan);change(k.vk,down);log+=(down?"+":"-")+std::to_string(k.vk)+" ";}
    void button(MouseButton b,bool down) override {change(1000+static_cast<int>(b),down);log+=std::string(down?"+":"-")+"m"+std::to_string(static_cast<int>(b))+" ";}
    void wheel(int h,int v) override {CHECK(h||v);log+="w"+std::to_string(h)+","+std::to_string(v)+" ";}
    void move(int dx,int dy) override {CHECK(dx||dy);x+=dx;y+=dy;++moves;largest=std::max(largest,std::max(std::abs(dx),std::abs(dy)));}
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
            +group(1,"four_buttons",in("button_a",bind("key_press A"),"","Long_Press")+in("button_b",bind("game_action One jump"))+in("button_x",bind("key_press HYPER"))
                +in("button_y",bind("xinput_button a"))+in("other",bind("controller_action CHANGE_PRESET 32766 1 1")))
            +group(2,"flickstick",in("click",bind("key_press A")))+group(3,"dpad",in("dpad_north",bind("mouse_wheel SIDEWAYS")+bind("mouse_button NINE"))+in("dpad_south",""))
            +preset(0,"One","1 \"button_diamond active\" 2 \"right_joystick active\" 3 \"dpad active\" 3 \"left_trackpad active\"")+preset(1,"Two","")+preset(2,"Three",""));
        Mapper m(q,r);std::map<Gap,int> n;for(const auto& u:m.unsupported()){++n[u.gap];CHECK(u.line&&u.group&&describe(u.gap)[0]);}
        CHECK(n[Gap::press]==1&&n[Gap::nativeAction]==1&&n[Gap::key]==3&&n[Gap::command]==1&&n[Gap::actionSet]==1&&n[Gap::mode]==2&&m.unsupported().size()==9);
        PadState p;p.a=p.b=p.x=p.y=p.up=p.rs=true;run(m,p,1);CHECK(r.take().empty());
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
    {   // Hostile numbers do not break the arithmetic.
        Recorder r;Mapper m(profile,r);PadState p;p.lx=1e300;p.ly=-1e300;p.rx=p.ry=0;p.rb=true;
        run(m,p,0.1);m.tick(p,-5);m.tick(p,1e9);p.lx=std::nan("");p.ly=std::nan("");p.rx=std::nan("");run(m,p,0.1);
        m.releaseAll();CHECK(r.idle()&&r.largest<=60);
    }
    std::puts("vdf mapper tests OK");
}
