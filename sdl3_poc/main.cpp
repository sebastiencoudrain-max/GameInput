#define SDL_MAIN_HANDLED
#include <SDL3/SDL_main.h>
#include "sdl_backend.hpp"
#include <charconv>
#include <iomanip>
#include <functional>
#include <limits>
#include <stdexcept>
#include <string_view>

using namespace gi_sdl;
namespace {
const char* transport(SDL_JoystickConnectionState s) {
    switch(s){case SDL_JOYSTICK_CONNECTION_WIRED:return "wired";
    case SDL_JOYSTICK_CONNECTION_WIRELESS:return "wireless (not necessarily Bluetooth)";
    default:return "unknown";}
}
const char* power(SDL_PowerState s) {
    switch(s){case SDL_POWERSTATE_ON_BATTERY:return "on battery";
    case SDL_POWERSTATE_NO_BATTERY:return "no battery";
    case SDL_POWERSTATE_CHARGING:return "charging";
    case SDL_POWERSTATE_CHARGED:return "charged";
    default:return "unknown";}
}
const char* output(Output result) {
    switch(result){case Output::ok:return "accepted";
    case Output::unsupported:return "not supported";
    case Output::error:return "SDL error";
    default:return "skipped";}
}
void printDevice(std::uint32_t id,const Device& d,std::uint64_t epoch) {
    const auto& m=d.info;
    std::cout<<"SDL instance="<<id<<" epoch="<<epoch<<" name="<<m.name
        <<" VID:PID=";
    if(m.vendor&&m.product)std::cout<<std::hex<<std::setfill('0')<<std::setw(4)<<m.vendor<<":"
       <<std::setw(4)<<m.product<<std::dec<<std::setfill(' ');
    else std::cout<<"unknown";
    std::cout<<" revision="<<m.revision<<" type="<<safeText(SDL_GetGamepadStringForType(m.type))
       <<" transport="<<transport(m.transport)<<" battery="<<power(m.power);
    if(m.battery>=0)std::cout<<" (SDL estimate "<<m.battery<<"%)";
    std::cout<<" serial-present="<<(m.serialAvailable?"yes":"no")
       <<" main-rumble="<<(m.mainRumble?"yes":"not reported")
       <<" trigger-rumble="<<(m.triggerRumble?"yes":"not reported")<<"\n";
}
void printFrame(const Backend& b,const Frame& f) {
    if(!f.inventoryComplete)std::cout<<"Inventory incomplete: "<<b.lastError()<<"\n";
    for(auto id:f.departures)std::cout<<"DISCONNECTED id="<<id<<"\n";
    for(auto id:f.arrivals)printDevice(id,b.devices().at(id),b.ledger().epoch(id));
    for(const auto& v:f.changes) {
        const auto& s=v.state;
        std::cout<<"READ id="<<v.id<<" epoch="<<v.epoch<<" seq="<<v.sequence
           <<" order="<<v.order<<" us="<<v.timestamp<<" buttons=0x"<<std::hex<<s.buttons<<std::dec
           <<" LT="<<std::fixed<<std::setprecision(3)<<s.leftTrigger<<" RT="<<s.rightTrigger
           <<" LX="<<s.leftThumbstickX<<" LY="<<s.leftThumbstickY
           <<" RX="<<s.rightThumbstickX<<" RY="<<s.rightThumbstickY<<"\n";
    }
}
void require(bool test,const char* why) {
    if(!test)throw std::runtime_error(std::string(why)+" (SDL: "+safeText(SDL_GetError())+")");
}
struct VirtualPad {
    SDL_JoystickID id=0;
    SDL_Joystick* joy=nullptr;
    unsigned mainCalls=0,triggerCalls=0;
    std::uint16_t low=0,high=0,left=0,right=0;
    VirtualPad()=default;
    VirtualPad(const VirtualPad&)=delete;
    VirtualPad& operator=(const VirtualPad&)=delete;
    void attach() {
        SDL_VirtualJoystickDesc desc;
        SDL_INIT_INTERFACE(&desc);
        desc.type=SDL_JOYSTICK_TYPE_GAMEPAD;
        desc.vendor_id=0x1234;desc.product_id=0x5678; // fixture only
        desc.naxes=static_cast<Uint16>(SDL_GAMEPAD_AXIS_COUNT);
        desc.nbuttons=15;
        desc.button_mask=(1u<<15)-1u;
        desc.axis_mask=(1u<<static_cast<unsigned>(SDL_GAMEPAD_AXIS_COUNT))-1u;
        desc.name="GameInput2SDL3 virtual fixture";
        desc.userdata=this;
        desc.Rumble=mainOutput;desc.RumbleTriggers=triggerOutput;
        id=SDL_AttachVirtualJoystick(&desc);
        require(id!=0,"attach virtual joystick");
        joy=SDL_OpenJoystick(id);
        require(joy!=nullptr,"open virtual joystick");
        require(SDL_SetJoystickVirtualAxis(joy,SDL_GAMEPAD_AXIS_LEFT_TRIGGER,SDL_JOYSTICK_AXIS_MIN),"set LT rest");
        require(SDL_SetJoystickVirtualAxis(joy,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,SDL_JOYSTICK_AXIS_MIN),"set RT rest");
    }
    void detach() {
        if(joy){SDL_CloseJoystick(joy);joy=nullptr;}
        if(id){require(SDL_DetachVirtualJoystick(id),"detach virtual joystick");id=0;}
    }
    ~VirtualPad(){
        if(joy)SDL_CloseJoystick(joy);
        if(id)SDL_DetachVirtualJoystick(id);
    }
    static bool SDLCALL mainOutput(void* p,Uint16 l,Uint16 h) {
        auto& self=*static_cast<VirtualPad*>(p);++self.mainCalls;self.low=l;self.high=h;return true;
    }
    static bool SDLCALL triggerOutput(void* p,Uint16 l,Uint16 r) {
        auto& self=*static_cast<VirtualPad*>(p);++self.triggerCalls;self.left=l;self.right=r;return true;
    }
};
void until(Backend& backend,const std::function<bool()>& condition,const char* why) {
    for(int attempt=0;attempt<100;++attempt) {
        backend.scan();
        if(condition())return;
        SDL_Delay(10);
    }
    require(false,why);
}
int selftest() {
    // All output in selftest targets IDs returned by our virtual attach,
    // never a physical controller.
    VirtualPad a,b;
    Backend backend;
    a.attach();b.attach();
    require(a.id!=b.id,"unique SDL virtual instance IDs with identical VID/PID");
    until(backend,[&]{return backend.ledger().latest(a.id)&&backend.ledger().latest(b.id);},"virtual enumeration");
    const auto epoch=backend.ledger().epoch(a.id);
    const auto oldId=a.id;
    const auto old=backend.ledger().latest(a.id);
    require(old.has_value(),"baseline retained");
    require(SDL_SetJoystickVirtualButton(a.joy,SDL_GAMEPAD_BUTTON_SOUTH,true),"press south");
    require(SDL_SetJoystickVirtualButton(a.joy,SDL_GAMEPAD_BUTTON_DPAD_UP,true),"press dpad up");
    require(SDL_SetJoystickVirtualAxis(a.joy,SDL_GAMEPAD_AXIS_LEFTX,SDL_JOYSTICK_AXIS_MIN),"set left X");
    require(SDL_SetJoystickVirtualAxis(a.joy,SDL_GAMEPAD_AXIS_LEFTY,SDL_JOYSTICK_AXIS_MAX),"set left Y");
    require(SDL_SetJoystickVirtualAxis(a.joy,SDL_GAMEPAD_AXIS_LEFT_TRIGGER,SDL_JOYSTICK_AXIS_MAX),"set left trigger");
    require(SDL_SetJoystickVirtualButton(b.joy,SDL_GAMEPAD_BUTTON_EAST,true),"press east on second");
    until(backend,[&]{
        auto x=backend.ledger().latest(a.id),y=backend.ledger().latest(b.id);
        return x&&y&&x->state.buttons==(A|Up)&&x->state.leftTrigger==1.0f&&
            x->state.leftThumbstickX==-1.0f&&x->state.leftThumbstickY==-1.0f&&
            y->state.buttons==B;
    },"SDL virtual buttons/axes/trigger and device isolation");
    const auto latest=backend.ledger().latest(a.id);
    require(latest&&latest->sequence>old->sequence&&old->state.buttons==0,"immutable retained value");
    require(backend.ledger().epoch(a.id)==epoch,"stable epoch while connected");
    const auto bMainBefore=b.mainCalls, bTriggerBefore=b.triggerCalls;
    auto r=backend.rumble(a.id,epoch,motors(.1f,.2f,.3f,.4f),500);
    require(r.main==Output::ok&&r.trigger==Output::ok,"SDL virtual four-channel rumble");
    require(a.mainCalls&&a.triggerCalls&&a.low==6554&&a.high==13107&&
            a.left==19661&&a.right==26214&&b.mainCalls==bMainBefore&&b.triggerCalls==bTriggerBefore,"independent motor values and routing");
    r=backend.rumble(a.id,epoch,{},0);
    require(r.main==Output::ok&&r.trigger==Output::ok&&a.low==0&&a.high==0&&a.left==0&&a.right==0,"explicit stop both pairs");
    require(backend.rumble(b.id,epoch,motors(.3f,0,0,0),100).main==Output::skipped,"reject wrong epoch");
    require(b.mainCalls==bMainBefore,"no output to unrelated device");
    a.detach();
    until(backend,[&]{return !backend.ledger().latest(oldId);},"observe virtual detach");
    require(backend.rumble(oldId,epoch,motors(.2f,0,0,0),100).main==Output::skipped,"reject stale identity");
    a.attach();
    require(a.id!=oldId,"reattached SDL instance new id");
    until(backend,[&]{return backend.ledger().latest(a.id).has_value();},"observe reattach");
    require(backend.ledger().epoch(a.id)!=epoch&&backend.ledger().latest(a.id)->sequence==1,"new generation");
    require(backend.ledger().latest(b.id)->state.buttons==B,"second instance retained");
    std::cout<<"SDL virtual integration PASS: mapping, two identical models, isolation, snapshots, four channels, stop, detach/reconnect\n";
    return 0;
}
int run(std::string_view mode,unsigned seconds) {
    Backend backend;
    auto first=backend.scan();
    printFrame(backend,first);
    std::cout<<"Gamepads opened="<<backend.devices().size()<<" (SDL instance ids valid only for this process)\n";
    if(mode=="--list")return first.inventoryComplete?0:2;
    if(mode=="--watch"){
        const auto deadline=Clock::now()+std::chrono::seconds(seconds);
        bool incomplete=false;
        while(Clock::now()<deadline) {
            SDL_Delay(20);
            auto f=backend.scan();printFrame(backend,f);
            incomplete|=!f.inventoryComplete;
        }return (incomplete||!first.inventoryComplete)?2:0;
    }
    // A real vibration test requires explicit invocation AND exactly one
    // accessible gamepad with a complete inventory. Never auto-select by index.
    if(!first.inventoryComplete||backend.devices().size()!=1){
        std::cerr<<"Rumble test refused: connect exactly one detected gamepad.\n";return 2;
    }
    const auto id=backend.devices().begin()->first;
    const auto epoch=backend.ledger().epoch(id);
    const std::array<Motors,4> pulses{{motors(.2f,0,0,0),motors(0,.2f,0,0),motors(0,0,.2f,0),motors(0,0,0,.2f)}};
    const std::array<const char*,4> names{{"low","high","left trigger","right trigger"}};
    bool error=false;
    for(std::size_t i=0;i<pulses.size();++i) {
        auto f=backend.scan();
        if(!f.inventoryComplete||backend.devices().size()!=1||!backend.ledger().accepts(id,epoch)){
            backend.rumble(id,epoch,{},0);std::cerr<<"Topology changed; stop test.\n";return 2;
        }
        auto result=backend.rumble(id,epoch,pulses[i],150);
        std::cout<<names[i]<<": main="<<output(result.main)<<" trigger="<<output(result.trigger)<<"\n";
        error|=result.main==Output::error||result.trigger==Output::error;
        SDL_Delay(180);result=backend.rumble(id,epoch,{},0);
        error|=result.main==Output::error||result.trigger==Output::error;
        SDL_Delay(100);
    }
    std::cout<<"Output accepted by SDL is not proof of physical motor response.\n";
    return error?2:0;
}
}
int main(int argc,char** argv) {
    std::string_view mode=argc>1?argv[1]:"--list";
    unsigned seconds=30;
    if(mode=="--help"){
        std::cout<<"gameinput2sdl3_poc --list | --watch [1..600 seconds] | --rumble-test | --selftest\n";return 0;
    }
    if(mode!="--list"&&mode!="--watch"&&mode!="--rumble-test"&&mode!="--selftest"){
        std::cerr<<"Unknown option, use --help\n";return 2;
    }
    if((mode!="--watch"&&argc>2)||argc>3)return 2;
    if(mode=="--watch"&&argc==3) {
        const std::string_view arg=argv[2];
        auto res=std::from_chars(arg.data(),arg.data()+arg.size(),seconds);
        if(res.ec!=std::errc{}||res.ptr!=arg.data()+arg.size()||seconds<1||seconds>600)return 2;
    }
    SDL_SetMainReady();
    if(!SDL_Init(SDL_INIT_GAMEPAD)){std::cerr<<"SDL_Init failed: "<<safeText(SDL_GetError())<<"\n";return 1;}
    struct Guard{~Guard(){SDL_Quit();}} guard;
    std::cout<<"GameInput2SDL3 POC 0.1.0 / SDL version "<<SDL_GetVersion()<<"\n";
    try {return mode=="--selftest"?selftest():run(mode,seconds);}
    catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}
}
