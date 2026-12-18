// 1.5: per-device data beyond the Xbox gamepad state (portable, no Windows,
// SDL or COM dependency): system buttons (Guide/Share), battery and motion
// sensors. The facade samples them on the owner thread from XInput or SDL3;
// this header only holds the value types, unit conversions and the owner-side
// trackers, so that they can be tested under the portable sanitizer gates.
#pragma once
#include <atomic>
#include <cstdint>
#include <map>
#include <optional>

namespace unified {

// GameInputSystemButtons values (v0/v1/v2).
namespace system_button {
constexpr std::uint32_t guide=0x1u;
constexpr std::uint32_t share=0x2u;
}
// GameInputSensorsKind values (v2).
namespace sensor_kind {
constexpr std::uint32_t accelerometer=0x1u;
constexpr std::uint32_t gyrometer=0x2u;
}

// GameInputBatteryStatus values (v0).
enum class BatteryStatus : std::int32_t { unknown=-1, notPresent=0, discharging=1, idle=2, charging=3 };
struct BatteryInfo {
    BatteryStatus status=BatteryStatus::unknown;
    std::int32_t percent=-1; // 0..100, -1 unknown
    bool operator==(const BatteryInfo& o) const noexcept {return status==o.status&&percent==o.percent;}
    bool operator!=(const BatteryInfo& o) const noexcept {return !(*this==o);}
};
// Lock-free publication to game threads: status and percent packed together.
inline std::uint32_t packBattery(BatteryInfo b) noexcept {
    return (static_cast<std::uint32_t>(static_cast<std::int32_t>(b.status)+1)&0xffu)<<8|
        (static_cast<std::uint32_t>(b.percent+1)&0xffu);
}
inline BatteryInfo unpackBattery(std::uint32_t v) noexcept {
    return {static_cast<BatteryStatus>(static_cast<std::int32_t>((v>>8)&0xffu)-1),static_cast<std::int32_t>(v&0xffu)-1};
}
// GameInputBatteryState (v0): capacities are expressed as a fraction of a
// full charge because neither XInput nor SDL3 report Wh/mAh.
struct BatteryFields {float chargeRate,maxChargeRate,remainingCapacity,fullChargeCapacity;std::int32_t status;};
inline BatteryFields batteryFields(BatteryInfo b) noexcept {
    const bool known=b.percent>=0&&b.percent<=100&&b.status!=BatteryStatus::notPresent&&b.status!=BatteryStatus::unknown;
    return {0.0f,0.0f,known?static_cast<float>(b.percent)/100.0f:0.0f,known?1.0f:0.0f,static_cast<std::int32_t>(b.status)};
}
// XINPUT_BATTERY_INFORMATION: BatteryType (DISCONNECTED 0, WIRED 1,
// ALKALINE 2, NIMH 3, UNKNOWN 0xFF) and BatteryLevel (EMPTY 0, LOW 1,
// MEDIUM 2, FULL 3). Four coarse levels only: the percentage is an estimate.
inline BatteryInfo fromXInputBattery(bool ok,std::uint8_t type,std::uint8_t level) noexcept {
    if(!ok||type==0u||type==0xffu)return {};
    if(type==1u)return {BatteryStatus::notPresent,-1};
    static constexpr std::int32_t estimate[4]{5,30,65,100};
    return {BatteryStatus::discharging,level<4u?estimate[level]:-1};
}
// SDL_PowerState: ERROR -1, UNKNOWN 0, ON_BATTERY 1, NO_BATTERY 2,
// CHARGING 3, CHARGED 4. Percent is -1 when unknown.
inline BatteryInfo fromSdlPower(int state,int percent) noexcept {
    const std::int32_t p=percent>=0&&percent<=100?percent:-1;
    switch(state){
    case 1:return {BatteryStatus::discharging,p};
    case 2:return {BatteryStatus::notPresent,-1};
    case 3:return {BatteryStatus::charging,p};
    case 4:return {BatteryStatus::idle,p<0?100:p};
    default:return {};
    }
}

// Motion in GameInput units: acceleration in g, angular velocity in rad/s,
// axes as reported by SDL3 (+X right, +Y up, +Z towards the player).
struct MotionSample {
    std::uint32_t kinds=0; // sensor_kind bits actually sampled
    float accel[3]{};
    float gyro[3]{};
    bool operator==(const MotionSample& o) const noexcept {
        if(kinds!=o.kinds)return false;
        for(int i=0;i<3;++i)if(accel[i]!=o.accel[i]||gyro[i]!=o.gyro[i])return false;
        return true;
    }
    bool operator!=(const MotionSample& o) const noexcept {return !(*this==o);}
};
// SDL_STANDARD_GRAVITY: SDL reports acceleration in m/s^2.
constexpr float standardGravity=9.80665f;
// Non-finite sensor values read as 0, so a faulty sensor cannot publish a
// "changed" reading on every poll.
inline float finiteOrZero(float v) noexcept {return v-v==0.0f?v:0.0f;}
inline MotionSample fromSdlSensors(bool hasAccel,const float* accel,bool hasGyro,const float* gyro) noexcept {
    MotionSample m{};
    if(hasAccel&&accel){m.kinds|=sensor_kind::accelerometer;for(int i=0;i<3;++i)m.accel[i]=finiteOrZero(accel[i]/standardGravity);}
    if(hasGyro&&gyro){m.kinds|=sensor_kind::gyrometer;for(int i=0;i<3;++i)m.gyro[i]=finiteOrZero(gyro[i]);}
    return m;
}

// Owner thread only. Reports a Guide/Share edge per logical generation; the
// first sample of a generation reports an edge only if a button is already
// held (previous = none), never a fabricated release.
class SystemButtonTracker {
    std::map<std::uint64_t,std::uint32_t> last_;
public:
    struct Edge {std::uint32_t current,previous;};
    std::optional<Edge> update(std::uint64_t epoch,std::uint32_t current) {
        auto it=last_.find(epoch);
        const std::uint32_t previous=it==last_.end()?0u:it->second;
        if(it==last_.end())last_.emplace(epoch,current);else it->second=current;
        if(current==previous)return std::nullopt;
        return Edge{current,previous};
    }
    void forget(std::uint64_t epoch) noexcept {last_.erase(epoch);}
    std::size_t size() const noexcept {return last_.size();}
};

// Motion sampling costs a reading per poll, so it starts only once the game
// shows interest in sensors (a v2 call naming GameInputKindSensors or reading
// sensor state). Any thread may request; the owner observes. Never disabled
// again for the process, so a game never sees sensors disappear.
class SensorDemand {
    std::atomic<bool> requested_{false};
public:
    // True only for the call that switched the demand on.
    bool request() noexcept {return !requested_.exchange(true,std::memory_order_acq_rel);}
    bool requested() const noexcept {return requested_.load(std::memory_order_acquire);}
};

// Evidence counters, owner thread only. Reported when changed or final.
struct ExtrasStats {
    std::uint64_t systemEdges=0,batteryUpdates=0,motionReadings=0;
    std::uint32_t guideDevices=0,batteryDevices=0,sensorDevices=0;
    bool sensorsRequested=false;
    bool operator==(const ExtrasStats& o) const noexcept {
        return systemEdges==o.systemEdges&&batteryUpdates==o.batteryUpdates&&motionReadings==o.motionReadings&&
            guideDevices==o.guideDevices&&batteryDevices==o.batteryDevices&&sensorDevices==o.sensorDevices&&
            sensorsRequested==o.sensorsRequested;
    }
};
template<class Emit> void reportExtras(Emit emit,const ExtrasStats& s,ExtrasStats& last,bool& any,bool final) {
    const bool used=s.systemEdges||s.batteryUpdates||s.motionReadings||s.guideDevices||s.batteryDevices||s.sensorDevices||s.sensorsRequested;
    if(!used)return;
    if(!final&&any&&s==last)return;
    any=true;last=s;
    emit("extras system_edges=%llu battery_updates=%llu motion_readings=%llu guide_devices=%u battery_devices=%u sensor_devices=%u sensors_requested=%u final=%u",
        static_cast<unsigned long long>(s.systemEdges),static_cast<unsigned long long>(s.batteryUpdates),
        static_cast<unsigned long long>(s.motionReadings),s.guideDevices,s.batteryDevices,s.sensorDevices,
        static_cast<unsigned>(s.sensorsRequested),static_cast<unsigned>(final));
}

} // namespace unified
