// 1.5: generic controllers, racing wheels, arcade and flight sticks read as
// SDL3 joysticks (devices SDL does not map as gamepads). Portable part: value
// types, GameInput normalisation and the heuristic per-family mapping. No SDL,
// Windows or COM dependency; the SDL provider lives in the facade.
#pragma once
#include <array>
#include <cstdint>
#include <cstddef>

namespace unified {

// GameInputKind values used by this runtime.
namespace input_kind {
constexpr std::uint32_t controllerAxis=0x2u,controllerButton=0x4u,controllerSwitch=0x8u,controller=0xeu;
constexpr std::uint32_t sensors=0x40u,arcadeStick=0x10000u,flightStick=0x20000u,gamepad=0x40000u,racingWheel=0x80000u;
}

enum class JoystickFamily : std::uint8_t { generic, wheel, arcadeStick, flightStick };
// SDL_JoystickType: UNKNOWN 0, GAMEPAD 1, WHEEL 2, ARCADE_STICK 3,
// FLIGHT_STICK 4, DANCE_PAD 5, GUITAR 6, DRUM_KIT 7, ARCADE_PAD 8, THROTTLE 9.
inline JoystickFamily familyFromSdlType(int type) noexcept {
    switch(type){
    case 2:return JoystickFamily::wheel;
    case 3:return JoystickFamily::arcadeStick;
    case 4:return JoystickFamily::flightStick;
    default:return JoystickFamily::generic;
    }
}
inline const char* familyName(JoystickFamily f) noexcept {
    switch(f){
    case JoystickFamily::wheel:return "wheel";
    case JoystickFamily::arcadeStick:return "arcade_stick";
    case JoystickFamily::flightStick:return "flight_stick";
    default:return "generic";
    }
}

constexpr std::size_t maxAxes=16,maxButtons=64,maxHats=4;
struct JoystickLayout {
    JoystickFamily family=JoystickFamily::generic;
    std::uint8_t axes=0,buttons=0,hats=0;
};
inline JoystickLayout boundedLayout(JoystickFamily family,int axes,int buttons,int hats) noexcept {
    const auto clamp=[](int v,std::size_t max){return static_cast<std::uint8_t>(v<0?0:(static_cast<std::size_t>(v)>max?max:static_cast<std::size_t>(v)));};
    return {family,clamp(axes,maxAxes),clamp(buttons,maxButtons),clamp(hats,maxHats)};
}
// GameInputKind bits a device of this layout reports.
inline std::uint32_t joystickKinds(const JoystickLayout& l) noexcept {
    std::uint32_t k=0;
    if(l.axes)k|=input_kind::controllerAxis;
    if(l.buttons)k|=input_kind::controllerButton;
    if(l.hats)k|=input_kind::controllerSwitch;
    switch(l.family){
    case JoystickFamily::wheel:if(l.axes)k|=input_kind::racingWheel;break;
    case JoystickFamily::arcadeStick:k|=input_kind::arcadeStick;break;
    case JoystickFamily::flightStick:if(l.axes>=2)k|=input_kind::flightStick;break;
    default:break;
    }
    return k;
}

// Raw SDL values: axes -32768..32767, button bit per index, SDL_HAT_* masks.
struct JoystickState {
    std::array<std::int16_t,maxAxes> axes{};
    std::uint64_t buttons=0;
    std::array<std::uint8_t,maxHats> hats{};
    bool operator==(const JoystickState& o) const noexcept {return axes==o.axes&&buttons==o.buttons&&hats==o.hats;}
    bool operator!=(const JoystickState& o) const noexcept {return !(*this==o);}
};
struct WheelOptions {bool invertPedals=false;};

// GameInput controller axes are normalised to 0..1.
inline float controllerAxis(std::int16_t raw) noexcept {
    return static_cast<float>((static_cast<double>(raw)+32768.0)/65535.0);
}
// Symmetric -1..1 (wheel, stick), zero kept exact.
inline float signedAxis(std::int16_t raw) noexcept {
    return raw<0?static_cast<float>(raw)/32768.0f:static_cast<float>(raw)/32767.0f;
}
inline float pedal(std::int16_t raw,bool invert) noexcept {
    const float v=controllerAxis(raw);
    return invert?1.0f-v:v;
}
// SDL_HAT_UP 1, RIGHT 2, DOWN 4, LEFT 8 -> GameInputSwitchPosition
// (Center 0, Up 1, UpRight 2, Right 3, DownRight 4, Down 5, DownLeft 6,
// Left 7, UpLeft 8). Contradictory masks read as centered.
inline std::uint32_t switchPosition(std::uint8_t hat) noexcept {
    switch(hat&0x0fu){
    case 1:return 1;case 3:return 2;case 2:return 3;case 6:return 4;
    case 4:return 5;case 12:return 6;case 8:return 7;case 9:return 8;
    default:return 0;
    }
}
struct Directions {bool up,down,left,right;};
inline Directions directions(std::uint8_t hat) noexcept {
    const auto p=switchPosition(hat);
    return {p==1||p==2||p==8,p==4||p==5||p==6,p==6||p==7||p==8,p==2||p==3||p==4};
}

// Heuristic family mappings (documented in unified/README.md): SDL does not
// name joystick axes, so the first axes are taken in the conventional order.
// Every element stays available through the generic ControllerAxis/Button/
// Switch readings, which games with their own binding screens use.
struct WheelValues {std::uint32_t buttons;std::int32_t gear;float wheel,throttle,brake,clutch,handbrake;};
inline WheelValues racingWheel(const JoystickLayout& l,const JoystickState& s,WheelOptions o) noexcept {
    WheelValues w{0,0,0.0f,0.0f,0.0f,0.0f,0.0f};
    if(l.axes>0)w.wheel=signedAxis(s.axes[0]);
    if(l.axes>1)w.throttle=pedal(s.axes[1],o.invertPedals);
    if(l.axes>2)w.brake=pedal(s.axes[2],o.invertPedals);
    if(l.axes>3)w.clutch=pedal(s.axes[3],o.invertPedals);
    if(l.hats){
        const auto d=directions(s.hats[0]);
        w.buttons|=(d.up?0x10u:0u)|(d.down?0x20u:0u)|(d.left?0x40u:0u)|(d.right?0x80u:0u);
    }
    return w;
}
struct FlightValues {std::uint32_t buttons,hat;float roll,pitch,yaw,throttle;};
inline FlightValues flightStick(const JoystickLayout& l,const JoystickState& s) noexcept {
    FlightValues f{0,0,0.0f,0.0f,0.0f,0.0f};
    if(l.axes>0)f.roll=signedAxis(s.axes[0]);
    if(l.axes>1)f.pitch=signedAxis(s.axes[1]);
    if(l.axes>2)f.yaw=signedAxis(s.axes[2]);
    if(l.axes>3)f.throttle=controllerAxis(s.axes[3]);
    if(l.hats)f.hat=switchPosition(s.hats[0]);
    if(l.buttons>0&&(s.buttons&1u))f.buttons|=0x4u;  // fire primary
    if(l.buttons>1&&(s.buttons&2u))f.buttons|=0x8u;  // fire secondary
    return f;
}
inline std::uint32_t arcadeStick(const JoystickLayout& l,const JoystickState& s) noexcept {
    std::uint32_t b=0;
    if(l.hats){
        const auto d=directions(s.hats[0]);
        b|=(d.up?0x4u:0u)|(d.down?0x8u:0u)|(d.left?0x10u:0u)|(d.right?0x20u:0u);
    }
    for(unsigned i=0;i<6&&i<l.buttons;++i)if(s.buttons&(1ull<<i))b|=0x40u<<i; // action 1..6
    return b;
}
// Rest state presented while focus-suppressed: centred axes and wheel,
// released pedals, no buttons, centred switches.
inline JoystickState restState(const JoystickLayout& l,WheelOptions o) noexcept {
    JoystickState s{};
    if(l.family==JoystickFamily::wheel)
        for(std::size_t i=1;i<4&&i<l.axes;++i)s.axes[i]=o.invertPedals?static_cast<std::int16_t>(32767):static_cast<std::int16_t>(-32768);
    return s;
}

} // namespace unified
