// Guided GameInput probe: asks a person with a real controller to perform
// actions and logs what the loaded GameInput implementation reports (JSONL).
// Works against any DLL exporting GameInputCreate: this project's gameinput.dll,
// or the Microsoft runtime by explicit path. No game injection, no network.
// No personal data is logged (no user/machine name, no full paths, no device ids).
// Uses the project's v0 ABI header, like tools/gameinput_test.cpp.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "../../backends/xinput/integration/gameinput.h"
#include <windows.h>
#include <conio.h>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <algorithm>
#include <cmath>
#include <cwchar>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>
#include <mutex>
#include <fstream>
#include <iterator>
#include <functional>
#include "guided_probe_core.h"

using namespace guided;

namespace
{
    using CreateFn = HRESULT (WINAPI*)(IGameInput**);
    constexpr unsigned MaxDevices = 16;
    constexpr const char* ProbeVersion = "1";
    volatile LONG g_interrupted = 0;
    ULONGLONG g_t0 = 0;

    BOOL WINAPI OnConsoleControl(DWORD type)
    {
        if (type == CTRL_C_EVENT || type == CTRL_BREAK_EVENT)
        {
            InterlockedExchange(&g_interrupted, 1);
            return TRUE;
        }
        return FALSE;
    }
    bool Interrupted() { return InterlockedCompareExchange(&g_interrupted, 0, 0) != 0; }
    long long NowMs() { return static_cast<long long>(GetTickCount64() - g_t0); }

    // ---------------------------------------------------------- inventory
    struct Entry { IGameInputDevice* device = nullptr; bool connected = false; };

    struct Inventory
    {
        std::mutex mutex;
        Entry entries[MaxDevices];
        unsigned count = 0;
        bool overflow = false;
        unsigned events = 0;
        DWORD lastThread = 0;
        std::vector<std::string> log;
    };

    void CALLBACK OnDevice(GameInputCallbackToken, void* context, IGameInputDevice* device,
        uint64_t, GameInputDeviceStatus current, GameInputDeviceStatus)
    {
        if (!device || !context) return;
        auto& inv = *static_cast<Inventory*>(context);
        std::lock_guard<std::mutex> lock(inv.mutex);
        inv.lastThread = GetCurrentThreadId();
        ++inv.events;
        const bool connected = (current & GameInputDeviceConnected) != 0;
        char b[64];
        std::snprintf(b, sizeof(b), "%s@%lld", connected ? "connected" : "disconnected", NowMs());
        inv.log.push_back(b);
        for (unsigned i = 0; i < inv.count; ++i)
            if (inv.entries[i].device == device) { inv.entries[i].connected = connected; return; }
        if (!connected) return;
        if (inv.count == MaxDevices) { inv.overflow = true; return; }
        device->AddRef(); // callback pointer is borrowed: retain explicitly
        inv.entries[inv.count].device = device;
        inv.entries[inv.count].connected = true;
        ++inv.count;
    }

    // ------------------------------------------------------------- output
    struct Out
    {
        std::FILE* file = nullptr;
        Tally tally;
        void line(const JsonLine& j)
        {
            if (!file) return;
            const std::string s = j.finish();
            std::fprintf(file, "%s\n", s.c_str());
            std::fflush(file);
        }
        void result(const char* scenario, const char* id, Verdict v, const JsonLine& extra = JsonLine())
        {
            tally.add(v);
            JsonLine j;
            j.str("type", "result").str("scenario", scenario).str("id", id)
             .str("verdict", verdictName(v)).num("t_ms", NowMs());
            j.merge(extra);
            line(j);
            std::printf("  [%s] %s/%s\n", verdictName(v), scenario, id);
        }
        void note(const char* scenario, const char* id, const JsonLine& extra)
        {
            JsonLine j;
            j.str("type", "note").str("scenario", scenario).str("id", id).num("t_ms", NowMs());
            j.merge(extra);
            line(j);
        }
    };

    struct Ctx
    {
        IGameInput* input = nullptr;
        Inventory* inv = nullptr;
        Out* out = nullptr;
        IGameInputDevice* device = nullptr; // device under test
        unsigned timeoutMs = 10000;
        bool rumble = true;
    };

    // ------------------------------------------------------------ helpers
    struct Sample
    {
        HRESULT hr = E_FAIL;
        bool available = false;
        GameInputGamepadState state = {};
        uint64_t seq = 0, ts = 0;
    };

