// Deterministic exercise of the actual v0 implementation, without hardware.
#define GAMEINPUT_SNAPSHOT_TEST
#include "../../../backends/xinput/integration/dllmain.cpp"
#include <cassert>
#include <cstdio>
#include <thread>

namespace
{
    // SDK v1 IIDs confirmed by the independent SDK probes. Both views share identity.
    const IID v1Input = {0x40ffb7e4,0x6150,0x407a,{0xb4,0x39,0x13,0x2b,0xad,0xc0,0x8d,0x2d}};
    const IID v1Device = {0xb169652a,0x4a32,0x40d7,{0x9f,0xa9,0x90,0x59,0x97,0x95,0x25,0x16}};
    const IID v1Reading = {0x86318e60,0x0b3c,0x40d6,{0xbe,0xfa,0xc6,0x2f,0x2d,0x95,0x27,0x24}};
    DWORD packet = 0;
    DWORD WINAPI Poll(DWORD slot, XINPUT_STATE* state)
    {
        if (slot != 0) return ERROR_DEVICE_NOT_CONNECTED;
        *state = {};
        state->dwPacketNumber = ++packet;
        state->Gamepad.wButtons = (packet & 1) ? XINPUT_GAMEPAD_A : XINPUT_GAMEPAD_B;
        return ERROR_SUCCESS;
    }
    DWORD WINAPI Output(DWORD, XINPUT_VIBRATION*) { return ERROR_SUCCESS; }

    template<class T>
    ULONG Count(T* object)
    {
        const ULONG after = object->AddRef();
        assert(after > 1);
        assert(object->Release() == after - 1);
        return after - 1;
    }

    template<class T>
    void Identity(T* object, REFIID other, REFIID version1)
    {
        const ULONG before = Count(object);
        assert(object->QueryInterface(__uuidof(T), nullptr) == E_POINTER);

        void* unknown = nullptr;
        assert(object->QueryInterface(__uuidof(IUnknown), &unknown) == S_OK);
        auto* identity = static_cast<IUnknown*>(unknown);
        assert(identity == static_cast<IUnknown*>(object));

        void* self = nullptr;
        assert(identity->QueryInterface(__uuidof(T), &self) == S_OK && self == object);
        void* roundtrip = nullptr;
        assert(static_cast<T*>(self)->QueryInterface(__uuidof(IUnknown), &roundtrip) == S_OK);
        assert(roundtrip == unknown);
        void* twice = nullptr;
        assert(object->QueryInterface(__uuidof(T), &twice) == S_OK && twice == object);

        void* rejected = object;
        assert(object->QueryInterface(other, &rejected) == E_NOINTERFACE && rejected == nullptr);
        void* modern = nullptr;
        assert(object->QueryInterface(version1, &modern) == S_OK && modern && modern != object);
        auto* modernUnknown = static_cast<IUnknown*>(modern);
        void* canonical = nullptr;
        assert(modernUnknown->QueryInterface(__uuidof(IUnknown), &canonical) == S_OK && canonical == unknown);
        void* legacy = nullptr;
        assert(modernUnknown->QueryInterface(__uuidof(T), &legacy) == S_OK && legacy == object);
        assert(static_cast<T*>(legacy)->Release() == before + 6);
        assert(static_cast<IUnknown*>(canonical)->Release() == before + 5);
        assert(modernUnknown->Release() == before + 4);

        assert(static_cast<T*>(twice)->Release() == before + 3);
        assert(static_cast<IUnknown*>(roundtrip)->Release() == before + 2);
        assert(static_cast<T*>(self)->Release() == before + 1);
        assert(identity->Release() == before);
        assert(Count(object) == before);
    }

    template<class T>
    void ConcurrentIdentity(T* object)
    {
        const ULONG before = Count(object);
        std::thread threads[4];
        for (auto& thread : threads)
            thread = std::thread([=] {
                for (unsigned i = 0; i < 2000; ++i)
                {
                    IUnknown* unknown = nullptr;
                    void* raw = nullptr;
                    object->AddRef();
                    assert(object->QueryInterface(__uuidof(IUnknown), &raw) == S_OK);
                    unknown = static_cast<IUnknown*>(raw);
                    assert(unknown == static_cast<IUnknown*>(object));
                    raw = nullptr;
                    assert(unknown->QueryInterface(__uuidof(T), &raw) == S_OK && raw == object);
                    static_cast<T*>(raw)->Release();
                    unknown->Release();
                    object->Release();
                }
            });
        for (auto& thread : threads) thread.join();
        assert(Count(object) == before);
    }

    void CALLBACK Enumerated(GameInputCallbackToken, void* context, IGameInputDevice* device,
        uint64_t, GameInputDeviceStatus current, GameInputDeviceStatus)
    {
        auto& retained = *static_cast<IGameInputDevice**>(context);
        if (!retained && (current & GameInputDeviceConnected))
        {
            device->AddRef(); // callback's argument itself is borrowed
            retained = device;
        }
    }

