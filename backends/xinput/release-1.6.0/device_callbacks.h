#pragma once
#include "gameinput_v1.h"
#include <array>
#include <atomic>
#include <mutex>
#include <condition_variable>
#include <chrono>
#include <cstdint>

namespace hotplug
{
    // Bounded registry for the project's versioned device-callback ABIs.
    // The owner must outlive all API calls; no worker thread is created here.
    class DeviceCallbacks
    {
    public:
        static constexpr unsigned Capacity = 64;
        static constexpr unsigned QueueCapacity = 32;
    private:
        struct Event
        {
            IGameInputDevice* device = nullptr;
            std::uint64_t timestamp = 0;
            GameInputDeviceStatus current = GameInputDeviceNoStatus;
            GameInputDeviceStatus previous = GameInputDeviceNoStatus;
            IGameInputReading* reading = nullptr; // owning reference for reading events only
        };
        struct Entry
        {
            GameInputCallbackToken token = 0;
            IGameInputDevice* filter = nullptr;
            void* context = nullptr;
            versioned::DeviceCallback callback = nullptr;
            versioned::ReadingCallback readingCallback;
            bool stopped = false;
            DWORD executingThread = 0;
            bool initializing = false;
            std::array<Event, QueueCapacity> queue{};
            unsigned first = 0, count = 0;
        };
        std::mutex mutex_;
        std::condition_variable changed_;
        std::array<Entry, Capacity> entries_{};
        GameInputCallbackToken next_ = 1;
        std::atomic<unsigned> active_{0};
        std::atomic<unsigned> pending_{0};
        std::atomic<unsigned> readingActive_{0};
        std::atomic<unsigned> overflows_{0};
        bool draining_ = false;
        unsigned cursor_ = 0;

        void Cancel(Entry& entry) noexcept
        {
            if (!entry.stopped)
            {
                entry.stopped = true;
                active_.fetch_sub(1, std::memory_order_release);
                if (entry.readingCallback) readingActive_.fetch_sub(1, std::memory_order_release);
            }
            pending_.fetch_sub(entry.count, std::memory_order_relaxed);
            for (unsigned i = 0; i < entry.count; ++i)
            {
                auto& event = entry.queue[(entry.first + i) % QueueCapacity];
                if (event.reading) event.reading->Release();
                event = {};
            }
            entry.count = 0;
            entry.first = 0;
        }

        Entry* Find(GameInputCallbackToken token) noexcept
        {
            if (!token) return nullptr;
            for (auto& entry : entries_)
                if (entry.token == token) return &entry;
            return nullptr;
        }

        bool ExecutingOn(DWORD thread) const noexcept
        {
            for (const auto& entry : entries_)
                if (entry.executingThread == thread) return true;
            return false;
        }

    public:
        HRESULT Register(IGameInputDevice* filter, void* context,
                         versioned::DeviceCallback callback, GameInputCallbackToken& token,
                         bool initializing = false) noexcept
        {
            token = 0;
            if (!callback) return E_POINTER;
            std::lock_guard<std::mutex> lock(mutex_);
            if (!next_ || next_ >= (UINT64_C(1) << 63)) return E_OUTOFMEMORY; // reserve high-bit IDs for one-shot legacy callbacks
            for (auto& entry : entries_)
            {
                if (entry.token) continue;
                entry = {};
                entry.token = next_++;
                entry.filter = filter;
                entry.context = context;
                entry.callback = callback;
                entry.initializing = initializing;
                token = entry.token;
                active_.fetch_add(1, std::memory_order_release);
                return S_OK;
            }
            return E_OUTOFMEMORY;
        }

        HRESULT RegisterReading(IGameInputDevice* filter, void* context, versioned::ReadingCallback callback,
                                GameInputCallbackToken& token) noexcept
        {
            token = 0;
            if (!callback) return E_POINTER;
            std::lock_guard<std::mutex> lock(mutex_);
            if (!next_ || next_ >= (UINT64_C(1) << 63)) return E_OUTOFMEMORY;
            for (auto& entry : entries_)
            {
                if (entry.token) continue;
                entry = {};
                entry.token = next_++;
                entry.filter = filter;
                entry.context = context;
                entry.readingCallback = callback;
                token = entry.token;
                readingActive_.fetch_add(1, std::memory_order_release);
                active_.fetch_add(1, std::memory_order_release);
                return S_OK;
            }
            return E_OUTOFMEMORY;
        }

        bool HasActive() const noexcept { return active_.load(std::memory_order_acquire) != 0; }
        bool HasReadingActive() const noexcept { return readingActive_.load(std::memory_order_acquire) != 0; }

        // Called only after the engine has joined its monitor and all client calls are quiescent.
        void Clear() noexcept
        {
            std::lock_guard<std::mutex> lock(mutex_);
            for (auto& entry : entries_)
                if (entry.token) { Cancel(entry); entry = {}; }
        }

        void EnqueueReading(IGameInputDevice* device, IGameInputReading* reading) noexcept
        {
            std::lock_guard<std::mutex> lock(mutex_);
            for (auto& entry : entries_)
            {
                if (!entry.token || entry.stopped || !entry.readingCallback ||
                    (entry.filter && entry.filter != device)) continue;
                if (entry.count == QueueCapacity)
                {
                    Cancel(entry);
                    overflows_.fetch_add(1, std::memory_order_relaxed);
                    continue;
                }
                reading->AddRef();
                Event event{};
                event.device = device;
                event.reading = reading;
                entry.queue[(entry.first + entry.count) % QueueCapacity] = event;
                ++entry.count;
                pending_.fetch_add(1, std::memory_order_release);
            }
        }

        void Stop(GameInputCallbackToken token) noexcept
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (auto* entry = Find(token)) Cancel(*entry);
        }