    Sample ReadNow(Ctx& c)
    {
        Sample s;
        IGameInputReading* r = nullptr;
        s.hr = c.input->GetCurrentReading(GameInputKindGamepad, c.device, &r);
        if (SUCCEEDED(s.hr) && r)
        {
            s.available = r->GetGamepadState(&s.state);
            s.seq = r->GetSequenceNumber(GameInputKindGamepad);
            s.ts = r->GetTimestamp();
            r->Release();
        }
        return s;
    }

    // Returns 's' if the person pressed s (skip), 0 otherwise.
    int PollKey()
    {
        while (_kbhit())
        {
            const int ch = _getch();
            if (ch == 's' || ch == 'S') return 's';
        }
        return 0;
    }

    struct WaitResult { bool matched = false, skipped = false; long long reactMs = 0; Sample at; float maxAbs = 0; };

    WaitResult WaitFor(Ctx& c, const std::function<bool(const GameInputGamepadState&)>& pred,
        const std::function<float(const GameInputGamepadState&)>& magnitude)
    {
        WaitResult w;
        const ULONGLONG start = GetTickCount64();
        while (!Interrupted())
        {
            if (PollKey() == 's') { w.skipped = true; return w; }
            const Sample s = ReadNow(c);
            if (s.hr == S_OK && s.available)
            {
                if (magnitude) w.maxAbs = std::max(w.maxAbs, magnitude(s.state));
                if (pred(s.state))
                {
                    w.matched = true; w.at = s;
                    w.reactMs = static_cast<long long>(GetTickCount64() - start);
                    return w;
                }
            }
            if (GetTickCount64() - start > c.timeoutMs) return w;
            Sleep(4);
        }
        return w;
    }

    // Wait until everything is released so the next step starts clean.
    void WaitNeutral(Ctx& c)
    {
        const ULONGLONG start = GetTickCount64();
        while (!Interrupted() && GetTickCount64() - start < 5000)
        {
            const Sample s = ReadNow(c);
            if (s.hr == S_OK && s.available && s.state.buttons == 0 &&
                std::fabs(s.state.leftTrigger) < 0.05f && std::fabs(s.state.rightTrigger) < 0.05f &&
                std::fabs(s.state.leftThumbstickX) < 0.2f && std::fabs(s.state.leftThumbstickY) < 0.2f &&
                std::fabs(s.state.rightThumbstickX) < 0.2f && std::fabs(s.state.rightThumbstickY) < 0.2f)
                return;
            Sleep(10);
        }
    }

    Verdict Ask(const char* question)
    {
        for (;;)
        {
            if (Interrupted()) return Verdict::Skip;
            std::printf("  %s [o/n/s] > ", question);
            std::fflush(stdout);
            char buf[64] = {};
            if (!std::fgets(buf, sizeof(buf), stdin)) return Verdict::Skip;
            const Verdict v = parseAnswer(buf);
            if (v != Verdict::Info) return v;
        }
    }

    JsonLine StateFields(const GameInputGamepadState& s)
    {
        JsonLine j;
        j.hex("buttons", s.buttons).str("buttons_names", buttonList(s.buttons))
         .real("lt", s.leftTrigger).real("rt", s.rightTrigger)
         .real("lx", s.leftThumbstickX).real("ly", s.leftThumbstickY)
         .real("rx", s.rightThumbstickX).real("ry", s.rightThumbstickY);
        return j;
    }

    // ---------------------------------------------------------- scenarios
    void Identity(Ctx& c, const wchar_t* dllName, const std::string& dllHash, uint64_t dllSize)
    {
        JsonLine j;
        j.str("type", "session").str("probe_version", ProbeVersion)
         .str("dll_name", [&]{ std::string s; for (const wchar_t* p = dllName; *p; ++p) s.push_back(*p < 128 ? static_cast<char>(*p) : '?'); return s; }())
         .str("dll_sha256", dllHash).unum("dll_size", dllSize)
         .num("process_bits", static_cast<long long>(sizeof(void*) * 8));
        // OS version via RtlGetVersion (not subject to manifest shimming).
        HMODULE nt = GetModuleHandleW(L"ntdll.dll");
        if (nt)
        {
            using RtlGetVersionFn = LONG (WINAPI*)(OSVERSIONINFOW*);
            const auto fn = reinterpret_cast<RtlGetVersionFn>(GetProcAddress(nt, "RtlGetVersion"));
            OSVERSIONINFOW vi = {}; vi.dwOSVersionInfoSize = sizeof(vi);
            if (fn && fn(&vi) == 0)
                j.num("os_major", vi.dwMajorVersion).num("os_minor", vi.dwMinorVersion).num("os_build", vi.dwBuildNumber);
            j.flag("wine", GetProcAddress(nt, "wine_get_version") != nullptr);
        }
        char date[32] = {};
        const std::time_t now = std::time(nullptr);
        std::tm tmv = {};
        gmtime_s(&tmv, &now);
        std::strftime(date, sizeof(date), "%Y-%m-%dT%H:%M:%SZ", &tmv);
        j.str("date_utc", date);
        c.out->line(j);
    }

