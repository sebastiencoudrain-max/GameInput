#define SDL_MAIN_HANDLED
#include <SDL3/SDL_main.h>
#include "../../unified/xinput_backend.hpp"
#include "../../backends/sdl3/sdl3_poc/sdl_port.hpp"
#include <cstdlib>
#include <iostream>
using namespace gameinput_backend;
using namespace unified;
namespace {
void require(bool b,const char* why){if(!b){std::cerr<<"FAIL "<<why<<"\n";std::exit(1);}}
class FixtureXInput final:public XInputTransport {
public:
    SampleStatus read(unsigned slot,XInputSample& s)noexcept override{
        if(slot)return SampleStatus::disconnected;
        s.buttons=0x1000;s.lx=-32768;s.ly=-32768;s.lt=255;return SampleStatus::connected;
    }
    bool outputAvailable()const noexcept override{return false;}
    bool set(unsigned,std::uint16_t,std::uint16_t)noexcept override{return false;}
    std::uint64_t micros()noexcept override{return 1;}
};
// Only compare known virtual devices. No hardware commands.
std::optional<Lease> find(InputSession& session,std::uint32_t id){
    auto r=session.poll();
    for(const auto& c:r.batch.controllers)if(c.connection.id==id)return session.lease(c.connection);
    return std::nullopt;
}
}
int main(){
    SDL_SetMainReady();
    require(SDL_Init(SDL_INIT_GAMEPAD),"SDL init");
    SDL_VirtualJoystickDesc desc;SDL_INIT_INTERFACE(&desc);
    desc.type=SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes=static_cast<Uint16>(SDL_GAMEPAD_AXIS_COUNT);
    desc.nbuttons=15;desc.button_mask=(1u<<15)-1u;
    desc.axis_mask=(1u<<static_cast<unsigned>(SDL_GAMEPAD_AXIS_COUNT))-1u;
    desc.name="Unified beta virtual fixture";
    auto id=SDL_AttachVirtualJoystick(&desc);require(id!=0,"attach");
    auto* joy=SDL_OpenJoystick(id);require(joy!=nullptr,"open");
    require(SDL_SetJoystickVirtualAxis(joy,SDL_GAMEPAD_AXIS_LEFT_TRIGGER,SDL_JOYSTICK_AXIS_MIN),"LT rest");
    require(SDL_SetJoystickVirtualAxis(joy,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,SDL_JOYSTICK_AXIS_MIN),"RT rest");
    {
        FixtureXInput fake;XInputBackend x(fake);
        Backend native;SdlPort sdl(native);
        // Same contract and consumer for both implementations.
        InputBackend& first=x;InputBackend& second=sdl;
        InputSession xs(first),ss(second);
        auto xl=find(xs,1);require(xl.has_value(),"XInput lease");
        auto xv=xs.read(*xl);require(xv.snapshot.has_value(),"XInput read");
        std::optional<Lease> sl;
        for(unsigned tries=0;tries<100&&!sl;++tries){
            sl=find(ss,id);SDL_Delay(10);
        }
        require(sl.has_value(),"SDL virtual enumeration before stimulation");
        require(SDL_SetJoystickVirtualButton(joy,SDL_GAMEPAD_BUTTON_SOUTH,true),"south");
        require(SDL_SetJoystickVirtualAxis(joy,SDL_GAMEPAD_AXIS_LEFTX,SDL_JOYSTICK_AXIS_MIN),"LX");
        require(SDL_SetJoystickVirtualAxis(joy,SDL_GAMEPAD_AXIS_LEFTY,SDL_JOYSTICK_AXIS_MAX),"LY down");
        require(SDL_SetJoystickVirtualAxis(joy,SDL_GAMEPAD_AXIS_RIGHTX,0),"RX neutral");
        require(SDL_SetJoystickVirtualAxis(joy,SDL_GAMEPAD_AXIS_RIGHTY,0),"RY neutral");
        require(SDL_SetJoystickVirtualAxis(joy,SDL_GAMEPAD_AXIS_LEFT_TRIGGER,SDL_JOYSTICK_AXIS_MAX),"LT");
        require(SDL_SetJoystickVirtualAxis(joy,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,SDL_JOYSTICK_AXIS_MIN),"RT rest");
        std::optional<Snapshot> sv;
        for(unsigned tries=0;tries<100;++tries){
            ss.poll();sv=ss.read(*sl).snapshot;
            if(sv&&equal(sv->state,xv.snapshot->state))break;
            SDL_Delay(10);
        }
        if(sv&&!equal(sv->state,xv.snapshot->state)){
            const auto print=[](const char* label,const State& v){
                std::cerr<<label<<" buttons="<<v.buttons<<" LT="<<v.leftTrigger<<" RT="<<v.rightTrigger
                    <<" LX="<<v.leftThumbstickX<<" LY="<<v.leftThumbstickY
                    <<" RX="<<v.rightThumbstickX<<" RY="<<v.rightThumbstickY<<"\n";
            };
            print("SDL",sv->state);print("XInput",xv.snapshot->state);
        }
        require(sv.has_value()&&equal(sv->state,xv.snapshot->state),"cross-backend mapped values");
        require(xs.read(*sl).access==Access::stale&&ss.read(*xl).access==Access::stale,"sessions isolate backend identity");
        require(xs.close()==Access::ok&&ss.close()==Access::ok,"close both owners");
    }
    SDL_CloseJoystick(joy);require(SDL_DetachVirtualJoystick(id),"detach");
    SDL_Quit();
    std::cout<<"Unified XInput/SDL3 value boundary PASS\n";
}
