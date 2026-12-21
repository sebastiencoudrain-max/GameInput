// 1.5: GameInput force feedback effects mapped to SDL3 haptic effects.
// Portable part: a copy of GameInputForceFeedbackParams in plain types, the
// conversion to SDL haptic units and the effect timing. No SDL, Windows or COM
// dependency; the facade copies the SDK structures in and the result out.
#pragma once
#include <cmath>
#include <cstdint>

namespace unified {
namespace ffb {

// GameInputForceFeedbackEffectKind.
enum class Kind : std::uint32_t {constant=0,ramp,sine,square,triangle,sawtoothUp,sawtoothDown,spring,friction,damper,inertia,count};
// GameInputFeedbackAxes bits used by this runtime.
constexpr std::uint32_t axisLinearX=0x1u,axisLinearY=0x2u;
// GameInputFeedbackEffectState.
enum class State : std::int32_t {stopped=0,running=1,paused=2};

struct Envelope {std::uint64_t attackUs=0,sustainUs=0,releaseUs=0;float attackGain=0,sustainGain=0,releaseGain=0;std::uint32_t playCount=0;std::uint64_t repeatDelayUs=0;};
struct Magnitude {float linearX=0,linearY=0,linearZ=0,angularX=0,angularY=0,angularZ=0,normal=0;};
struct Params {
    Kind kind=Kind::constant;
    Envelope envelope;            // constant, ramp, periodic
    Magnitude magnitude;          // constant, periodic, condition; ramp start
    Magnitude end;                // ramp end
    float frequency=0,phase=0,bias=0;                                   // periodic (bias: offset)
    float positiveCoefficient=0,negativeCoefficient=0,maxPositiveMagnitude=0,maxNegativeMagnitude=0,deadZone=0,conditionBias=0; // condition
};

// Effect kinds an SDL haptic device can play (SDL_GetHapticFeatures bits are
// translated by the facade into this mask, bit = 1 << Kind).
constexpr std::uint32_t bit(Kind k) noexcept {return 1u<<static_cast<std::uint32_t>(k);}
inline bool supported(std::uint32_t kinds,Kind k) noexcept {return k<Kind::count&&(kinds&bit(k));}
inline bool isCondition(Kind k) noexcept {return k==Kind::spring||k==Kind::friction||k==Kind::damper||k==Kind::inertia;}
inline bool isPeriodic(Kind k) noexcept {return k>=Kind::sine&&k<=Kind::sawtoothDown;}


// SDL haptic description in SDL units (filled into SDL_HapticEffect by the facade).
struct Spec {
    Kind kind=Kind::constant;
    bool infinite=false;           // SDL_HAPTIC_INFINITY length (condition effects)
    std::uint32_t lengthMs=0;
    std::uint32_t iterations=1;
    std::uint64_t repeatDelayUs=0; // owner-scheduled only, not an SDL field
    std::int16_t level=0,startLevel=0,endLevel=0;              // constant / ramp
    std::uint16_t periodMs=0;std::int16_t magnitude=0,offset=0;std::uint16_t phase=0; // periodic
    std::uint16_t attackMs=0,attackLevel=0,fadeMs=0,fadeLevel=0;                      // envelope
    std::uint16_t rightSat=0,leftSat=0;std::int16_t rightCoeff=0,leftCoeff=0;std::uint16_t deadband=0;std::int16_t center=0; // condition
};

inline float clampf(float v,float lo,float hi) noexcept {return std::isnan(v)?0.0f:(v<lo?lo:(v>hi?hi:v));}
inline std::int16_t signed16(float v) noexcept {return static_cast<std::int16_t>(std::lround(clampf(v,-1.0f,1.0f)*32767.0f));}
inline std::uint16_t unsigned15(float v) noexcept {return static_cast<std::uint16_t>(std::lround(clampf(v,0.0f,1.0f)*32767.0f));}
inline std::uint16_t unsigned16(float v) noexcept {return static_cast<std::uint16_t>(std::lround(clampf(v,0.0f,1.0f)*65535.0f));}
inline std::uint64_t saturatingAdd(std::uint64_t a,std::uint64_t b) noexcept {return b>UINT64_MAX-a?UINT64_MAX:a+b;}
inline std::uint64_t roundedMillis(std::uint64_t us) noexcept {return us/1000u+(us%1000u>=500u?1u:0u);}
// A delayed sequence must have a representable nonzero SDL duration.
inline bool supportsTiming(const Params& p) noexcept {
    if(isCondition(p.kind)||p.envelope.playCount<=1||p.envelope.repeatDelayUs==0)return true;
    const auto& e=p.envelope;
    return roundedMillis(saturatingAdd(saturatingAdd(e.attackUs,e.sustainUs),e.releaseUs))>0;
}
inline std::uint16_t millis16(std::uint64_t us) noexcept {const auto ms=roundedMillis(us);return static_cast<std::uint16_t>(ms>65535u?65535u:ms);}
// The magnitude component driven by a one- or two-axis device: the first
// supported linear axis (a wheel's single motor uses LinearX).
inline float component(const Magnitude& m,std::uint32_t axes) noexcept {
    if(axes&axisLinearX)return m.linearX;
    if(axes&axisLinearY)return m.linearY;
    return 0.0f;
}

// effectGain (IGameInputForceFeedbackEffect::SetGain, 0..1) scales every level.
inline Spec toSpec(const Params& p,float effectGain,std::uint32_t axes) noexcept {
    Spec s;s.kind=p.kind;
    const float gain=clampf(effectGain,0.0f,1.0f);
    if(isCondition(p.kind)){
        // Conditions run until stopped; the device's own axis position drives them.
        s.infinite=true;s.iterations=1;
        s.rightSat=unsigned16(p.maxPositiveMagnitude*gain);
        s.leftSat=unsigned16(p.maxNegativeMagnitude*gain);
        s.rightCoeff=signed16(p.positiveCoefficient*gain);
        s.leftCoeff=signed16(p.negativeCoefficient*gain);
        s.deadband=unsigned16(p.deadZone);
        s.center=signed16(p.conditionBias);
        return s;
    }
    const auto& e=p.envelope;
    const auto total=saturatingAdd(saturatingAdd(e.attackUs,e.sustainUs),e.releaseUs);
    const auto ms=roundedMillis(total);
    s.lengthMs=static_cast<std::uint32_t>(ms>0xfffffffeu?0xfffffffeu:ms);
    s.iterations=e.playCount==0?1u:(e.playCount==0xffffffffu?0xfffffffeu:e.playCount); // never SDL_HAPTIC_INFINITY
    s.repeatDelayUs=s.iterations>1?e.repeatDelayUs:0;
    const float value=component(p.magnitude,axes);
    const float peak=std::fabs(value)*gain;
    s.attackMs=millis16(e.attackUs);s.fadeMs=millis16(e.releaseUs);
    s.attackLevel=unsigned15(peak*e.attackGain);s.fadeLevel=unsigned15(peak*e.releaseGain);
    const float sustain=e.sustainGain*gain;
    switch(p.kind){
    case Kind::constant:s.level=signed16(value*sustain);break;
    case Kind::ramp:s.startLevel=signed16(value*sustain);s.endLevel=signed16(component(p.end,axes)*sustain);break;
    default:{ // periodic
        const float f=p.frequency>0.0f&&std::isfinite(p.frequency)?p.frequency:0.0f;
        // No frequency: one cycle per second. Bounded to SDL's 1..65535 ms.
        const double period=f>0.0f?1000.0/f:1000.0;
        s.periodMs=static_cast<std::uint16_t>(period<1.0?1L:(period>65535.0?65535L:std::lround(period)));
        s.magnitude=signed16(value*sustain);
        s.offset=signed16(p.bias*gain);
        // GameInput phase is a fraction of the cycle; SDL uses 1/100 degree.
        float phase=clampf(p.phase,0.0f,1.0f);if(phase>=1.0f)phase=0.0f;
        s.phase=static_cast<std::uint16_t>(std::lround(phase*36000.0f)%36000);
        break;}
    }
    return s;
}

// Running time of a finite effect, for GetState without asking the device.
inline bool finished(const Spec& s,std::uint64_t startedUs,std::uint64_t nowUs) noexcept {
    if(s.infinite)return false;
    // Saturating: playCount comes from the game.
    const std::uint64_t once=static_cast<std::uint64_t>(s.lengthMs)*1000u;
    const std::uint64_t duration=s.iterations&&once>UINT64_MAX/s.iterations?UINT64_MAX:once*s.iterations;
    return nowUs>=startedUs&&nowUs-startedUs>=duration;
}

} // namespace ffb
} // namespace unified
