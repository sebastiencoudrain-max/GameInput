#pragma once
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace gi_sdl {
// Delivery remains owner-thread serialized; cancellation may come from
// another client thread. No registry lock is held during user callbacks.
template<class Event,std::size_t Limit=128> class CallbackRegistry {
public:
    using Scope=std::shared_ptr<int>;
    using Function=std::function<void(std::uint64_t,const Event&)>;
private:
    struct Entry {std::weak_ptr<int> scope;Function fn;bool active=true;};
    mutable std::mutex lock_;
    std::condition_variable changed_;
    std::map<std::uint64_t,std::shared_ptr<Entry>> entries_;
    std::uint64_t next_=0,current_=0;
    bool busy_=false;
    std::thread::id delivering_;
    void prune() {
        for(auto it=entries_.begin();it!=entries_.end();)
            if(it->first!=current_&&it->second->scope.expired())it=entries_.erase(it);else ++it;
    }
    std::uint64_t resolve(std::uint64_t token)const noexcept {
        return token==UINT64_MAX?(delivering_==std::this_thread::get_id()?current_:0):token;
    }
    bool call(std::uint64_t token,const std::shared_ptr<Entry>& entry,const Event& event) noexcept {
        {
            std::lock_guard<std::mutex> guard(lock_);
            if(!entry->active||entry->scope.expired())return true;
            current_=token;
        }
        bool ok=true;
        try{entry->fn(token,event);}catch(...){ok=false;}
        {
            std::lock_guard<std::mutex> guard(lock_);
            if(!ok)entry->active=false;
            current_=0;
        }
        changed_.notify_all();return ok;
    }
    struct Guard {
        CallbackRegistry& owner;
        explicit Guard(CallbackRegistry& r):owner(r){}
        ~Guard(){std::lock_guard<std::mutex> guard(owner.lock_);owner.busy_=false;owner.delivering_={};}
    };
public:
    bool busy()const noexcept{std::lock_guard<std::mutex> guard(lock_);return busy_;}
    std::uint64_t add(const Scope& scope,Function fn) {
        std::lock_guard<std::mutex> guard(lock_);
        if(busy_||!scope||!fn)return 0;
        prune();
        if(entries_.size()>=Limit||next_==UINT64_MAX-1)return 0;
        auto token=++next_;
        entries_.emplace(token,std::make_shared<Entry>(Entry{scope,std::move(fn),true}));
        return token;
    }
    void stop(const Scope& scope,std::uint64_t token) noexcept {
        std::lock_guard<std::mutex> guard(lock_);
        const auto it=entries_.find(resolve(token));
        if(it!=entries_.end()&&it->second->scope.lock()==scope)it->second->active=false;
    }
    bool remove(const Scope& scope,std::uint64_t token,std::uint64_t timeoutUs=0) noexcept {
        std::unique_lock<std::mutex> guard(lock_);
        token=resolve(token);
        auto it=entries_.find(token);
        if(it==entries_.end()||it->second->scope.lock()!=scope)return false;
        it->second->active=false;
        if(token==current_){
            if(delivering_==std::this_thread::get_id()||!timeoutUs)return false;
            const auto done=[&]{return token!=current_;};
            // Cap an untrusted timeout to one second in this experimental
            // registry: a blocked game callback must not hang the caller.
            const auto duration=std::chrono::microseconds(static_cast<std::int64_t>(timeoutUs>1000000?1000000:timeoutUs));
            if(!changed_.wait_for(guard,duration,done))return false;
        }
        entries_.erase(token);return true;
    }
    bool deliver(const Event& event) {
        std::vector<std::pair<std::uint64_t,std::shared_ptr<Entry>>> snapshot;
        {
            std::lock_guard<std::mutex> guard(lock_);
            if(busy_)return false;
            prune();snapshot.assign(entries_.begin(),entries_.end());
            busy_=true;delivering_=std::this_thread::get_id();
        }
        Guard guard(*this);
        bool ok=true;
        for(const auto& item:snapshot)if(!call(item.first,item.second,event))ok=false;
        return ok;
    }
    bool enumerate(std::uint64_t token,const Event& event) noexcept {
        std::shared_ptr<Entry> entry;
        {
            std::lock_guard<std::mutex> guard(lock_);
            if(busy_)return false;
            auto it=entries_.find(token);
            if(it==entries_.end())return true;
            entry=it->second;busy_=true;delivering_=std::this_thread::get_id();
        }
        Guard guard(*this);return call(token,entry,event);
    }
    void removeScope(const Scope& scope) noexcept {
        std::lock_guard<std::mutex> guard(lock_);
        for(auto it=entries_.begin();it!=entries_.end();){
            if(it->second->scope.lock()!=scope){++it;continue;}
            it->second->active=false;
            if(it->first==current_){++it;continue;}
            it=entries_.erase(it);
        }
    }
    void clear() noexcept {
        std::lock_guard<std::mutex> guard(lock_);
        if(!busy_)entries_.clear();
    }
};
}
