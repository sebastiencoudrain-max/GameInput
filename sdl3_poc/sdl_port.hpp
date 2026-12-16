#pragma once
#include "sdl_backend.hpp"

namespace gi_sdl {
// Real adapter for the standalone backend. One port/session per backend;
// the owner thread alone may touch it. SDL initialization is the caller's
// responsibility, and the adapter must die before SDL_Quit.
class SdlPort final : public InputBackend {
    Backend& backend_;
public:
    explicit SdlPort(Backend& backend):backend_(backend){}
    BackendBatch poll() override {
        std::map<std::uint32_t,std::uint64_t> before;
        for(const auto& item:backend_.devices())before.emplace(item.first,backend_.ledger().epoch(item.first));
        auto frame=backend_.scan();
        BackendBatch batch;
        batch.complete=frame.inventoryComplete;
        for(auto id:frame.departures)batch.departures.push_back({id,before.at(id)});
        for(auto id:frame.arrivals)batch.arrivals.push_back({id,backend_.ledger().epoch(id)});
        for(const auto& item:backend_.devices()) {
            const auto& m=item.second.info;
            batch.controllers.push_back({{item.first,backend_.ledger().epoch(item.first)},
                m.name,m.vendor,m.product,m.revision,m.mainRumble,m.triggerRumble});
        }
        batch.changes=std::move(frame.changes);
        return batch;
    }
    std::optional<Snapshot> latest(Connection c) override {
        if(!backend_.ledger().accepts(c.id,c.epoch))return std::nullopt;
        return backend_.ledger().latest(c.id);
    }
    RumbleResult output(Connection c,Motors m,std::uint32_t durationMs) override {
        return backend_.rumble(c.id,c.epoch,m,durationMs);
    }
    bool stopOutputs() noexcept override {return backend_.stopOutputs();}
};
}
