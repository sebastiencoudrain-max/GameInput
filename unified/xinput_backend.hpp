#pragma once
#include "backend.hpp"
#include "../input_math.h"
#include <array>
#include <limits>
#include <string>

namespace unified {
// Standard documented XInput gamepad masks, independent of the Windows SDK.
inline constexpr std::array<std::uint16_t,14> xinputButtons{{
    0x0010,0x0020,0x1000,0x2000,0x4000,0x8000,0x0001,0x0002,
    0x0004,0x0008,0x0100,0x0200,0x0040,0x0080
}};
struct XInputSample {
    std::uint16_t buttons{};
    std::int16_t lx{},ly{},rx{},ry{};
    std::uint8_t lt{},rt{};
};
inline gameinput_backend::State convert(XInputSample raw) noexcept {
    gameinput_backend::State value{};
    for(std::size_t i=0;i<xinputButtons.size();++i)
        if(raw.buttons&xinputButtons[i])value.buttons|=gameinput_backend::buttonMap[i];
    value.leftThumbstickX=input_math::NormalizeAxis(raw.lx);
    value.leftThumbstickY=input_math::NormalizeAxis(raw.ly);
    value.rightThumbstickX=input_math::NormalizeAxis(raw.rx);
    value.rightThumbstickY=input_math::NormalizeAxis(raw.ry);
    value.leftTrigger=static_cast<float>(static_cast<double>(raw.lt)/255.0);
    value.rightTrigger=static_cast<float>(static_cast<double>(raw.rt)/255.0);
    return value;
}
enum class SampleStatus { connected, disconnected, unavailable };
class XInputTransport {
public:
    virtual ~XInputTransport()=default;
    virtual SampleStatus read(unsigned slot,XInputSample& sample) noexcept=0;
    virtual bool outputAvailable() const noexcept=0;
    virtual bool set(unsigned slot,std::uint16_t low,std::uint16_t high) noexcept=0;
    virtual std::uint64_t micros() noexcept=0;
};
// Thread-confined like SdlPort. Slots are logical, NOT hardware identities.
// The caller owns transport and must poll regularly and close the session
// before destruction. XInputSetState has no duration: expiration is serviced
// only by poll(), no autonomous scheduler in this milestone.
class XInputBackend final : public gameinput_backend::InputBackend {
    using Connection=gameinput_backend::Connection;
    using Motors=gameinput_backend::Motors;
    using Output=gameinput_backend::Output;
    struct Slot {bool active=false;std::uint64_t expires=0;bool stopPending=false;};
    XInputTransport& transport_;
    gameinput_backend::Ledger ledger_;
    std::array<Slot,4> slots_{};
    // Keep probe timing separate from motor leases (stop() resets Slot).
    struct Probe { bool empty=false, confirmed=false; std::uint64_t last=0; };
    std::array<Probe,4> probes_{};
    bool stopFailed_=false;
    static constexpr std::uint64_t emptyProbeUs=100000;
    bool complete_=false;
    std::uint64_t now_=0;
    static constexpr unsigned slotCount=4;
    std::uint64_t clock() noexcept {
        now_=std::max(now_,transport_.micros());return now_;
    }
    bool stop(unsigned i) noexcept {
        if(!slots_[i].active)return true;
        if(!transport_.set(i,0,0)){
            slots_[i].stopPending=true;
            stopFailed_=true;complete_=false;
            return false;
        }
        slots_[i]={};return true;
    }
    static bool validId(std::uint32_t id) noexcept{return id>=1&&id<=slotCount;}
public:
    explicit XInputBackend(XInputTransport& t):transport_(t){}
    XInputBackend(const XInputBackend&)=delete;
    XInputBackend& operator=(const XInputBackend&)=delete;
    gameinput_backend::BackendBatch poll() override {
        gameinput_backend::BackendBatch batch;
        complete_=false;
        batch.complete=true;
        stopFailed_=false;
        const auto now=clock();
        for(unsigned i=0;i<slotCount;++i) {
            const std::uint32_t id=i+1;
            auto& probe=probes_[i];
            probe.confirmed=false;
            if(probe.empty&&now-probe.last<emptyProbeUs)continue;
            probe.last=now;
            XInputSample sample{};
            switch(transport_.read(i,sample)) {
            case SampleStatus::disconnected: {
                probe.empty=true;
                const auto epoch=ledger_.epoch(id);
                if(epoch)batch.departures.push_back({id,epoch});
                ledger_.disconnect(id);
                // Do not send an old lease's output to a replacement pad.
                slots_[i]={};
                continue;
            }
            case SampleStatus::unavailable:
                probe.empty=false;
                batch.complete=false;
                break; // retain last confirmed connection and immutable sample
            case SampleStatus::connected:
                probe.empty=false;
                if(!ledger_.epoch(id)) {
                    if(!ledger_.connect(id)){batch.complete=false;continue;}
                    batch.arrivals.push_back({id,ledger_.epoch(id)});
                }
                probe.confirmed=true;
                if(auto value=ledger_.record(id,convert(sample),now))
                    batch.changes.push_back(*value);
                break;
            }
            if(slots_[i].active&&(slots_[i].stopPending||now>=slots_[i].expires)&&!stop(i)){
                batch.complete=false;stopFailed_=true; // retry next poll or explicit close
            }
            const auto epoch=ledger_.epoch(id);
            if(epoch)batch.controllers.push_back({{id,epoch},
                "XInput slot "+std::to_string(i),0,0,0,transport_.outputAvailable(),false});
        }
        complete_=batch.complete;
        return batch;
    }
    std::optional<gameinput_backend::Snapshot> latest(Connection c) override {
        if(!validId(c.id)||!ledger_.accepts(c.id,c.epoch))return std::nullopt;
        return ledger_.latest(c.id);
    }
    // Separate fresh observation from change timestamp. A held button can
    // have an old journal timestamp but was successfully sampled this poll.
    std::optional<gameinput_backend::Snapshot> confirmedLatest(Connection c) {
        if(stopFailed_||!validId(c.id)||!probes_[c.id-1].confirmed)return std::nullopt;
        return latest(c);
    }
    gameinput_backend::RumbleResult output(Connection c,Motors m,std::uint32_t ms) override {
        gameinput_backend::RumbleResult result;
        if(!validId(c.id)||!ledger_.accepts(c.id,c.epoch))return result;
        const auto i=static_cast<unsigned>(c.id-1);
        ms=gameinput_backend::boundedDuration(ms);
        if(!ms)m={};
        const bool start=m.low||m.high||m.left||m.right;
        if(start&&!complete_){
            if(stopFailed_)result.main=Output::error;
            return result;
        }
        // The new boundary exposes two supported channels; no silent folding.
        // Classic four-to-two mixing stays in the existing XInput DLL until
        // the common facade defines an explicit compatibility policy.
        if(m.left||m.right)result.trigger=Output::unsupported;
        if(m.low||m.high) {
            if(!transport_.outputAvailable()){result.main=Output::unsupported;return result;}
            const auto now=clock();
            const auto delta=static_cast<std::uint64_t>(ms)*1000u;
            // A failed command may still have reached the device; retry stop.
            slots_[i]={true,now>std::numeric_limits<std::uint64_t>::max()-delta?
                std::numeric_limits<std::uint64_t>::max():now+delta};
            if(transport_.set(i,m.low,m.high))result.main=Output::ok;
            else {
                slots_[i].stopPending=true;
                stopFailed_=true;complete_=false;
                result.main=Output::error;
            }
        }else if(slots_[i].active) {
            result.main=stop(i)?Output::ok:Output::error;
        }
        return result;
    }
    bool stopOutputs() noexcept override {
        bool ok=true;
        for(unsigned i=0;i<slotCount;++i)if(!stop(i))ok=false;
        return ok;
    }
};
}