    void Inventory_(Ctx& c)
    {
        std::puts("\n== Inventaire ==");
        Entry copy[MaxDevices];
        unsigned n;
        {
            std::lock_guard<std::mutex> lock(c.inv->mutex);
            n = c.inv->count;
            for (unsigned i = 0; i < n; ++i) copy[i] = c.inv->entries[i];
        }
        JsonLine j; j.unum("devices", n).flag("overflow", c.inv->overflow);
        c.out->result("inventory", "enumeration", n > 0 ? Verdict::Pass : Verdict::Fail, j);
        for (unsigned i = 0; i < n; ++i)
        {
            const auto* info = copy[i].device->GetDeviceInfo();
            JsonLine d;
            d.unum("index", i + 1).flag("connected", copy[i].connected)
             .hex("status", static_cast<unsigned>(copy[i].device->GetDeviceStatus()));
            if (info && info->infoSize >= sizeof(GameInputDeviceInfo))
            {
                char v[16];
                d.str("vid", (std::snprintf(v, sizeof(v), "%04X", info->vendorId), v));
                d.str("pid", (std::snprintf(v, sizeof(v), "%04X", info->productId), v));
                d.unum("family", static_cast<unsigned>(info->deviceFamily))
                 .hex("kinds", static_cast<unsigned>(info->supportedInput))
                 .hex("rumble_motors", static_cast<unsigned>(info->supportedRumbleMotors));
            }
            else d.flag("info_available", false);
            c.out->note("inventory", "device", d);
            std::printf("  appareil #%u: %s\n", i + 1, copy[i].connected ? "connecte" : "deconnecte");
        }
        // First reading, to detect "listed but no data".
        if (c.device)
        {
            const Sample s = ReadNow(c);
            JsonLine r; r.hex("hr", static_cast<unsigned>(s.hr)).flag("available", s.available);
            c.out->result("inventory", "first_reading", (s.hr == S_OK && s.available) ? Verdict::Pass : Verdict::Fail, r);
        }
    }

    struct InputStep { const char* id; const char* text; std::function<bool(const GameInputGamepadState&)> pred; std::function<float(const GameInputGamepadState&)> mag; };

