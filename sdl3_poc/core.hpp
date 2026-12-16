#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>

// Position-based mapping for the v0/v1 GameInput gamepad subset. The
// numeric values and field order follow the pinned historical SDK in
// ../gameinput.h. This is a portable value type, not a COM interface.
namespace gi_sdl {
enum Button : std::uint32_t {
    Menu=1u, View=2u, A=4u, B=8u, X=16u, Y=32u,
    Up=64u, Down=128u, Left=256u, Right=512u,
    LShoulder=1024u, RShoulder=2048u, LStick=4096u, RStick=8192u
};
inline constexpr std::array<Button,14> buttonMap{{
    Menu,View,A,B,X,Y,Up,Down,Left,Right,LShoulder,RShoulder,LStick,RStick
}};
struct Raw {
    std::array<bool,14> buttons{};
    std::int16_t lx{},ly{},rx{},ry{},lt{},rt{};
};
struct State {
    std::uint32_t buttons{};
    float leftTrigger{},rightTrigger{},leftThumbstickX{},leftThumbstickY{},
          rightThumbstickX{},rightThumbstickY{};
};
inline constexpr float normalize(std::int16_t n) noexcept {
    // Same asymmetric endpoint normalization as dev-1.5.0 input_math.h.
    return n < 0 ? n/32768.0f : n/32767.0f;
}
inline constexpr float trigger(std::int16_t n) noexcept {
    return n <= 0 ? 0.0f : n/32767.0f;
}
inline State map(const Raw& raw) noexcept {
    State s{};
    for(std::size_t i=0;i<raw.buttons.size();++i)
        if(raw.buttons[i]) s.buttons |= buttonMap[i];
    s.leftTrigger=trigger(raw.lt); s.rightTrigger=trigger(raw.rt);
    s.leftThumbstickX=normalize(raw.lx); s.leftThumbstickY=raw.ly==0?0.0f:-normalize(raw.ly);
    s.rightThumbstickX=normalize(raw.rx); s.rightThumbstickY=raw.ry==0?0.0f:-normalize(raw.ry);
    // SDL +Y is down; GameInput +Y is up. Preserve zero and endpoints.
    return s;
}
inline bool equal(const State& a,const State& b) noexcept {
    return a.buttons==b.buttons && a.leftTrigger==b.leftTrigger &&
        a.rightTrigger==b.rightTrigger && a.leftThumbstickX==b.leftThumbstickX &&
        a.leftThumbstickY==b.leftThumbstickY && a.rightThumbstickX==b.rightThumbstickX &&
        a.rightThumbstickY==b.rightThumbstickY;
}
inline constexpr std::uint16_t intensity(float v) noexcept {
    return !(v>0.0f)?0u:(v>=1.0f?65535u:static_cast<std::uint16_t>(v*65535.0f+0.5f));
}
struct Motors { std::uint16_t low{},high{},left{},right{}; };
inline constexpr Motors motors(float l,float h,float lt,float rt) noexcept {
    // Four independent channels; do NOT fold trigger motors into main motors.
    return {intensity(l),intensity(h),intensity(lt),intensity(rt)};
}
inline constexpr std::uint32_t boundedDuration(std::uint32_t ms) noexcept {
    return ms>1000u?1000u:ms;
}
struct Snapshot {
    std::uint32_t id{}; std::uint64_t epoch{},sequence{},order{},timestamp{};
    State state{};
};
// Single-threaded observation ledger; copies returned by value remain
// immutable after subsequent samples. SDL instance IDs are session-scoped.
// Never associate by VID/PID, name, or enumeration index.
class Ledger {
    struct Entry { std::uint64_t epoch{}; std::optional<Snapshot> latest; };
    std::map<std::uint32_t,Entry> entries_;
    std::uint64_t epoch_{},order_{};
public:
    static constexpr std::size_t capacity=16;
    bool connect(std::uint32_t id) {
        if(id==0) return false;
        if(entries_.find(id)!=entries_.end()) return true;
        if(entries_.size()>=capacity) return false;
        entries_.emplace(id,Entry{++epoch_,std::nullopt});
        return true;
    }
    bool disconnect(std::uint32_t id) noexcept {return entries_.erase(id)!=0;}
    std::uint64_t epoch(std::uint32_t id) const noexcept {
        auto i=entries_.find(id);
        return i==entries_.end()?0:i->second.epoch;
    }
    std::size_t size() const noexcept {return entries_.size();}
    std::optional<Snapshot> latest(std::uint32_t id) const noexcept {
        auto i=entries_.find(id);
        return i==entries_.end()?std::nullopt:i->second.latest;
    }
    std::optional<Snapshot> record(std::uint32_t id,const State& state,std::uint64_t us) noexcept {
        auto i=entries_.find(id);
        if(i==entries_.end())return std::nullopt;
        auto& e=i->second;
        if(e.latest && equal(e.latest->state,state))return std::nullopt;
        const auto seq=e.latest?e.latest->sequence+1:1;
        const auto ts=e.latest?std::max(us,e.latest->timestamp):us;
        e.latest=Snapshot{id,e.epoch,seq,++order_,ts,state};
        return e.latest;
    }
    bool accepts(std::uint32_t id,std::uint64_t epochValue) const noexcept {
        return epochValue!=0 && epoch(id)==epochValue;
    }
};
}
