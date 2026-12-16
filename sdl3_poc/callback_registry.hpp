#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <vector>

namespace gi_sdl {
// Owner-thread registry: never runs callbacks under a lock. A callback can
// stop itself/another callback; unregister of an executing token stops it
// but returns false until that invocation has returned. No nested delivery.
template<class Event,std::size_t Limit=128> class CallbackRegistry {
public:
    using Scope=std::shared_ptr<int>;
    using Function=std::function<void(std::uint64_t,const Event&)>;
private:
    struct Entry {std::weak_ptr<int> scope;Function fn;bool active=true;};
    std::map<std::uint64_t,std::shared_ptr<Entry>> entries_;
    std::uint64_t next_=0,current_=0;
    bool busy_=false;
    void prune() {
        for(auto it=entries_.begin();it!=entries_.end();)
            if(it->second->scope.expired())it=entries_.erase(it);else ++it;
    }
    std::uint64_t resolve(std::uint64_t token)const noexcept {
        return token==UINT64_MAX?current_:token;
    }
    bool call(std::uint64_t token,const std::shared_ptr<Entry>& entry,const Event& event) noexcept {
        if(!entry->active||entry->scope.expired())return true;
        current_=token;
        try{entry->fn(token,event);}
        catch(...){entry->active=false;current_=0;return false;}
        current_=0;return true;
    }
    struct Guard { bool& busy;explicit Guard(bool& b):busy(b){busy=true;}~Guard(){busy=false;} };
public:
    bool busy()const noexcept{return busy_;}
    std::uint64_t add(const Scope& scope,Function fn) {
        if(busy_||!scope||!fn)return 0;
        prune();
        if(entries_.size()>=Limit||next_==UINT64_MAX-1)return 0;
        auto token=++next_;
        entries_.emplace(token,std::make_shared<Entry>(Entry{scope,std::move(fn),true}));
        return token;
    }
    void stop(const Scope& scope,std::uint64_t token) noexcept {
        const auto it=entries_.find(resolve(token));
        if(it!=entries_.end()&&it->second->scope.lock()==scope)it->second->active=false;
    }
    bool remove(const Scope& scope,std::uint64_t token) noexcept {
        token=resolve(token);
        auto it=entries_.find(token);
        if(it==entries_.end()||it->second->scope.lock()!=scope)return false;
        it->second->active=false;
        if(token==current_)return false;
        entries_.erase(it);return true;
    }
    bool deliver(const Event& event) {
        if(busy_)return false;
        prune();
        // Copy shared entries because callback code may remove other tokens.
        std::vector<std::pair<std::uint64_t,std::shared_ptr<Entry>>> snapshot(entries_.begin(),entries_.end());
        Guard guard(busy_);
        bool ok=true;
        for(const auto& item:snapshot)if(!call(item.first,item.second,event))ok=false;
        return ok;
    }
    bool enumerate(std::uint64_t token,const Event& event) noexcept {
        if(busy_)return false;
        auto it=entries_.find(token);
        if(it==entries_.end())return true;
        auto entry=it->second;Guard guard(busy_);
        return call(token,entry,event);
    }
    void removeScope(const Scope& scope) noexcept {
        for(auto it=entries_.begin();it!=entries_.end();){
            if(it->second->scope.lock()!=scope){++it;continue;}
            it->second->active=false;
            if(it->first==current_){++it;continue;}
            it=entries_.erase(it);
        }
    }
    void clear() noexcept {if(!busy_)entries_.clear();}
};
}