    void Inputs(Ctx& c)
    {
        std::puts("\n== Entrees guidees (s = passer l'etape, 10 s par etape) ==");
        std::vector<InputStep> steps;
        auto button = [&](const char* id, const char* text, uint32_t mask) {
            steps.push_back({id, text, [mask](const GameInputGamepadState& s){ return (s.buttons & mask) == mask; }, nullptr});
        };
        button("A", "Appuyez sur A", 0x4);
        button("B", "Appuyez sur B", 0x8);
        button("X", "Appuyez sur X", 0x10);
        button("Y", "Appuyez sur Y", 0x20);
        button("Menu", "Appuyez sur MENU (Start)", 0x1);
        button("View", "Appuyez sur VIEW (Back/Select)", 0x2);
        button("LB", "Appuyez sur LB (gachette haute gauche)", 0x400);
        button("RB", "Appuyez sur RB (gachette haute droite)", 0x800);
        button("L3", "Cliquez le stick GAUCHE (L3)", 0x1000);
        button("R3", "Cliquez le stick DROIT (R3)", 0x2000);
        button("DPadUp", "Croix directionnelle HAUT", 0x40);
        button("DPadDown", "Croix directionnelle BAS", 0x80);
        button("DPadLeft", "Croix directionnelle GAUCHE", 0x100);
        button("DPadRight", "Croix directionnelle DROITE", 0x200);
        auto axis = [&](const char* id, const char* text, float GameInputGamepadState::*field, bool positive) {
            steps.push_back({id, text,
                [field, positive](const GameInputGamepadState& s){ const float v = s.*field; return positive ? v >= 0.9f : v <= -0.9f; },
                [field, positive](const GameInputGamepadState& s){ const float v = s.*field; return positive ? v : -v; }});
        };
        axis("LS_right", "Stick GAUCHE a fond a DROITE", &GameInputGamepadState::leftThumbstickX, true);
        axis("LS_left", "Stick GAUCHE a fond a GAUCHE", &GameInputGamepadState::leftThumbstickX, false);
        axis("LS_up", "Stick GAUCHE a fond en HAUT", &GameInputGamepadState::leftThumbstickY, true);
        axis("LS_down", "Stick GAUCHE a fond en BAS", &GameInputGamepadState::leftThumbstickY, false);
        axis("RS_right", "Stick DROIT a fond a DROITE", &GameInputGamepadState::rightThumbstickX, true);
        axis("RS_left", "Stick DROIT a fond a GAUCHE", &GameInputGamepadState::rightThumbstickX, false);
        axis("RS_up", "Stick DROIT a fond en HAUT", &GameInputGamepadState::rightThumbstickY, true);
        axis("RS_down", "Stick DROIT a fond en BAS", &GameInputGamepadState::rightThumbstickY, false);
        steps.push_back({"LT_full", "Gachette GAUCHE (LT) a fond", [](const GameInputGamepadState& s){ return s.leftTrigger >= 0.95f; }, [](const GameInputGamepadState& s){ return s.leftTrigger; }});
        steps.push_back({"RT_full", "Gachette DROITE (RT) a fond", [](const GameInputGamepadState& s){ return s.rightTrigger >= 0.95f; }, [](const GameInputGamepadState& s){ return s.rightTrigger; }});
        steps.push_back({"LT_half", "Gachette GAUCHE (LT) a moitie (environ 50 %), puis maintenez", [](const GameInputGamepadState& s){ return s.leftTrigger >= 0.35f && s.leftTrigger <= 0.65f; }, [](const GameInputGamepadState& s){ return s.leftTrigger; }});
        steps.push_back({"RT_half", "Gachette DROITE (RT) a moitie (environ 50 %), puis maintenez", [](const GameInputGamepadState& s){ return s.rightTrigger >= 0.35f && s.rightTrigger <= 0.65f; }, [](const GameInputGamepadState& s){ return s.rightTrigger; }});

        for (const auto& st : steps)
        {
            if (Interrupted()) break;
            WaitNeutral(c);
            std::printf("\n-> %s\n", st.text);
            const WaitResult w = WaitFor(c, st.pred, st.mag);
            JsonLine j;
            if (w.matched)
            {
                j.num("react_ms", w.reactMs);
                j.merge(StateFields(w.at.state));
                c.out->result("inputs", st.id, Verdict::Pass, j);
            }
            else if (w.skipped) c.out->result("inputs", st.id, Verdict::Skip);
            else
            {
                j.real("max_magnitude_seen", w.maxAbs);
                c.out->result("inputs", st.id, Verdict::Fail, j);
            }
        }
        WaitNeutral(c);
    }

    void Hold(Ctx& c)
    {
        std::puts("\n== Maintien 3 s ==");
        std::puts("-> Maintenez le bouton A enfonce pendant 3 secondes (s = passer)");
        const WaitResult w = WaitFor(c, [](const GameInputGamepadState& s){ return (s.buttons & 0x4) != 0; }, nullptr);
        if (!w.matched) { c.out->result("hold", "A_3s", w.skipped ? Verdict::Skip : Verdict::Fail); return; }
        const ULONGLONG start = GetTickCount64();
        unsigned samples = 0, drops = 0, distinctSeq = 0, seqBackwards = 0, tsBackwards = 0, errors = 0;
        uint64_t lastSeq = 0, lastTs = 0; bool first = true;
        ULONGLONG lastChange = start, maxGap = 0;
        while (!Interrupted() && GetTickCount64() - start < 3000)
        {
            const Sample s = ReadNow(c);
            ++samples;
            if (s.hr != S_OK || !s.available) { ++errors; Sleep(2); continue; }
            if (!(s.state.buttons & 0x4)) ++drops;
            if (first) { lastSeq = s.seq; lastTs = s.ts; first = false; }
            else
            {
                if (s.seq != lastSeq)
                {
                    ++distinctSeq;
                    if (s.seq < lastSeq) ++seqBackwards;
                    const ULONGLONG now = GetTickCount64();
                    maxGap = std::max<ULONGLONG>(maxGap, now - lastChange);
                    lastChange = now;
                }
                if (s.ts < lastTs) ++tsBackwards;
                lastSeq = s.seq; lastTs = s.ts;
            }
            Sleep(2);
        }
        // Temporal read 50 ms in the past (informative only).
        const Sample cur = ReadNow(c);
        HRESULT thr = E_FAIL; bool tAvail = false;
        if (cur.hr == S_OK && cur.ts > 50000)
        {
            IGameInputReading* r = nullptr;
            thr = c.input->GetTemporalReading(cur.ts - 50000, c.device, &r);
            if (SUCCEEDED(thr) && r) { GameInputGamepadState st = {}; tAvail = r->GetGamepadState(&st); r->Release(); }
        }
        JsonLine j;
        j.unum("samples", samples).unum("button_drops", drops).unum("read_errors", errors)
         .unum("distinct_sequences", distinctSeq).unum("sequence_backwards", seqBackwards)
         .unum("timestamp_backwards", tsBackwards).num("max_gap_between_sequence_changes_ms", static_cast<long long>(maxGap))
         .hex("temporal_hr", static_cast<unsigned>(thr)).flag("temporal_available", tAvail);
        const bool ok = drops == 0 && errors == 0 && seqBackwards == 0 && tsBackwards == 0 && !Interrupted();
        c.out->result("hold", "A_3s", ok ? Verdict::Pass : Verdict::Fail, j);
        WaitNeutral(c);
    }

