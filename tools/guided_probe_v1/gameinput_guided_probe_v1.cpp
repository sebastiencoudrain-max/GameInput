// Independent GameInput v1 probe. Loads one explicit DLL, then exercises the
// archived SDK v1 ABI with explicit HRESULTs, and writes a JSONL log with the
// same schema as tools/guided_probe (comparable with compare_guided_logs.py).
// Compiled against the pinned official v1 header (CI only; never committed).
// No game, no network, no personal data (no user/machine name, full path, device id).
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <v1/GameInput.h>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <cwchar>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include "probe_v1_logic.h"

namespace gi1 = GameInput::v1;
using namespace guided;
using namespace guided_v1;

#ifndef GAMEINPUT_SDK_PACKAGE_VERSION
#define GAMEINPUT_SDK_PACKAGE_VERSION "unknown"
#endif

namespace
{
    constexpr const char* ProbeVersion = "1";
    volatile LONG g_interrupted = 0;
    ULONGLONG g_t0 = 0;

    BOOL WINAPI OnConsoleControl(DWORD type)
    {
        if (type == CTRL_C_EVENT || type == CTRL_BREAK_EVENT) { InterlockedExchange(&g_interrupted, 1); return TRUE; }
        return FALSE;
    }
    bool Interrupted() { return InterlockedCompareExchange(&g_interrupted, 0, 0) != 0; }
    long long NowMs() { return static_cast<long long>(GetTickCount64() - g_t0); }
    std::string Hr(HRESULT hr) { char b[16]; std::snprintf(b, sizeof(b), "0x%08lX", static_cast<unsigned long>(hr)); return b; }
    std::string Narrow(const std::wstring& w) { std::string s; for (wchar_t c : w) s.push_back(c < 128 ? static_cast<char>(c) : '?'); return s; }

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
        void result(const char* id, Verdict v, const JsonLine& extra = JsonLine())
        {
            tally.add(v);
            JsonLine j;
            j.str("type", "result").str("scenario", "v1").str("id", id).str("verdict", verdictName(v)).num("t_ms", NowMs());
            j.merge(extra);
            line(j);
            std::printf("  [%s] v1/%s\n", verdictName(v), id);
        }
    };

    JsonLine Reason(const char* r) { JsonLine j; if (r && *r) j.str("reason", r); return j; }

    // Arrivals seen by the device callback. Heap-owned, never freed if the
    // callback cannot be proven unregistered.
    struct Arrivals
    {
        std::atomic<unsigned> count{0};
        std::atomic<DWORD> thread{0};
        std::atomic<unsigned> lastStatus{0};
        std::atomic<unsigned> previousStatus{0};
        gi1::IGameInputDevice* device = nullptr; // retained
        std::atomic<bool> claimed{false};
    };

    void CALLBACK OnDevice(gi1::GameInputCallbackToken, void* context, gi1::IGameInputDevice* device,
        uint64_t, gi1::GameInputDeviceStatus current, gi1::GameInputDeviceStatus previous)
    {
        auto* a = static_cast<Arrivals*>(context);
        if (!a || !device) return;
        a->thread = GetCurrentThreadId();
        a->lastStatus = static_cast<unsigned>(current);
        a->previousStatus = static_cast<unsigned>(previous);
        const bool connected = (static_cast<unsigned>(current) & static_cast<unsigned>(gi1::GameInputDeviceConnected)) != 0;
        if (connected && !a->claimed.exchange(true))
        {
            device->AddRef(); // borrowed pointer: retain explicitly
            a->device = device;
        }
        ++a->count;
    }

    struct RumbleGuard
    {
        gi1::IGameInputDevice* device = nullptr;
        bool active = false;
        void stop()
        {
            if (!device || !active) return;
            const gi1::GameInputRumbleParams zero = {};
            device->SetRumbleState(&zero);
            device->SetRumbleState(nullptr);
            active = false;
        }
        ~RumbleGuard() { stop(); }
    };

    gi1::GameInputRumbleParams LowRumble()
    {
        gi1::GameInputRumbleParams p = {};
        p.lowFrequency = 0.3f;
        return p;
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

    struct Args
    {
        std::wstring dll, out;
        bool rumble = false, help = false, selftest = false, bad = false;
    };

    void Usage()
    {
        std::puts(
            "gameinput_guided_probe_v1 <chemin\\gameinput.dll> [options]\n"
            "  --out <fichier.jsonl>  journal (defaut: guided_probe_v1_AAAAMMJJ_HHMMSS.jsonl)\n"
            "  --rumble               ajoute une vibration brève a 30 % (jamais par defaut)\n"
            "  --selftest             controle interne sans DLL ni manette\n"
            "  --help\n"
            "Sans manette, les etapes qui en dependent sont 'skip' (raison no_device).\n"
            "Aucune donnee personnelle n'est ecrite. Relisez le journal avant de le partager.");
    }

    std::string BaseName(const std::wstring& p)
    {
        const auto pos = p.find_last_of(L"\\/");
        return Narrow(pos == std::wstring::npos ? p : p.substr(pos + 1));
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
        else if (arg == L"--rumble") a.rumble = true;
        else if (arg == L"--out" && i + 1 < argc) a.out = argv[++i];
        else if (arg.size() > 1 && arg[0] == L'-') a.bad = true;
        else a.dll = arg;
    }
    if (a.help) { Usage(); return 0; }
    if (a.selftest)
    {
        Tally t; t.add(deviceStep(false, false));
        const bool ok = sha256Hex("abc", 3) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"
            && exitCode(t, false, false) == 0 && interfaceStep(false) == Verdict::Fail
            && sizeof(gi1::GameInputRumbleParams) == 16;
        std::puts(ok ? "selftest: OK" : "selftest: ECHEC");
        return ok ? 0 : 1;
    }
    if (a.bad || a.dll.empty()) { if (a.bad) std::fprintf(stderr, "Option inconnue.\n"); Usage(); return 2; }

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
        wchar_t name[80];
        const std::time_t now = std::time(nullptr);
        std::tm tmv = {};
        localtime_s(&tmv, &now);
        std::wcsftime(name, 80, L"guided_probe_v1_%Y%m%d_%H%M%S.jsonl", &tmv);
        a.out = name;
    }
    std::FILE* file = nullptr;
    if (_wfopen_s(&file, a.out.c_str(), L"wb") != 0 || !file) { std::fprintf(stderr, "Impossible de creer le journal.\n"); return 2; }

    g_t0 = GetTickCount64();
    SetConsoleCtrlHandler(OnConsoleControl, TRUE);
    Out out; out.file = file;

    {
        JsonLine j;
        j.str("type", "session").str("probe", "v1").str("probe_version", ProbeVersion)
         .str("dll_name", BaseName(a.dll)).str("dll_sha256", hash).unum("dll_size", size)
         .num("process_bits", static_cast<long long>(sizeof(void*) * 8))
         .str("sdk_package", GAMEINPUT_SDK_PACKAGE_VERSION);
        HMODULE nt = GetModuleHandleW(L"ntdll.dll");
        if (nt)
        {
            using RtlGetVersionFn = LONG (WINAPI*)(OSVERSIONINFOW*);
            const auto fn = reinterpret_cast<RtlGetVersionFn>(GetProcAddress(nt, "RtlGetVersion"));
            OSVERSIONINFOW vi = {}; vi.dwOSVersionInfoSize = sizeof(vi);
            if (fn && fn(&vi) == 0) j.num("os_major", vi.dwMajorVersion).num("os_minor", vi.dwMinorVersion).num("os_build", vi.dwBuildNumber);
            j.flag("wine", GetProcAddress(nt, "wine_get_version") != nullptr);
        }
        char date[32] = {};
        const std::time_t now = std::time(nullptr);
        std::tm tmv = {};
        gmtime_s(&tmv, &now);
        std::strftime(date, sizeof(date), "%Y-%m-%dT%H:%M:%SZ", &tmv);
        j.str("date_utc", date);
        out.line(j);
    }
    std::printf("Sonde GameInput v1.\nDLL: %s\nSHA-256: %s\n\n", BaseName(a.dll).c_str(), hash.c_str());

    // ---- v1_load
    bool loadFailed = false;
    HMODULE dll = LoadLibraryExW(a.dll.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
    {
        JsonLine j; if (!dll) j.num("win32_error", static_cast<long long>(GetLastError()));
        out.result("load", interfaceStep(dll != nullptr), j);
        loadFailed = dll == nullptr;
    }
    if (loadFailed) { JsonLine j; j.str("type", "summary").unum("pass", out.tally.pass).unum("fail", out.tally.fail).unum("skip", out.tally.skip).unum("info", out.tally.info).flag("load_failed", true); out.line(j); std::fclose(file); return exitCode(out.tally, true, false); }

    // ---- factory by name and by ordinal 1
    using CreateFn = HRESULT (WINAPI*)(IUnknown**);
    const FARPROC byName = GetProcAddress(dll, "GameInputCreate");
    const FARPROC byOrdinal = GetProcAddress(dll, MAKEINTRESOURCEA(1));
    {
        JsonLine j; j.flag("name_found", byName != nullptr).flag("ordinal1_found", byOrdinal != nullptr);
        out.result("factory_name", interfaceStep(byName != nullptr), j);
        const bool same = byName && byOrdinal && byName == byOrdinal;
        JsonLine k; k.flag("same_address", same);
        out.result("factory_ordinal", factoryOrdinal(byName != nullptr, byOrdinal != nullptr, same), k);
    }

    // ---- create
    IUnknown* base = nullptr;
    HRESULT createHr = E_POINTER;
    if (byName) createHr = reinterpret_cast<CreateFn>(byName)(&base);
    const bool createOk = SUCCEEDED(createHr) && base;
    {
        JsonLine j; j.str("hr", Hr(createHr)).flag("pointer_nonnull", base != nullptr);
        out.result("create", dependency(byName != nullptr, interfaceStep(createOk)), j);
    }

    // ---- QI v1 and IUnknown identity
    gi1::IGameInput* input = nullptr;
    HRESULT qiHr = E_NOINTERFACE;
    if (createOk) qiHr = base->QueryInterface(__uuidof(gi1::IGameInput), reinterpret_cast<void**>(&input));
    const bool qiOk = SUCCEEDED(qiHr) && input;
    {
        JsonLine j; j.str("hr", Hr(qiHr));
        out.result("qi_v1", dependency(createOk, interfaceStep(qiOk)), j);
    }
    if (qiOk)
    {
        IUnknown* x = nullptr; IUnknown* y = nullptr;
        const HRESULT h1 = base->QueryInterface(__uuidof(IUnknown), reinterpret_cast<void**>(&x));
        const HRESULT h2 = input->QueryInterface(__uuidof(IUnknown), reinterpret_cast<void**>(&y));
        const bool same = SUCCEEDED(h1) && SUCCEEDED(h2) && x == y;
        JsonLine j; j.str("hr_base", Hr(h1)).str("hr_v1", Hr(h2)).flag("same_pointer", same);
        out.result("qi_iunknown_identity", interfaceStep(same), j);
        if (x) x->Release();
        if (y) y->Release();
    }
    else out.result("qi_iunknown_identity", Verdict::Skip, Reason("dependency"));

    // ---- timestamp monotonic
    if (qiOk)
    {
        const uint64_t t1 = input->GetCurrentTimestamp();
        Sleep(5);
        const uint64_t t2 = input->GetCurrentTimestamp();
        JsonLine j; j.unum("first", t1).unum("second", t2);
        out.result("timestamp", interfaceStep(t1 > 0 && t2 >= t1), j);
    }
    else out.result("timestamp", Verdict::Skip, Reason("dependency"));

    // ---- device callback (blocking enumeration announces existing devices)
    auto* arrivals = new Arrivals();
    gi1::GameInputCallbackToken token = 0;
    bool registered = false;
    if (qiOk)
    {
        const HRESULT hr = input->RegisterDeviceCallback(nullptr, gi1::GameInputKindGamepad,
            gi1::GameInputDeviceConnected, gi1::GameInputBlockingEnumeration, arrivals, OnDevice, &token);
        registered = SUCCEEDED(hr);
        const unsigned n = arrivals->count.load();
        JsonLine j; j.str("hr", Hr(hr)).unum("arrival_count", n).flag("token_nonzero", token != 0);
        if (n) j.hex("last_status", arrivals->lastStatus.load()).hex("previous_status", arrivals->previousStatus.load())
                .flag("callback_on_caller_thread", arrivals->thread.load() == GetCurrentThreadId());
        // Zero arrivals is not a failure: no controller.
        out.result("device_callback", registered ? (n ? Verdict::Pass : Verdict::Skip) : Verdict::Fail,
            [&]{ JsonLine r = j; if (registered && !n) r.str("reason", "no_device"); return r; }());
    }
    else out.result("device_callback", Verdict::Skip, Reason("dependency"));

    gi1::IGameInputDevice* device = arrivals->device;
    const bool present = device != nullptr;

    // ---- device info
    if (present)
    {
        const gi1::GameInputDeviceInfo* info = nullptr;
        const HRESULT hr = device->GetDeviceInfo(&info);
        JsonLine j; j.str("hr", Hr(hr)).flag("info_nonnull", info != nullptr);
        if (SUCCEEDED(hr) && info)
        {
            char v[16];
            std::snprintf(v, sizeof(v), "%04X", info->vendorId); j.str("vid", v);
            std::snprintf(v, sizeof(v), "%04X", info->productId); j.str("pid", v);
            j.hex("kinds", static_cast<unsigned>(info->supportedInput)).hex("rumble_motors", static_cast<unsigned>(info->supportedRumbleMotors));
        }
        out.result("device_info", deviceStep(true, SUCCEEDED(hr) && info), j);
    }
    else out.result("device_info", Verdict::Skip, Reason(skipReason(false, qiOk)));

    // ---- first reading and gamepad state
    bool readingOk = false;
    {
        gi1::IGameInputReading* r = nullptr;
        HRESULT hr = E_FAIL; bool state = false; gi1::GameInputGamepadState s = {}; uint64_t ts = 0;
        if (qiOk)
        {
            hr = input->GetCurrentReading(gi1::GameInputKindGamepad, device, &r);
            if (SUCCEEDED(hr) && r) { state = r->GetGamepadState(&s); ts = r->GetTimestamp(); }
        }
        readingOk = SUCCEEDED(hr) && r && state;
        JsonLine j; j.str("hr", Hr(hr)).flag("reading_nonnull", r != nullptr);
        out.result("first_reading", qiOk ? deviceStep(present, SUCCEEDED(hr) && r) : Verdict::Skip, qiOk ? j : Reason("dependency"));
        JsonLine k; k.flag("gamepad_state_returned", state);
        if (state) k.hex("buttons", static_cast<unsigned>(s.buttons)).real("lt", s.leftTrigger).real("rt", s.rightTrigger)
                    .real("lx", s.leftThumbstickX).real("ly", s.leftThumbstickY).real("rx", s.rightThumbstickX).real("ry", s.rightThumbstickY).unum("reading_timestamp", ts);
        out.result("gamepad_state", qiOk ? deviceStep(present, readingOk) : Verdict::Skip, qiOk ? k : Reason("dependency"));
        if (r) r->Release();
    }

    // ---- bounded rumble (opt-in)
    if (!a.rumble) out.result("rumble_bounded", Verdict::Skip, Reason("not_requested"));
    else if (!present || !readingOk) out.result("rumble_bounded", Verdict::Skip, Reason(present ? "no_valid_reading" : "no_device"));
    else
    {
        RumbleGuard guard; guard.device = device;
        std::puts("\n-> Vibration basse frequence a 30 % pendant 0,5 s. Tenez la manette.");
        const gi1::GameInputRumbleParams p = LowRumble();
        guard.active = true;
        device->SetRumbleState(&p);
        const ULONGLONG start = GetTickCount64();
        while (!Interrupted() && GetTickCount64() - start < 500) Sleep(10);
        guard.stop();
        out.result("rumble_bounded", Ask("Avez-vous senti la vibration ?"));
    }

    // ---- teardown: stop, then unregister (v1 has no timeout), outside any callback
    bool removed = true;
    if (registered)
    {
        input->StopCallback(token);
        const ULONGLONG u0 = GetTickCount64();
        removed = input->UnregisterCallback(token);
        JsonLine j; j.flag("unregister_returned_true", removed).num("unregister_ms", static_cast<long long>(GetTickCount64() - u0));
        out.result("callback_teardown", Verdict::Info, j);
    }
    else out.result("callback_teardown", Verdict::Skip, Reason("dependency"));

    {
        JsonLine j;
        j.str("type", "summary").unum("pass", out.tally.pass).unum("fail", out.tally.fail)
         .unum("skip", out.tally.skip).unum("info", out.tally.info).flag("interrupted", Interrupted()).num("t_ms", NowMs());
        out.line(j);
    }
    std::printf("\nResume : %u ok, %u echec, %u ignore, %u info. Journal : %s\n",
        out.tally.pass, out.tally.fail, out.tally.skip, out.tally.info, Narrow(a.out).c_str());
    std::fclose(file);

    const int code = exitCode(out.tally, false, false);
    if (removed)
    {
        if (device) device->Release();
        delete arrivals;
        if (input) input->Release();
        if (base) base->Release();
        FreeLibrary(dll);
    }
    else std::puts("Desinscription incomplete : DLL non dechargee (volontaire).");
    SetConsoleCtrlHandler(OnConsoleControl, FALSE);
    return code;
}
