// GameInput unified 1.5: system buttons, battery and motion (portable part).
#include "../../unified/device_extras.hpp"
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"device extras FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(false)

using namespace unified;
namespace {
std::vector<std::string> lines;
void emit(const char* fmt,...) {
    char buffer[512]{};
    va_list args;va_start(args,fmt);const int n=std::vsnprintf(buffer,sizeof(buffer),fmt,args);va_end(args);
    CHECK(n>0&&static_cast<std::size_t>(n)<sizeof(buffer));
    lines.emplace_back(buffer);
}
bool near(float a,float b){return std::fabs(a-b)<1e-6f;}
}

int main(){
    {   // Battery: XInput levels, SDL power states, packing and v0 fields.
        CHECK(fromXInputBattery(false,2,3)==BatteryInfo{});
        CHECK(fromXInputBattery(true,0,3)==BatteryInfo{});                       // disconnected
        CHECK(fromXInputBattery(true,0xff,3)==BatteryInfo{});                    // unknown type
        CHECK((fromXInputBattery(true,1,0)==BatteryInfo{BatteryStatus::notPresent,-1})); // wired
        CHECK((fromXInputBattery(true,2,0)==BatteryInfo{BatteryStatus::discharging,5}));
        CHECK((fromXInputBattery(true,3,2)==BatteryInfo{BatteryStatus::discharging,65}));
        CHECK((fromXInputBattery(true,2,3)==BatteryInfo{BatteryStatus::discharging,100}));
        CHECK((fromXInputBattery(true,2,9)==BatteryInfo{BatteryStatus::discharging,-1}));
        CHECK(fromSdlPower(-1,50)==BatteryInfo{});
        CHECK(fromSdlPower(0,50)==BatteryInfo{});
        CHECK((fromSdlPower(1,42)==BatteryInfo{BatteryStatus::discharging,42}));
        CHECK((fromSdlPower(1,-1)==BatteryInfo{BatteryStatus::discharging,-1}));
        CHECK((fromSdlPower(1,140)==BatteryInfo{BatteryStatus::discharging,-1}));
        CHECK((fromSdlPower(2,80)==BatteryInfo{BatteryStatus::notPresent,-1}));
        CHECK((fromSdlPower(3,70)==BatteryInfo{BatteryStatus::charging,70}));
        CHECK((fromSdlPower(4,-1)==BatteryInfo{BatteryStatus::idle,100}));
        for(auto s:{BatteryStatus::unknown,BatteryStatus::notPresent,BatteryStatus::discharging,BatteryStatus::idle,BatteryStatus::charging})
            for(int p:{-1,0,1,50,99,100}){
                const BatteryInfo b{s,p};
                CHECK(unpackBattery(packBattery(b))==b);
            }
        CHECK(unpackBattery(0)==BatteryInfo{});                                  // zero-initialized atomic reads as unknown
        auto f=batteryFields({BatteryStatus::discharging,65});
        CHECK(near(f.remainingCapacity,0.65f)&&near(f.fullChargeCapacity,1.0f)&&f.chargeRate==0.0f&&f.status==1);
        f=batteryFields({BatteryStatus::notPresent,-1});
        CHECK(f.remainingCapacity==0.0f&&f.fullChargeCapacity==0.0f&&f.status==0);
        f=batteryFields({});
        CHECK(f.fullChargeCapacity==0.0f&&f.status==-1);
        f=batteryFields({BatteryStatus::charging,-1});
        CHECK(f.fullChargeCapacity==0.0f&&f.status==3);
    }
    {   // Motion: units and capability bits.
        const float a[3]{9.80665f,-19.6133f,0.0f},g[3]{0.5f,-1.0f,2.0f};
        auto m=fromSdlSensors(true,a,true,g);
        CHECK(m.kinds==(sensor_kind::accelerometer|sensor_kind::gyrometer));
        CHECK(near(m.accel[0],1.0f)&&near(m.accel[1],-2.0f)&&m.accel[2]==0.0f);
        CHECK(m.gyro[0]==0.5f&&m.gyro[1]==-1.0f&&m.gyro[2]==2.0f);
        auto only=fromSdlSensors(false,a,true,g);
        CHECK(only.kinds==sensor_kind::gyrometer&&only.accel[0]==0.0f);
        CHECK(fromSdlSensors(true,nullptr,false,g).kinds==0);
        CHECK(m==fromSdlSensors(true,a,true,g)&&m!=only&&MotionSample{}==MotionSample{});
        auto moved=m;moved.gyro[2]=2.5f;CHECK(moved!=m);
        const float bad[3]{std::nanf(""),INFINITY,-INFINITY};
        const auto sane=fromSdlSensors(true,bad,true,bad);
        CHECK(sane.kinds==3u&&sane.accel[0]==0.0f&&sane.accel[1]==0.0f&&sane.gyro[2]==0.0f&&sane==fromSdlSensors(true,bad,true,bad));
    }
    {   // System buttons: edges per generation, no fabricated release.
        SystemButtonTracker t;
        CHECK(!t.update(1,0));                                                    // first sample at rest: nothing
        auto e=t.update(1,system_button::guide);
        CHECK(e&&e->current==system_button::guide&&e->previous==0);
        CHECK(!t.update(1,system_button::guide));                                 // held: no repeat
        e=t.update(1,system_button::guide|system_button::share);
        CHECK(e&&e->current==3u&&e->previous==system_button::guide);
        e=t.update(1,0);
        CHECK(e&&e->current==0&&e->previous==3u);
        e=t.update(2,system_button::share);                                       // new generation already held
        CHECK(e&&e->current==system_button::share&&e->previous==0);
        t.forget(2);CHECK(t.size()==1);
        CHECK(!t.update(2,0));                                                    // retired generation starts again at rest
    }
    {   // Sensor demand: one-way switch, any thread.
        SensorDemand d;
        CHECK(!d.requested());
        std::vector<std::thread> threads;std::atomic<int> first{0};
        for(int i=0;i<8;++i)threads.emplace_back([&]{for(int k=0;k<100;++k)if(d.request())++first;});
        for(auto& t:threads)t.join();
        CHECK(d.requested()&&first==1&&!d.request());
    }
    {   // Evidence line: silent when unused, then only when changed or final.
        ExtrasStats s,last;bool any=false;
        reportExtras(emit,s,last,any,false);reportExtras(emit,s,last,any,true);
        CHECK(lines.empty());
        s.guideDevices=1;s.batteryDevices=1;
        reportExtras(emit,s,last,any,false);
        CHECK(lines.size()==1);
        CHECK(lines[0]=="extras system_edges=0 battery_updates=0 motion_readings=0 guide_devices=1 battery_devices=1 sensor_devices=0 sensors_requested=0 final=0");
        reportExtras(emit,s,last,any,false);CHECK(lines.size()==1);
        s.systemEdges=2;s.sensorsRequested=true;
        reportExtras(emit,s,last,any,false);CHECK(lines.size()==2);
        reportExtras(emit,s,last,any,true);
        CHECK(lines.size()==3&&lines[2]=="extras system_edges=2 battery_updates=0 motion_readings=0 guide_devices=1 battery_devices=1 sensor_devices=0 sensors_requested=1 final=1");
    }
    std::puts("device extras PASS");
    return 0;
}
