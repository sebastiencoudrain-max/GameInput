#pragma once
#include "gameinput.h"
#include <array>
#include <mutex>
#include <condition_variable>
#include <chrono>
#include <cstdint>

namespace hotplug
{
    // Bounded registry for the project's legacy device-callback ABI.
    // The owner must outlive all API calls; no worker thread is created here.
    class DeviceCallbacks
    {
    public:
        static constexpr unsigned Capacity = 64;
    private:
        struct Entry
        {
            GameInputCallbackToken token = 0;
            IGameInputDevice* filter = nullptr;
            void* context = nullptr;
            GameInputDeviceCallback callback = nullptr;
            bool stopped = false;
            DWORD executingThread = 0;
        };
        std::mutex mutex_;
        std::condition_variable changed_;
        std::array<Entry, Capacity> entries_{};
        GameInputCallbackToken next_ = 1;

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
                         GameInputDeviceCallback callback, GameInputCallbackToken& token) noexcept
        {
            token = 0;
            if (!callback) return E_POINTER;
            std::lock_guard<std::mutex> lock(mutex_);
            if (!next_) return E_OUTOFMEMORY; // never reuse a token after wrap
            for (auto& entry : entries_)
            {
                if (entry.token) continue;
                entry = {next_++, filter, context, callback, false, 0};
                token = entry.token;
                return S_OK;
            }
            return E_OUTOFMEMORY;
        }

        void Stop(GameInputCallbackToken token) noexcept
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (auto* entry = Find(token)) entry->stopped = true;
        }

        bool Unregister(GameInputCallbackToken token, std::uint64_t timeoutUs) noexcept
        {
            std::unique_lock<std::mutex> lock(mutex_);
            auto* entry = Find(token);
            if (!entry) return false;
            entry->stopped = true;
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

        // Initial synchronous enumeration uses this gate. Future event
        // delivery must queue/serialize observations rather than drop a busy
        // invocation. No application code runs under the registry mutex.
        bool Invoke(GameInputCallbackToken token, IGameInputDevice* device,
                    std::uint64_t timestamp, GameInputDeviceStatus current,
                    GameInputDeviceStatus previous) noexcept
        {
            GameInputDeviceCallback callback = nullptr;
            void* context = nullptr;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                auto* entry = Find(token);
                if (!entry || entry->stopped || entry->executingThread ||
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
                    if (!succeeded) entry->stopped = true;
                }
            }
            changed_.notify_all();
            return succeeded;
        }
    };
}
