// GameInput unified 1.5: force feedback mapping to SDL haptic units (portable part).
#include "../../unified/force_feedback.hpp"
#include <cstdio>
#include <cstdlib>
#include <limits>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"force feedback FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(false)

using namespace unified::ffb;

int main(){
    {   // Capability mask and families.
        const auto mask=bit(Kind::constant)|bit(Kind::spring)|bit(Kind::sine);
        CHECK(supported(mask,Kind::constant)&&supported(mask,Kind::spring)&&supported(mask,Kind::sine));
        CHECK(!supported(mask,Kind::ramp)&&!supported(mask,Kind::count)&&!supported(~0u,Kind::count));
        CHECK(isCondition(Kind::spring)&&isCondition(Kind::inertia)&&!isCondition(Kind::ramp));
        CHECK(isPeriodic(Kind::sine)&&isPeriodic(Kind::sawtoothDown)&&!isPeriodic(Kind::spring)&&!isPeriodic(Kind::constant));
    }
    {   // Unit conversions, clamping and NaN.
        CHECK(signed16(1.0f)==32767&&signed16(-1.0f)==-32767&&signed16(0.0f)==0&&signed16(2.0f)==32767&&signed16(-5.0f)==-32767);
        CHECK(signed16(std::numeric_limits<float>::quiet_NaN())==0);
        CHECK(unsigned15(1.0f)==32767&&unsigned15(-1.0f)==0&&unsigned16(1.0f)==65535&&unsigned16(0.5f)==32768);
        CHECK(millis16(0)==0&&millis16(1499)==1&&millis16(1500)==2&&millis16(100000000ull)==65535);
        Magnitude m;m.linearX=0.25f;m.linearY=-0.5f;
        CHECK(component(m,axisLinearX)==0.25f&&component(m,axisLinearY)==-0.5f&&component(m,axisLinearX|axisLinearY)==0.25f&&component(m,0)==0.0f);
    }
    {   // Constant force with envelope and effect gain.
        Params p;p.kind=Kind::constant;
        p.envelope={100000,800000,100000,0.5f,1.0f,0.0f,3,0};
        p.magnitude.linearX=-0.5f;
        auto s=toSpec(p,1.0f,axisLinearX);
        CHECK(!s.infinite&&s.lengthMs==1000&&s.iterations==3&&s.level==-16384);
        CHECK(s.attackMs==100&&s.fadeMs==100&&s.attackLevel==8192&&s.fadeLevel==0);
        s=toSpec(p,0.5f,axisLinearX);
        CHECK(s.level==-8192&&s.attackLevel==4096);
        p.envelope.playCount=0;CHECK(toSpec(p,1.0f,axisLinearX).iterations==1);       // 0 plays once
        CHECK(toSpec(p,1.0f,axisLinearY).level==0);                                   // motor axis without force
        CHECK(toSpec(p,2.0f,axisLinearX).level==-16384);                              // gain clamped to 1
    }
    {   // Ramp.
        Params p;p.kind=Kind::ramp;p.envelope={0,500000,0,0,1.0f,0,1,0};
        p.magnitude.linearX=-1.0f;p.end.linearX=1.0f;
        const auto s=toSpec(p,1.0f,axisLinearX);
        CHECK(s.lengthMs==500&&s.startLevel==-32767&&s.endLevel==32767);
    }
    {   // Periodic waves.
        Params p;p.kind=Kind::sine;p.envelope={0,2000000,0,0,0.5f,0,1,0};
        p.magnitude.linearX=1.0f;p.frequency=4.0f;p.phase=0.25f;p.bias=-0.1f;
        auto s=toSpec(p,1.0f,axisLinearX);
        CHECK(s.periodMs==250&&s.magnitude==16384&&s.phase==9000&&s.offset==-3277&&s.lengthMs==2000);
        p.frequency=0.0f;CHECK(toSpec(p,1.0f,axisLinearX).periodMs==1000);
        p.frequency=5000.0f;CHECK(toSpec(p,1.0f,axisLinearX).periodMs==1);
        p.frequency=0.001f;CHECK(toSpec(p,1.0f,axisLinearX).periodMs==65535);
        p.frequency=std::numeric_limits<float>::infinity();CHECK(toSpec(p,1.0f,axisLinearX).periodMs==1000);
        p.frequency=1.0f;p.phase=1.0f;CHECK(toSpec(p,1.0f,axisLinearX).phase==0);
        p.phase=-3.0f;CHECK(toSpec(p,1.0f,axisLinearX).phase==0);
    }
    {   // Conditions run until stopped.
        Params p;p.kind=Kind::spring;
        p.positiveCoefficient=0.5f;p.negativeCoefficient=-0.25f;p.maxPositiveMagnitude=1.0f;p.maxNegativeMagnitude=0.5f;
        p.deadZone=0.1f;p.conditionBias=-0.5f;
        const auto s=toSpec(p,1.0f,axisLinearX);
        CHECK(s.infinite&&s.iterations==1&&s.rightCoeff==16384&&s.leftCoeff==-8192);
        CHECK(s.rightSat==65535&&s.leftSat==32768&&s.deadband==6554&&s.center==-16384);
        CHECK(toSpec(p,0.0f,axisLinearX).rightCoeff==0&&toSpec(p,0.0f,axisLinearX).deadband==6554);
    }
    {   // Timing.
        Spec s;s.lengthMs=100;s.iterations=2;
        CHECK(!finished(s,1000,1000)&&!finished(s,1000,200999)&&finished(s,1000,201000));
        CHECK(!finished(s,5000,1000));                                                // clock before start
        Spec huge;huge.lengthMs=0xfffffffeu;huge.iterations=0xffffffffu;
        CHECK(!finished(huge,0,~0ull-1));                                             // saturated, no wrap-around
        s.infinite=true;CHECK(!finished(s,0,~0ull));
    }
    {   // Saturating unit conversion, SDL infinity sentinel, unsupported delay.
        Params p;p.kind=Kind::constant;p.envelope={UINT64_MAX,UINT64_MAX,UINT64_MAX,0,1.0f,0,0xffffffffu,0};
        auto s=toSpec(p,1.0f,axisLinearX);
        CHECK(s.lengthMs==0xfffffffeu&&s.attackMs==65535&&s.fadeMs==65535&&s.iterations==0xfffffffeu);
        CHECK(millis16(UINT64_MAX)==65535&&roundedMillis(UINT64_MAX)==UINT64_MAX/1000u+1u);
        CHECK(supportsTiming(p));p.envelope.repeatDelayUs=1;CHECK(supportsTiming(p));CHECK(toSpec(p,1.0f,axisLinearX).repeatDelayUs==1);
        p.envelope.playCount=1;CHECK(supportsTiming(p)&&toSpec(p,1.0f,axisLinearX).repeatDelayUs==0);p.envelope.playCount=2;CHECK(supportsTiming(p));
        Params empty;empty.envelope.playCount=2;empty.envelope.repeatDelayUs=1;CHECK(!supportsTiming(empty));
        p.envelope.repeatDelayUs=0;CHECK(supportsTiming(p));
    }
    std::puts("force feedback PASS");
    return 0;
}