        bool Unregister(GameInputCallbackToken token, std::uint64_t timeoutUs) noexcept
        {
            std::unique_lock<std::mutex> lock(mutex_);
            auto* entry = Find(token);
            if (!entry) return false;
            Cancel(*entry);
            if (entry->executingThread)
            {
                // Refuse to wait from any callback on this registry, including
                // self-unregister and cross-callback waits. Caller may retry later.
                if (!timeoutUs || ExecutingOn(GetCurrentThreadId())) return false;
                const auto idle = [&]() noexcept {
                    const auto* current = Find(token);
                    return !current || !current->executingThread;
                };
                if (timeoutUs == UINT64_MAX)
                    changed_.wait(lock, idle);
                else
                {
                    // Avoid overflow in chrono conversion/deadline arithmetic.
                    constexpr std::uint64_t MaxChunk = 24ULL * 60 * 60 * 1000000;
                    while (!idle())
                    {
                        const auto chunk = timeoutUs < MaxChunk ? timeoutUs : MaxChunk;
                        if (!chunk) return false;
                        if (changed_.wait_for(lock, std::chrono::microseconds(chunk), idle)) break;
                        timeoutUs -= chunk;
                    }
                }
            }
            // Another waiting caller may already have removed this token.
            if (auto* current = Find(token)) *current = {};
            return true;
        }

        // Called in observation order under the backend lock. Only enqueue;
        // never invoke user code here. One FIFO per subscription.
        void Enqueue(IGameInputDevice* device, std::uint64_t timestamp,
                     GameInputDeviceStatus current, GameInputDeviceStatus previous) noexcept
        {
            std::lock_guard<std::mutex> lock(mutex_);
            for (auto& entry : entries_)
            {
                if (!entry.token || entry.stopped || !entry.callback ||
                    (entry.filter && entry.filter != device)) continue;
                if (entry.count == QueueCapacity)
                {
                    // Fail closed rather than silently deliver a discontinuous stream.
                    Cancel(entry);
                    overflows_.fetch_add(1, std::memory_order_relaxed);
                    continue;
                }
                entry.queue[(entry.first + entry.count) % QueueCapacity] =
                    {device, timestamp, current, previous};
                ++entry.count;
                pending_.fetch_add(1, std::memory_order_release);
            }
        }

        unsigned TakeOverflows() noexcept
        {
            return overflows_.load(std::memory_order_relaxed)
                ? overflows_.exchange(0, std::memory_order_relaxed) : 0;
        }

        void FinishInitial(GameInputCallbackToken token) noexcept
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (auto* entry = Find(token)) entry->initializing = false;
        }

        // Initial synchronous enumeration uses this gate. Dynamic delivery
        // is held until FinishInitial, so no transition overtakes enumeration.
        // No application code runs under the registry mutex.
        bool Invoke(GameInputCallbackToken token, IGameInputDevice* device,
                    std::uint64_t timestamp, GameInputDeviceStatus current,
                    GameInputDeviceStatus previous) noexcept
        {
            versioned::DeviceCallback callback = nullptr;
            void* context = nullptr;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                auto* entry = Find(token);
                if (!entry || entry->stopped || !entry->callback || entry->executingThread ||
                    (entry->filter && entry->filter != device))
                    return false;
                entry->executingThread = GetCurrentThreadId(); // reserved/in flight
                callback = entry->callback;
                context = entry->context;
            }
            bool succeeded = true;
            try { callback(token, context, device, timestamp, current, previous); }
            catch (...) { succeeded = false; } // C++ exceptions only, not SEH
            {
                std::lock_guard<std::mutex> lock(mutex_);
                if (auto* entry = Find(token))
                {
                    entry->executingThread = 0;
                    if (!succeeded) Cancel(*entry);
                }
            }
            changed_.notify_all();
            return succeeded;
        }

        // Single dynamic dispatcher per registry, running on the calling
        // thread. Reentrant calls enqueue but do not recursively dispatch.
        // Round-robin across subscriptions, FIFO within each subscription.
        void Drain() noexcept
        {
            if (!pending_.load(std::memory_order_acquire)) return;
            std::unique_lock<std::mutex> lock(mutex_);
            if (draining_) return;
            draining_ = true;
            // Bound work even if callbacks continuously generate new events.
            for (unsigned budget = 0; budget < Capacity * QueueCapacity; ++budget)
            {
                Entry* entry = nullptr;
                for (unsigned i = 0; i < Capacity; ++i)
                {
                    const unsigned pos = (cursor_ + i) % Capacity;
                    auto& candidate = entries_[pos];
                    if (candidate.token && !candidate.stopped && !candidate.initializing &&
                        !candidate.executingThread && candidate.count)
                    {
                        entry = &candidate;
                        cursor_ = (pos + 1) % Capacity;
                        break;
                    }
                }
                if (!entry) break;
                const Event event = entry->queue[entry->first];
                entry->queue[entry->first] = {};
                entry->first = (entry->first + 1) % QueueCapacity;
                --entry->count;
                pending_.fetch_sub(1, std::memory_order_relaxed);
                const auto token = entry->token;
                const auto callback = entry->callback;
                const auto readingCallback = entry->readingCallback;
                void* context = entry->context;
                entry->executingThread = GetCurrentThreadId();
                lock.unlock();
                bool succeeded = true;
                try
                {
                    if (event.reading) readingCallback(token, context, event.reading);
                    else callback(token, context, event.device, event.timestamp, event.current, event.previous);
                }
                catch (...) { succeeded = false; }
                if (event.reading) event.reading->Release();
                lock.lock();
                if (auto* current = Find(token))
                {
                    current->executingThread = 0;
                    if (!succeeded) Cancel(*current);
                }
                changed_.notify_all();
            }
            draining_ = false;
        }
    };
}
