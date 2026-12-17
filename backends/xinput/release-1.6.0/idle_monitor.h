#pragma once
#include <thread>
#include <mutex>
#include <condition_variable>
#include <chrono>

namespace hotplug
{
    // One opt-in monitor. No thread is created by construction or DllMain.
    // The owner must shut it down outside the loader lock, or have a pinned
    // process-lifetime owner. Never destroy the owner from a callback.
    class IdleMonitor
    {
        using ActiveFn = bool (*)(void*);
        using ScanFn = void (*)(void*);
        const bool enabled_;
        void* const context_;
        const ActiveFn active_;
        const ScanFn scan_;
        const std::chrono::milliseconds interval_;
        std::mutex mutex_;
        std::condition_variable changed_;
        std::thread thread_;
        bool stopping_ = false;

        void Run() noexcept
        {
            std::unique_lock<std::mutex> lock(mutex_);
            for (;;)
            {
                changed_.wait(lock, [&]{ return stopping_ || active_(context_); });
                if (stopping_) return;
                // The subscription established a baseline synchronously.
                // Wait before the first probe and between subsequent probes.
                if (changed_.wait_for(lock, interval_,
                    [&]{ return stopping_ || !active_(context_); }))
                    continue;
                lock.unlock();
                scan_(context_); // scanning and callback delivery outside monitor mutex
                lock.lock();
            }
        }

    public:
        IdleMonitor(bool enabled, void* context, ActiveFn active, ScanFn scan,
                    unsigned intervalMs = 100)
            : enabled_(enabled), context_(context), active_(active), scan_(scan),
              interval_(intervalMs ? intervalMs : 100) {}
        IdleMonitor(const IdleMonitor&) = delete;
        IdleMonitor& operator=(const IdleMonitor&) = delete;
        ~IdleMonitor() { Shutdown(); }

        // Called after subscription changes, outside registry/backend locks.
        // Locking with the wait predicate prevents lost wakeups. Start lazily;
        // a stopped/empty registry parks the existing thread without polling.
        bool Wake() noexcept
        {
            if (!enabled_) return true;
            std::lock_guard<std::mutex> lock(mutex_);
            if (stopping_) return false;
            if (!thread_.joinable() && active_(context_))
            {
                try { thread_ = std::thread([this]{ Run(); }); }
                catch (...) { return false; }
            }
            changed_.notify_all();
            return true;
        }

        // For explicitly owned/test instances only. Never called by the
        // pinned production singleton or from one of its own callbacks.
        void Shutdown() noexcept
        {
            {
                std::lock_guard<std::mutex> lock(mutex_);
                stopping_ = true;
                changed_.notify_all();
            }
            if (thread_.joinable()) thread_.join();
        }
    };
}
