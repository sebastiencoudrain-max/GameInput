// GameInput unified 1.5: generic controllers, wheels, arcade and flight sticks (portable part).
#include "../../unified/joystick_state.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"joystick state FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(false)

using namespace unified;
namespace {
bool near(float a,float b){return std::fabs(a-b)<1e-5f;}
}

int main(){
    {   // Families and kinds.
        CHECK(familyFromSdlType(2)==JoystickFamily::wheel&&familyFromSdlType(3)==JoystickFamily::arcadeStick);
        CHECK(familyFromSdlType(4)==JoystickFamily::flightStick&&familyFromSdlType(9)==JoystickFamily::generic);
        CHECK(familyFromSdlType(0)==JoystickFamily::generic&&familyFromSdlType(-1)==JoystickFamily::generic);
        const auto wheel=boundedLayout(JoystickFamily::wheel,4,20,1);
        CHECK(joystickKinds(wheel)==(input_kind::controller|input_kind::racingWheel));
        CHECK(joystickKinds(boundedLayout(JoystickFamily::wheel,0,3,0))==input_kind::controllerButton);
        CHECK(joystickKinds(boundedLayout(JoystickFamily::arcadeStick,0,8,1))==(input_kind::controllerButton|input_kind::controllerSwitch|input_kind::arcadeStick));
        CHECK(joystickKinds(boundedLayout(JoystickFamily::flightStick,1,2,0))==(input_kind::controllerAxis|input_kind::controllerButton));
        CHECK(joystickKinds(boundedLayout(JoystickFamily::generic,2,0,0))==input_kind::controllerAxis);
        const auto big=boundedLayout(JoystickFamily::generic,99,200,-3);
        CHECK(big.axes==maxAxes&&big.buttons==maxButtons&&big.hats==0);
        CHECK(!(joystickKinds(wheel)&input_kind::gamepad));
    }
    {   // Normalisation.
        CHECK(controllerAxis(-32768)==0.0f&&controllerAxis(32767)==1.0f&&near(controllerAxis(0),0.5f));
        CHECK(signedAxis(-32768)==-1.0f&&signedAxis(32767)==1.0f&&signedAxis(0)==0.0f);
        CHECK(pedal(-32768,false)==0.0f&&pedal(32767,false)==1.0f);
        CHECK(pedal(-32768,true)==1.0f&&pedal(32767,true)==0.0f);
    }
    {   // Hat -> GameInputSwitchPosition and directions.
        const unsigned expect[16]{0,1,3,2,5,0,4,0,7,8,0,0,6,0,0,0};
        for(unsigned h=0;h<16;++h)CHECK(switchPosition(static_cast<std::uint8_t>(h))==expect[h]);
        auto d=directions(9);CHECK(d.up&&d.left&&!d.down&&!d.right);
        d=directions(6);CHECK(d.down&&d.right&&!d.up&&!d.left);
        d=directions(5);CHECK(!d.up&&!d.down&&!d.left&&!d.right);       // contradictory: centred
    }
    {   // Racing wheel mapping.
        const auto l=boundedLayout(JoystickFamily::wheel,4,12,1);
        JoystickState s{};
        s.axes={-32768,32767,-32768,0};s.hats[0]=1|2;
        auto w=racingWheel(l,s,{});
        CHECK(w.wheel==-1.0f&&w.throttle==1.0f&&w.brake==0.0f&&near(w.clutch,0.5f)&&w.handbrake==0.0f&&w.gear==0);
        CHECK(w.buttons==(0x10u|0x80u));
        w=racingWheel(l,s,{true});
        CHECK(w.throttle==0.0f&&w.brake==1.0f);
        const auto twoAxes=boundedLayout(JoystickFamily::wheel,2,0,0);
        w=racingWheel(twoAxes,s,{});
        CHECK(w.brake==0.0f&&w.clutch==0.0f&&w.buttons==0);
        const auto rest=restState(l,{});
        w=racingWheel(l,rest,{});
        CHECK(w.wheel==0.0f&&w.throttle==0.0f&&w.brake==0.0f&&w.clutch==0.0f&&w.buttons==0);
        w=racingWheel(l,restState(l,{true}),{true});
        CHECK(w.throttle==0.0f&&w.brake==0.0f&&w.clutch==0.0f);
        CHECK(restState(boundedLayout(JoystickFamily::generic,4,0,0),{})==JoystickState{});
    }
    {   // Flight and arcade sticks.
        const auto l=boundedLayout(JoystickFamily::flightStick,4,6,1);
        JoystickState s{};s.axes={32767,-32768,0,-32768};s.buttons=0x3;s.hats[0]=8;
        const auto f=flightStick(l,s);
        CHECK(f.roll==1.0f&&f.pitch==-1.0f&&f.yaw==0.0f&&f.throttle==0.0f&&f.hat==7&&f.buttons==0xcu);
        const auto a=boundedLayout(JoystickFamily::arcadeStick,0,8,1);
        JoystickState t{};t.buttons=0b100101u;t.hats[0]=4;
        CHECK(arcadeStick(a,t)==(0x8u|0x40u|0x100u|0x800u));
        t.buttons=0xffu;CHECK((arcadeStick(a,t)&0xfc0u)==0xfc0u);   // only six action buttons
    }
    {   // Equality drives change detection.
        JoystickState a{},b{};CHECK(a==b);
        b.buttons=1ull<<63;CHECK(a!=b);
        b=a;b.hats[3]=1;CHECK(a!=b);
        b=a;b.axes[15]=1;CHECK(a!=b);
    }
    std::puts("joystick state PASS");
    return 0;
}