    void StopRumble(Ctx& c)
    {
        if (!c.device) return;
        const GameInputRumbleParams stop = {};
        c.device->SetRumbleState(&stop);
        c.device->SetRumbleState(nullptr);
    }

    void Rumble(Ctx& c)
    {
        std::puts("\n== Vibrations (faible intensite 30 %) ==");
        if (!c.rumble) { c.out->result("rumble", "all", Verdict::Skip); return; }
        const auto* info = c.device->GetDeviceInfo();
        const unsigned motors = (info && info->infoSize >= sizeof(GameInputDeviceInfo))
            ? static_cast<unsigned>(info->supportedRumbleMotors) : 0u;
        struct M { const char* id; const char* label; unsigned bit; float GameInputRumbleParams::*field; };
        const M list[] = {
            {"low", "moteur basse frequence (gros moteur)", 1, &GameInputRumbleParams::lowFrequency},
            {"high", "moteur haute frequence (petit moteur)", 2, &GameInputRumbleParams::highFrequency},
            {"left_trigger", "moteur gachette gauche", 4, &GameInputRumbleParams::leftTrigger},
            {"right_trigger", "moteur gachette droite", 8, &GameInputRumbleParams::rightTrigger}};
        for (const auto& m : list)
        {
            if (Interrupted()) break;
            if (!(motors & m.bit)) { c.out->result("rumble", m.id, Verdict::Skip, JsonLine().str("reason", "not_advertised")); continue; }
            GameInputRumbleParams p = {};
            p.*m.field = 0.3f;
            std::printf("\n-> Vibration %s pendant 1,5 s. Tenez la manette.\n", m.label);
            c.device->SetRumbleState(&p);
            const ULONGLONG start = GetTickCount64();
            while (!Interrupted() && GetTickCount64() - start < 1500) Sleep(10);
            StopRumble(c);
            const Verdict v = Ask("Avez-vous senti cette vibration ?");
            c.out->result("rumble", m.id, v);
        }
        if (Interrupted() || !(motors & 1)) { StopRumble(c); return; }

        // Constant rumble set ONCE: does it last the whole 3 s, or stop early?
        std::puts("\n-> Vibration constante (une seule commande, aucun renouvellement) pendant 3 s.");
        std::puts("   Comptez mentalement. Notez si elle s'arrete avant la fin.");
        GameInputRumbleParams p = {}; p.lowFrequency = 0.3f;
        c.device->SetRumbleState(&p);
        const ULONGLONG start = GetTickCount64();
        while (!Interrupted() && GetTickCount64() - start < 3000) Sleep(10);
        StopRumble(c);
        const Verdict v = Ask("La vibration a-t-elle dure les 3 s completes ?");
        c.out->result("rumble", "constant_3s_set_once", v);
        StopRumble(c);
    }