    IGameInputDevice* RetainOneDevice(IGameInput& input, bool multi)
    {
        IGameInputDevice* device = nullptr;
        GameInputCallbackToken token = 0;
        assert(input.RegisterDeviceCallback(nullptr, GameInputKindGamepad,
            GameInputDeviceConnected, GameInputBlockingEnumeration, &device, Enumerated, &token) == S_OK);
        assert(device && token);
        if (multi)
        {
            input.StopCallback(token);
            assert(input.UnregisterCallback(token, 1000000));
        }
        return device;
    }

    void Legacy()
    {
        GameInputEngine engine(false, Poll, Output);
        IGameInput* input = &engine;
        assert(input->AddRef() == 2);
        Identity(input, __uuidof(IGameInputDevice), v1Input);
        auto* device = RetainOneDevice(*input, false);
        assert(Count(device) == 2); // owner + callback-retained reference
        Identity(device, __uuidof(IGameInputReading), v1Device);
        IGameInputReading* first = nullptr;
        IGameInputReading* second = nullptr;
        IGameInputReading* next = nullptr;
        assert(input->GetCurrentReading(GameInputKindGamepad, device, &first) == S_OK && first);
        assert(Count(first) == 2);
        assert(input->GetCurrentReading(GameInputKindGamepad, device, &second) == S_OK && second == first);
        GameInputGamepadState state{};
        assert(first->GetGamepadState(&state));
        assert(input->GetNextReading(first, GameInputKindGamepad, device, &next) == S_OK && next == first);
        assert(Count(first) == 4); // binding + three acquired references
        Identity(first, __uuidof(IGameInput), v1Reading);
        ConcurrentIdentity(input);
        ConcurrentIdentity(device);
        ConcurrentIdentity(first);

        IGameInputDevice* fromReading = nullptr;
        first->GetDevice(&fromReading);
        assert(fromReading == device && Count(device) == 3);
        assert(fromReading->Release() == 2);
        assert(next->Release() == 3);
        assert(second->Release() == 2);

        // A dropped input client reference must not invalidate retained children.
        assert(input->Release() == 1);
        assert(device->GetDeviceInfo() && first->GetGamepadState(&state));
        assert(first->Release() == 1);
        assert(device->Release() == 1);
        // Anchor remains valid even when there are no client references.
        assert(input->AddRef() == 2);
        assert(input->Release() == 1);
    }

    void Multi()
    {
        assert(liveSnapshots == 0);
        {
            GameInputEngine engine(true, Poll, Output);
            IGameInput* input = &engine;
            assert(input->AddRef() == 2);
            Identity(input, __uuidof(IGameInputDevice), v1Input);
            auto* device = RetainOneDevice(*input, true);
            Identity(device, __uuidof(IGameInputReading), v1Device);
            IGameInputDevice* found = nullptr;
            assert(input->FindDeviceFromId(&device->GetDeviceInfo()->deviceId, &found) == S_OK && found == device);
            assert(Count(device) == 3);
            assert(found->Release() == 2);

            IGameInputReading* held = nullptr;
            assert(input->GetCurrentReading(GameInputKindGamepad, device, &held) == S_OK && held);
            assert(Count(held) == 3); // latest + history + caller
            assert(Count(device) == 3); // binding + callback + snapshot
            Identity(held, __uuidof(IGameInput), v1Reading);
            ConcurrentIdentity(held);
            const auto time = held->GetTimestamp();
            GameInputGamepadState original{};
            assert(held->GetGamepadState(&original));
            IGameInputDevice* owner = nullptr;
            held->GetDevice(&owner);
            assert(owner == device && Count(device) == 4 && owner->Release() == 3);

            // Evict the first reading from both cache and bounded history. The
            // client's retained reference must still preserve the exact sample.
            for (unsigned i = 0; i < 100; ++i)
            {
                IGameInputReading* r = nullptr;
                assert(input->GetCurrentReading(GameInputKindGamepad, device, &r) == S_OK && r);
                r->Release();
            }
            assert(Count(held) == 1);
            GameInputGamepadState still{};
            assert(held->GetTimestamp() == time && held->GetGamepadState(&still) &&
                still.buttons == original.buttons && liveSnapshots <= 69);
            const auto count = liveSnapshots.load();
            const auto devCount = Count(device);
            assert(input->Release() == 1);
            assert(held->Release() == 0); // destruction releases device ref once
            assert(liveSnapshots == count - 1 && Count(device) == devCount - 1);
            assert(device->GetDeviceInfo());
            device->Release(); // all explicit client references released
        }
        assert(liveSnapshots == 0);
    }
}

int main()
{
    SetEnvironmentVariableW(L"GAMEINPUT2XINPUT_LOG", L"0");
    Legacy();
    Multi();
    // Defensive anchor floor and saturation never wrap to zero.
    std::atomic<ULONG> floor{1};
    assert(com_lifetime::ReleaseAnchored(floor) == 1);
    const ULONG max = (std::numeric_limits<ULONG>::max)();
    std::atomic<ULONG> saturated{max - 1};
    assert(com_lifetime::RetainAnchored(saturated) == max);
    assert(com_lifetime::RetainAnchored(saturated) == max);
    assert(com_lifetime::ReleaseAnchored(saturated) == max);
    std::puts("COM v0 identity, owned references, 32000 concurrent identity round trips, snapshot eviction/destruction and anchor guards passed.");
}
