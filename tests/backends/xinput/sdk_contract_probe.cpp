// Build this client separately against each header. No GameInput runtime is linked.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#if defined(LOCAL_GAMEINPUT_V0)
#include "../../../backends/xinput/integration/gameinput.h"
#else
#include <GameInput.h>
#endif
#include <cstdio>
#include <type_traits>
#include <utility>

#if defined(EXPECT_GAMEINPUT_V1)
#if !defined(GAMEINPUT_API_VERSION) || GAMEINPUT_API_VERSION != 1
#error Expected the official v1 GameInput header
#endif
using namespace GameInput::v1;
static_assert(std::is_same<decltype(std::declval<IGameInputDevice*>()->
    GetDeviceInfo(static_cast<const GameInputDeviceInfo**>(nullptr))), HRESULT>::value,
    "v1 GetDeviceInfo signature");
static_assert(std::is_same<decltype(std::declval<IGameInput*>()->
    UnregisterCallback(GameInputCallbackToken{})), bool>::value,
    "v1 UnregisterCallback signature");
#else
#if defined(GAMEINPUT_API_VERSION) && GAMEINPUT_API_VERSION != 0
#error Expected a legacy GameInput v0 header
#endif
static_assert(std::is_same<decltype(std::declval<IGameInputDevice*>()->
    GetDeviceInfo()), const GameInputDeviceInfo*>::value, "v0 GetDeviceInfo signature");
static_assert(std::is_same<decltype(std::declval<IGameInput*>()->
    UnregisterCallback(GameInputCallbackToken{}, uint64_t{})), bool>::value,
    "v0 UnregisterCallback signature");
static_assert(std::is_same<decltype(std::declval<IGameInputReading*>()->
    GetSequenceNumber(GameInputKindGamepad)), uint64_t>::value,
    "v0 GetSequenceNumber signature");
#endif

static void PrintIid(const char* type, const IID& id)
{
    std::printf("%s IID=%08lX-%04X-%04X-", type, static_cast<unsigned long>(id.Data1),
        static_cast<unsigned>(id.Data2), static_cast<unsigned>(id.Data3));
    for (unsigned i = 0; i < 8; ++i)
    {
        if (i == 2) std::putchar('-');
        std::printf("%02X", static_cast<unsigned>(id.Data4[i]));
    }
    std::putchar('\n');
}

#define REPORT_TYPE(T) std::printf(#T " size=%zu align=%zu\n", sizeof(T), alignof(T))
#define REPORT_IID(T) PrintIid(#T, __uuidof(T))

int main()
{
    std::printf("pointer size=%zu\n", sizeof(void*));
    REPORT_IID(IGameInput);
    REPORT_IID(IGameInputDevice);
    REPORT_IID(IGameInputReading);
    REPORT_TYPE(GameInputKind);
    REPORT_TYPE(GameInputDeviceInfo);
    REPORT_TYPE(GameInputGamepadState);
    REPORT_TYPE(GameInputRumbleParams);
    REPORT_TYPE(GameInputCallbackToken);
    std::printf("GameInputKindGamepad=0x%08X\n", static_cast<unsigned>(GameInputKindGamepad));
}
