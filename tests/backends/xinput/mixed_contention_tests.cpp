// Mixed read/output/status contention regression, using production code.
#define GAMEINPUT_SNAPSHOT_TEST
#include "../../../backends/xinput/integration/dllmain.cpp"
#include <cassert>
#include <thread>
#include <cstdio>

namespace {
    std::atomic<unsigned> inBackend{0};
    struct BackendGuard {
        BackendGuard() { assert(inBackend.fetch_add(1) == 0); }
        ~BackendGuard() { assert(inBackend.fetch_sub(1) == 1); }
    };
    DWORD packets[4]{};
    unsigned outputs[4]{};
    XINPUT_VIBRATION last[4]{};
    const WORD buttons[4] = {XINPUT_GAMEPAD_A, XINPUT_GAMEPAD_B, XINPUT_GAMEPAD_X, XINPUT_GAMEPAD_Y};
    const GameInputGamepadButtons mapped[4] = {GameInputGamepadA, GameInputGamepadB, GameInputGamepadX, GameInputGamepadY};
    DWORD WINAPI Poll(DWORD slot, XINPUT_STATE* s) {
        BackendGuard guard;
        assert(slot < 4);
        *s = {};
        s->dwPacketNumber = ++packets[slot];
        s->Gamepad.wButtons = buttons[slot];
        s->Gamepad.sThumbLX = static_cast<SHORT>((slot+1)*5000);
        return ERROR_SUCCESS;
    }
    DWORD WINAPI Output(DWORD slot, XINPUT_VIBRATION* v) {
        BackendGuard guard;
        assert(slot < 4);
        ++outputs[slot];
        last[slot] = *v;
        return ERROR_SUCCESS;
    }
    struct Inventory { IGameInputDevice* devices[4]{}; unsigned count=0; };
    void CALLBACK Enumerated(GameInputCallbackToken, void* context, IGameInputDevice* d,
        uint64_t, GameInputDeviceStatus, GameInputDeviceStatus) {
        auto& inv = *static_cast<Inventory*>(context);
        assert(inv.count < 4);
        inv.devices[inv.count++] = d;
    }
    Inventory Enumerate(GameInputEngine& input) {
        Inventory inv;
        GameInputCallbackToken token=0;
        assert(SUCCEEDED(input.RegisterDeviceCallback(nullptr,GameInputKindGamepad,
            GameInputDeviceConnected,GameInputBlockingEnumeration,&inv,Enumerated,&token)));
        input.StopCallback(token);
        input.UnregisterCallback(token, 1000000);
        return inv;
    }
    void Read(GameInputEngine& input, IGameInputDevice* d, unsigned slot) {
        IGameInputReading* r=nullptr;
        assert(SUCCEEDED(input.GetCurrentReading(GameInputKindGamepad,d,&r)) && r);
        GameInputGamepadState s{};
        assert(r->GetGamepadState(&s));
        assert(s.buttons==mapped[slot] && s.leftThumbstickX==input_math::NormalizeAxis(static_cast<SHORT>((slot+1)*5000)));
        r->Release();
    }
}
int main() {
    SetEnvironmentVariableW(L"GAMEINPUT2XINPUT_LOG",L"0");
    {
        GameInputEngine input(true,Poll,Output);
        const auto inv=Enumerate(input);
        assert(inv.count==4);
        std::atomic<bool> go{false};
        std::thread readers[4];
        for(unsigned slot=0;slot<4;++slot)
            readers[slot]=std::thread([&,slot] {
                while(!go.load(std::memory_order_acquire)) std::this_thread::yield();
                for(unsigned n=0;n<20000;++n) Read(input,inv.devices[slot],slot);
            });
        std::thread output([&]{
            while(!go.load(std::memory_order_acquire)) std::this_thread::yield();
            for(unsigned n=0;n<5000;++n)
                for(unsigned slot=0;slot<4;++slot) {
                    GameInputRumbleParams p{};
                    p.lowFrequency=static_cast<float>(slot+1)/4.f;
                    inv.devices[slot]->SetRumbleState(&p);
                    inv.devices[slot]->SetRumbleState(nullptr);
                }
        });
        std::thread status([&]{
            while(!go.load(std::memory_order_acquire)) std::this_thread::yield();
            for(unsigned n=0;n<5000;++n)
                for(auto* d:inv.devices) assert(d->GetDeviceStatus()==GameInputDeviceConnected);
        });
        go.store(true,std::memory_order_release);
        for(auto& t:readers)t.join();
        output.join();status.join();
        for(unsigned slot=0;slot<4;++slot) {
            assert(outputs[slot]==10000);
            assert(last[slot].wLeftMotorSpeed==0 && last[slot].wRightMotorSpeed==0);
        }
        assert(inBackend==0 && liveSnapshots<=68);
    }
    assert(liveSnapshots==0);
    // Preserve the single-device mode and its serialized routing.
    {
        GameInputEngine input(false,Poll,Output);
        auto inv=Enumerate(input);
        assert(inv.count==1);
        Read(input,inv.devices[0],0);
        inv.devices[0]->SetRumbleState(nullptr);
        assert(outputs[0]==10001);
    }
    std::puts("80000 reads, 40000 rumble commands, 20000 status calls: routing, serialization and teardown passed.");
}
