#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "../steam_rumble.h"
#include <cassert>
#include <cstdio>

namespace
{
    int instance = 0;
    bool available = true;
    int type = steam_rumble::XboxOne;
    steam_rumble::InputHandle handle = 9;
    unsigned short channels[4] = {};
    unsigned calls = 0;
    void* __cdecl MockGetInterface() { return available ? &instance : nullptr; }
    steam_rumble::InputHandle __cdecl MockGetController(void* self, int slot)
    {
        assert(self == &instance);
        return slot == 1 ? handle : 0;
    }
    int __cdecl MockGetType(void* self, steam_rumble::InputHandle id)
    {
        assert(self == &instance && id == handle);
        return type;
    }
    void __cdecl MockVibrate(void* self, steam_rumble::InputHandle id,
        unsigned short low, unsigned short high, unsigned short left, unsigned short right)
    {
        assert(self == &instance && id == handle);
        channels[0] = low; channels[1] = high;
        channels[2] = left; channels[3] = right;
        ++calls;
    }
}

int main()
{
    using namespace steam_rumble;
    const Api api{MockGetInterface, MockGetController, MockGetType, MockVibrate};
    const Api incomplete{MockGetInterface, MockGetController, MockGetType, nullptr};
    assert(!Dispatch(incomplete, 1, 1, 1, 1, 1));
    assert(!Dispatch(api, -1, 1, 1, 1, 1));
    assert(!Dispatch(api, 4, 1, 1, 1, 1));
    available = false;
    assert(!Dispatch(api, 1, 1, 1, 1, 1));
    available = true;
    assert(!Dispatch(api, 0, 1, 1, 1, 1));
    type = 0;
    assert(!Dispatch(api, 1, 1, 1, 1, 1));
    type = XboxOne;
    assert(calls == 0);
    assert(Dispatch(api, 1, 1.0f, 0.5f, 0.25f, 0.0f));
    assert(calls == 1 && channels[0] == 65535 && channels[1] == 32768 &&
        channels[2] == 16384 && channels[3] == 0);
    assert(Dispatch(api, 1, 0, 0, 0, 0));
    assert(calls == 2 && channels[0] == 0 && channels[1] == 0 &&
        channels[2] == 0 && channels[3] == 0);
    // In a fresh test process without Steam, the optional runtime adapter fails closed.
    SetEnvironmentVariableW(L"GAMEINPUT2XINPUT_STEAM_RUMBLE", L"1");
    assert(!TryRumble(1, 1, 1, 1, 1));
    std::puts("Steam rumble routing and missing-module fallback tests passed");
    return 0;
}
