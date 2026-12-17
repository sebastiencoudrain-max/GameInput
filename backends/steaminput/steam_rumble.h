#pragma once
#include <windows.h>
#include <cstdint>
#include "input_math.h"

// Experimental, opt-in adapter. Uses only public Steamworks flat API exports
// from the game's already-loaded module, not SteamInternal_* or a bundled SDK.
namespace steam_rumble
{
    using InputHandle = std::uint64_t;
    using GetInterface = void* (__cdecl*)();
    using GetController = InputHandle (__cdecl*)(void*, int);
    using GetType = int (__cdecl*)(void*, InputHandle);
    using Vibrate = void (__cdecl*)(void*, InputHandle, unsigned short, unsigned short,
        unsigned short, unsigned short);

    // ESteamInputType::k_ESteamInputType_XBoxOneController in SteamInput006.
    constexpr int XboxOne = 3;

    struct Api
    {
        GetInterface getInterface;
        GetController getController;
        GetType getType;
        Vibrate vibrate;
    };

    // The game owns Steam Input initialization and shutdown. An unavailable
    // interface, unmapped slot or unsupported type leaves classic XInput intact.
    inline bool Dispatch(const Api& api, int slot, float low, float high,
        float left, float right) noexcept
    {
        if (slot < 0 || slot >= 4 || !api.getInterface || !api.getController ||
            !api.getType || !api.vibrate)
            return false;
        void* input = api.getInterface();
        if (!input)
            return false;
        const auto handle = api.getController(input, slot);
        if (!handle || api.getType(input, handle) != XboxOne)
            return false;
        api.vibrate(input, handle, input_math::MotorSpeed(low, 0.0f),
            input_math::MotorSpeed(high, 0.0f), input_math::MotorSpeed(left, 0.0f),
            input_math::MotorSpeed(right, 0.0f));
        return true;
    }

    inline bool Enabled() noexcept
    {
        static const bool enabled = []() noexcept {
            wchar_t value[2] = {};
            return GetEnvironmentVariableW(L"GAMEINPUT2XINPUT_STEAM_RUMBLE", value, 2) == 1
                && value[0] == L'1';
        }();
        return enabled;
    }

    inline bool TryRumble(int slot, float low, float high, float left, float right) noexcept
    {
        if (!Enabled())
            return false;
#ifdef _WIN64
        const wchar_t* moduleName = L"steam_api64.dll";
#else
        const wchar_t* moduleName = L"steam_api.dll";
#endif
        HMODULE module = nullptr;
        // GetModuleHandleEx only references an existing module; it never loads Steam.
        if (!GetModuleHandleExW(0, moduleName, &module))
            return false;
        struct ModuleRef
        {
            HMODULE handle;
            ~ModuleRef() { FreeLibrary(handle); }
        } ref{module};

        const Api api = {
            reinterpret_cast<GetInterface>(GetProcAddress(module, "SteamAPI_SteamInput_v006")),
            reinterpret_cast<GetController>(GetProcAddress(module, "SteamAPI_ISteamInput_GetControllerForGamepadIndex")),
            reinterpret_cast<GetType>(GetProcAddress(module, "SteamAPI_ISteamInput_GetInputTypeForHandle")),
            reinterpret_cast<Vibrate>(GetProcAddress(module, "SteamAPI_ISteamInput_TriggerVibrationExtended"))
        };
        return Dispatch(api, slot, low, high, left, right);
    }
}