    void Hotplug(Ctx& c)
    {
        std::puts("\n== Debranchement / rebranchement ==");
        std::puts("-> Debranchez la manette (filaire) ou eteignez-la. (s = passer, 30 s)");
        const ULONGLONG start = GetTickCount64();
        bool gone = false; HRESULT goneHr = S_OK; GameInputDeviceStatus goneStatus = GameInputDeviceNoStatus;
        while (!Interrupted() && GetTickCount64() - start < 30000)
        {
            if (PollKey() == 's') { c.out->result("hotplug", "unplug", Verdict::Skip); return; }
            const Sample s = ReadNow(c);
            goneStatus = c.device->GetDeviceStatus();
            if (s.hr != S_OK || !s.available || !(goneStatus & GameInputDeviceConnected)) { gone = true; goneHr = s.hr; break; }
            Sleep(20);
        }
        const long long goneMs = static_cast<long long>(GetTickCount64() - start);
        {
            JsonLine j; j.num("detect_ms", goneMs).hex("reading_hr", static_cast<unsigned>(goneHr)).hex("status", static_cast<unsigned>(goneStatus));
            c.out->result("hotplug", "unplug", gone ? Verdict::Pass : Verdict::Fail, j);
        }
        if (!gone) return;
        std::puts("-> Rebranchez / rallumez la manette (30 s).");
        const ULONGLONG start2 = GetTickCount64();
        bool back = false; long long readMs = -1;
        while (!Interrupted() && GetTickCount64() - start2 < 30000)
        {
            if (PollKey() == 's') break;
            const Sample s = ReadNow(c);
            if (s.hr == S_OK && s.available && (c.device->GetDeviceStatus() & GameInputDeviceConnected))
            { back = true; readMs = static_cast<long long>(GetTickCount64() - start2); break; }
            Sleep(20);
        }
        JsonLine j; j.num("first_valid_reading_ms", readMs);
        {
            std::lock_guard<std::mutex> lock(c.inv->mutex);
            j.unum("device_callback_events_total", c.inv->events);
            std::string ev; for (const auto& e : c.inv->log) { if (!ev.empty()) ev += ' '; ev += e; }
            j.str("device_events", ev);
        }
        c.out->result("hotplug", "replug_same_device_object", back ? Verdict::Pass : Verdict::Fail, j);
    }

    // Context outlives the scenario on purpose: a callback may still be running
    // after a timed-out Unregister; it must never touch freed memory.
    struct BlockCtx
    {
        volatile LONG entered = 0, finished = 0;
        volatile DWORD thread = 0;
        DWORD blockMs = 3000;
    };

    void CALLBACK OnBlockingDevice(GameInputCallbackToken, void* context, IGameInputDevice*,
        uint64_t, GameInputDeviceStatus, GameInputDeviceStatus)
    {
        auto* b = static_cast<BlockCtx*>(context);
        if (InterlockedCompareExchange(&b->entered, 1, 0) != 0) return; // block only once
        b->thread = GetCurrentThreadId();
        Sleep(b->blockMs);
        InterlockedExchange(&b->finished, 1);
    }

    void BlockedUnregister(Ctx& c, unsigned long long timeoutUs, const char* id)
    {
        auto* b = new BlockCtx();
        GameInputCallbackToken token = 0;
        const DWORD mainThread = GetCurrentThreadId();
        const ULONGLONG r0 = GetTickCount64();
        const HRESULT hr = c.input->RegisterDeviceCallback(nullptr, GameInputKindGamepad,
            GameInputDeviceConnected, GameInputAsyncEnumeration, b, OnBlockingDevice, &token);
        const long long regMs = static_cast<long long>(GetTickCount64() - r0);
        if (FAILED(hr)) { c.out->result("callbacks", id, Verdict::Fail, JsonLine().hex("register_hr", static_cast<unsigned>(hr))); return; }
        const ULONGLONG w0 = GetTickCount64();
        while (!InterlockedCompareExchange(&b->entered, 0, 0) && GetTickCount64() - w0 < 3000) Sleep(5);
        const bool entered = InterlockedCompareExchange(&b->entered, 0, 0) != 0;
        c.input->StopCallback(token);
        const ULONGLONG u0 = GetTickCount64();
        const bool removed = c.input->UnregisterCallback(token, timeoutUs);
        const long long unregMs = static_cast<long long>(GetTickCount64() - u0);
        const bool finishedAtReturn = InterlockedCompareExchange(&b->finished, 0, 0) != 0;
        JsonLine j;
        j.unum("timeout_us", timeoutUs).num("register_ms", regMs).flag("callback_entered", entered)
         .flag("callback_on_other_thread", entered && b->thread != mainThread)
         .flag("unregister_returned_true", removed).num("unregister_ms", unregMs)
         .flag("callback_finished_when_unregister_returned", finishedAtReturn);
        // Informational: the facts are what we compare against the Microsoft runtime.
        c.out->result("callbacks", id, entered ? Verdict::Info : Verdict::Skip, j);
        // Let a still-running callback finish before moving on (max 6 s). The
        // context is intentionally never freed.
        const ULONGLONG f0 = GetTickCount64();
        while (entered && !InterlockedCompareExchange(&b->finished, 0, 0) && GetTickCount64() - f0 < 6000) Sleep(10);
    }

