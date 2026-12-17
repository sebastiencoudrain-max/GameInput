#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace unified {
// Owner-thread only. Fixed storage: two normal statuses plus eight distinct
// unexpected codes per slot. Overflow counts samples, not distinct codes.
// Times describe observed probes; a gap between probes is not proof of failure.
class XInputDiagnostics {
public:
    static constexpr std::size_t capacity=10;
    struct Entry {
        std::uint32_t code=0;
        std::uint64_t count=0,firstUs=0,lastUs=0,longestRun=0,longestSpanUs=0;
    };
    struct Slot {
        std::array<Entry,capacity> entries{};
        std::uint64_t missing=0,overflow=0,run=0,runFirstUs=0;
        std::size_t previous=capacity;
    };
private:
    std::array<Slot,4> slots_{};
    bool newAnomaly_=false;
public:
    XInputDiagnostics(std::uint32_t success,std::uint32_t disconnected) noexcept {
        for(auto& slot:slots_){slot.entries[0].code=success;slot.entries[1].code=disconnected;}
    }
    const auto& slots() const noexcept{return slots_;}
    bool newAnomaly() const noexcept{return newAnomaly_;}
    void reported() noexcept{newAnomaly_=false;}
    void missing(unsigned index) noexcept {
        if(index>=slots_.size())return;
        auto& s=slots_[index];if(!s.missing++)newAnomaly_=true;
        s.previous=capacity;s.run=0;
    }
    void record(unsigned index,std::uint32_t code,std::uint64_t now) noexcept {
        if(index>=slots_.size())return;
        auto& s=slots_[index];
        std::size_t i=0;
        for(;i<capacity;++i){
            auto& e=s.entries[i];
            if(i<2||e.count){if(e.code==code)break;}
            else {e.code=code;newAnomaly_=true;break;}
        }
        if(i==capacity){
            if(!s.overflow++)newAnomaly_=true;
            s.previous=capacity;s.run=0;return;
        }
        auto& e=s.entries[i];
        if(!e.count)e.firstUs=now;
        ++e.count;e.lastUs=now;
        if(s.previous!=i){s.previous=i;s.run=0;s.runFirstUs=now;}
        ++s.run;
        if(s.run>e.longestRun)e.longestRun=s.run;
        const auto span=now>=s.runFirstUs?now-s.runFirstUs:0;
        if(span>e.longestSpanUs)e.longestSpanUs=span;
    }
};
}
