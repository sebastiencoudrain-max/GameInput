// GameInput unified 1.2: analogThreshold filter for reading callbacks.
#include "../../unified/reading_threshold.hpp"
#include "../../backends/sdl3/sdl3_poc/core.hpp"
#include <cstdio>
#include <cstdlib>
#include <limits>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"reading threshold FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(false)

using unified::ReadingThresholdFilter;
using unified::readingThreshold;
using gi_sdl::State;

int main(){
    // Normalisation: invalid thresholds never fail registration.
    CHECK(readingThreshold(0.25f)==0.25f);
    CHECK(readingThreshold(0.0f)==0.0f&&readingThreshold(-0.5f)==0.0f);
    CHECK(readingThreshold(std::numeric_limits<float>::quiet_NaN())==0.0f);
    CHECK(readingThreshold(std::numeric_limits<float>::infinity())==std::numeric_limits<float>::infinity());

    {   // Threshold 0: 1.1 behaviour, every reading, nothing tracked.
        ReadingThresholdFilter<State> f(0.0f);
        State s{};CHECK(!f.active());
        for(int i=0;i<5;++i)CHECK(f.admit(1,s));
        CHECK(f.tracked()==0);
    }
    {   // First reading per generation always delivered; buttons always count.
        ReadingThresholdFilter<State> f(0.2f);
        State s{};CHECK(f.active()&&f.admit(1,s));
        CHECK(!f.admit(1,s));                         // identical
        s.buttons=4;CHECK(f.admit(1,s));              // digital change
        s.buttons=0;CHECK(f.admit(1,s));              // release too
        CHECK(f.admit(2,s));                          // another generation starts fresh
        CHECK(f.tracked()==2);
        f.forget(2);CHECK(f.tracked()==1&&f.admit(2,s));
    }
    {   // Strictly greater than the threshold, against the last DELIVERED value.
        ReadingThresholdFilter<State> f(0.25f);
        State s{};CHECK(f.admit(7,s));
        s.leftThumbstickX=0.25f;CHECK(!f.admit(7,s)); // equal: not enough
        s.leftThumbstickX=0.20f;CHECK(!f.admit(7,s));
        s.leftThumbstickX=0.26f;CHECK(f.admit(7,s));  // drift accumulated past 0.25
        s.leftThumbstickX=0.40f;CHECK(!f.admit(7,s)); // 0.14 since last delivery
        s.leftThumbstickX=0.52f;CHECK(f.admit(7,s));
        s.leftThumbstickX=0.30f;CHECK(!f.admit(7,s)); // -0.22
        s.leftThumbstickX=0.20f;CHECK(f.admit(7,s));  // -0.32: negative moves count
    }
    {   // Every analog axis is watched independently.
        float State::* axes[]={&State::leftTrigger,&State::rightTrigger,&State::leftThumbstickX,
            &State::leftThumbstickY,&State::rightThumbstickX,&State::rightThumbstickY};
        for(auto axis:axes){
            ReadingThresholdFilter<State> f(0.1f);State s{};CHECK(f.admit(1,s));
            s.*axis=0.05f;CHECK(!f.admit(1,s));
            s.*axis=0.15f;CHECK(f.admit(1,s));
        }
    }
    {   // +infinity: digital changes only.
        ReadingThresholdFilter<State> f(std::numeric_limits<float>::infinity());
        State s{};CHECK(f.admit(1,s));
        s.leftTrigger=1.0f;s.rightThumbstickY=-1.0f;CHECK(!f.admit(1,s));
        s.buttons=1;CHECK(f.admit(1,s));
    }
    std::puts("reading threshold tests OK");
}