    void Callbacks(Ctx& c)
    {
        std::puts("\n== Callbacks : UnregisterCallback avec un callback bloque 3 s ==");
        BlockedUnregister(c, 0, "blocked_unregister_timeout_0");
        BlockedUnregister(c, 5000000ull, "blocked_unregister_timeout_5s");
    }

    // ------------------------------------------------------------ arguments
    struct Args
    {
        std::wstring dll, out;
        std::vector<std::string> only;
        unsigned timeoutMs = 10000;
        bool rumble = true, help = false, selftest = false;
    };

    std::vector<std::string> Split(const std::string& s)
    {
        std::vector<std::string> v; std::string cur;
        for (char ch : s) { if (ch == ',') { if (!cur.empty()) v.push_back(cur); cur.clear(); } else cur.push_back(ch); }
        if (!cur.empty()) v.push_back(cur);
        return v;
    }
    std::string Narrow(const std::wstring& w) { std::string s; for (wchar_t ch : w) s.push_back(ch < 128 ? static_cast<char>(ch) : '?'); return s; }

    void Usage()
    {
        std::puts(
            "gameinput_guided_probe <chemin\\gameinput.dll> [options]\n"
            "  --out <fichier.jsonl>   journal (defaut: guided_probe_AAAAMMJJ_HHMMSS.jsonl)\n"
            "  --only a,b,...          sections: inventory,inputs,hold,rumble,hotplug,callbacks\n"
            "  --timeout <secondes>    delai par etape d'entree (defaut 10)\n"
            "  --no-rumble             saute les vibrations\n"
            "  --selftest              verifie les composants internes, sans manette ni DLL\n"
            "  --help\n"
            "Pendant les etapes : touche s = passer. Ctrl+C = arret propre (vibration coupee).\n"
            "Aucune donnee personnelle n'est ecrite. Relisez le journal avant de le partager.");
    }

    bool Wanted(const Args& a, const char* name)
    {
        if (a.only.empty()) return true;
        for (const auto& s : a.only) if (s == name) return true;
        return false;
    }
}

int wmain(int argc, wchar_t** argv)
{
    Args a;
    for (int i = 1; i < argc; ++i)
    {
        const std::wstring arg = argv[i];
        if (arg == L"--help" || arg == L"-h" || arg == L"/?") a.help = true;
        else if (arg == L"--selftest") a.selftest = true;
        else if (arg == L"--no-rumble") a.rumble = false;
        else if (arg == L"--out" && i + 1 < argc) a.out = argv[++i];
        else if (arg == L"--only" && i + 1 < argc) a.only = Split(Narrow(argv[++i]));
        else if (arg == L"--timeout" && i + 1 < argc) { const long v = _wtol(argv[++i]); if (v >= 1 && v <= 120) a.timeoutMs = static_cast<unsigned>(v) * 1000u; }
        else if (arg.size() > 1 && arg[0] == L'-') { std::fprintf(stderr, "Option inconnue.\n"); Usage(); return 2; }
        else a.dll = arg;
    }
    if (a.help) { Usage(); return 0; }
    if (a.selftest)
    {
        const bool ok = sha256Hex("abc", 3) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"
            && JsonLine().str("k", "v\"").finish() == "{\"k\":\"v\\\"\"}"
            && parseAnswer("oui") == Verdict::Pass && buttonList(0x4) == "A"
            && sizeof(GameInputGamepadState) == 28;
        std::puts(ok ? "selftest: OK" : "selftest: ECHEC");
        return ok ? 0 : 1;
    }
    if (a.dll.empty()) { Usage(); return 2; }

    // Read the DLL for hashing (identity of what was tested).
    std::string hash; uint64_t size = 0;
    {
        std::ifstream f(a.dll.c_str(), std::ios::binary);
        if (!f) { std::fprintf(stderr, "Impossible de lire la DLL.\n"); return 2; }
        std::vector<char> data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        size = data.size();
        hash = sha256Hex(data.data(), data.size());
    }
    if (a.out.empty())
    {
        wchar_t name[64];
        const std::time_t now = std::time(nullptr);
        std::tm tmv = {};
        localtime_s(&tmv, &now);
        std::wcsftime(name, 64, L"guided_probe_%Y%m%d_%H%M%S.jsonl", &tmv);
        a.out = name;
    }
    std::FILE* file = nullptr;
    if (_wfopen_s(&file, a.out.c_str(), L"wb") != 0 || !file) { std::fprintf(stderr, "Impossible de creer le journal.\n"); return 2; }

    g_t0 = GetTickCount64();
    SetConsoleCtrlHandler(OnConsoleControl, TRUE);
    Out out; out.file = file;

    HMODULE dll = LoadLibraryExW(a.dll.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!dll) { std::fprintf(stderr, "Chargement de la DLL impossible (erreur %lu). Architecture / chemin ?\n", GetLastError()); std::fclose(file); return 1; }
    const auto create = reinterpret_cast<CreateFn>(GetProcAddress(dll, "GameInputCreate"));
    IGameInput* input = nullptr;
    const HRESULT chr = create ? create(&input) : E_FAIL;
    if (FAILED(chr) || !input) { std::fprintf(stderr, "GameInputCreate absent ou en echec (0x%08lX).\n", static_cast<unsigned long>(chr)); std::fclose(file); return 1; }

    auto* inv = new Inventory(); // never freed if Unregister is incomplete
    GameInputCallbackToken token = 0;
    const HRESULT reg = input->RegisterDeviceCallback(nullptr, GameInputKindGamepad,
        GameInputDeviceConnected, GameInputBlockingEnumeration, inv, OnDevice, &token);
    Ctx c; c.input = input; c.inv = inv; c.out = &out; c.timeoutMs = a.timeoutMs; c.rumble = a.rumble;
    Identity(c, a.dll.c_str() + (a.dll.find_last_of(L"\\/") == std::wstring::npos ? 0 : a.dll.find_last_of(L"\\/") + 1), hash, size);
    if (FAILED(reg)) { out.result("inventory", "register_device_callback", Verdict::Fail, JsonLine().hex("hr", static_cast<unsigned>(reg))); }
    {
        std::lock_guard<std::mutex> lock(inv->mutex);
        for (unsigned i = 0; i < inv->count; ++i) if (inv->entries[i].connected) { c.device = inv->entries[i].device; break; }
    }

    std::puts("Sonde guidee GameInput. Ne branchez qu'UNE manette du type a tester.");
    std::printf("DLL: %s\nSHA-256: %s\n", Narrow(a.dll.substr(a.dll.find_last_of(L"\\/") == std::wstring::npos ? 0 : a.dll.find_last_of(L"\\/") + 1)).c_str(), hash.c_str());

    if (Wanted(a, "inventory")) Inventory_(c);
    if (!c.device)
    {
        std::puts("\nAucun appareil connecte : les etapes interactives sont ignorees.");
    }
    else
    {
        if (Wanted(a, "inputs") && !Interrupted()) Inputs(c);
        if (Wanted(a, "hold") && !Interrupted()) Hold(c);
        if (Wanted(a, "rumble") && !Interrupted()) Rumble(c);
        if (Wanted(a, "hotplug") && !Interrupted()) Hotplug(c);
    }
    StopRumble(c);
    if (Wanted(a, "callbacks") && !Interrupted() && inv->count > 0) Callbacks(c);

    {
        JsonLine j;
        j.str("type", "summary").unum("pass", out.tally.pass).unum("fail", out.tally.fail)
         .unum("skip", out.tally.skip).unum("info", out.tally.info).flag("interrupted", Interrupted()).num("t_ms", NowMs());
        out.line(j);
    }
    std::printf("\nResume : %u ok, %u echec, %u ignore, %u info. Journal : %s\n",
        out.tally.pass, out.tally.fail, out.tally.skip, out.tally.info, Narrow(a.out).c_str());
    std::fclose(file);

    input->StopCallback(token);
    const bool removed = input->UnregisterCallback(token, 1000000);
    if (removed)
    {
        for (unsigned i = 0; i < inv->count; ++i) inv->entries[i].device->Release();
        delete inv;
        input->Release();
        FreeLibrary(dll);
    }
    else std::puts("Desinscription incomplete : la DLL n'est pas dechargee (sortie directe).");
    SetConsoleCtrlHandler(OnConsoleControl, FALSE);
    return out.tally.fail ? 3 : 0;
}
