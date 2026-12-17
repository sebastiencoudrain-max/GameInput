// Independent GameInput v1 probe. Loads one explicit DLL, then exercises the
// archived SDK v1 ABI and writes a JSONL log with the same schema as
// tools/guided_probe (comparable with compare_guided_logs.py).
// Compiled against the pinned official v1 header (CI only; never committed).
// No game, no network, no personal data (no user/machine name, full path, device id).
// A passing run proves nothing about a game; no controller is "skip", never success.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#include <v1/GameInput.h>
#include <atomic>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <cwchar>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>
#include <vector>
#include "probe_v1_logic.h"
#include "arrival_book.h"

namespace gi1 = GameInput::v1;
using namespace guided;
using namespace guided_v1;

#ifndef GAMEINPUT_SDK_PACKAGE_VERSION
#define GAMEINPUT_SDK_PACKAGE_VERSION "unknown"
#endif

namespace
{
    constexpr const char* ProbeVersion = "2";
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
    // Strict unsigned parse: whole string must be digits, within [lo, hi].
    bool ParseUInt(const wchar_t* text, unsigned long lo, unsigned long hi, unsigned& value)
    {
        if (!text || !*text) return false;
        for (const wchar_t* c = text; *c; ++c) if (*c < L'0' || *c > L'9') return false;
        wchar_t* end = nullptr;
        errno = 0;
        const unsigned long v = std::wcstoul(text, &end, 10);
        if (errno != 0 || !end || *end != L'\0' || v < lo || v > hi) return false;
        value = static_cast<unsigned>(v);
        return true;
    }
    std::string Narrow(const std::wstring& w) { std::string s; for (wchar_t c : w) s.push_back(c < 128 ? static_cast<char>(c) : '?'); return s; }
    std::string BaseName(const std::wstring& p)
    {
        const auto pos = p.find_last_of(L"\\/");
        return Narrow(pos == std::wstring::npos ? p : p.substr(pos + 1));
    }

    // Log writer. Any write/flush failure marks the log incomplete: it is then
    // not usable as evidence (exit code 5).
    struct Out
    {
        std::FILE* file = nullptr;
        Tally tally;
        bool broken = false;
        void line(const JsonLine& j)
        {
            if (!file) { broken = true; return; }
            const std::string s = j.finish();
            if (std::fprintf(file, "%s\n", s.c_str()) < 0 || std::fflush(file) != 0) broken = true;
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

    void CALLBACK OnDevice(gi1::GameInputCallbackToken, void* context, gi1::IGameInputDevice* device,
        uint64_t, gi1::GameInputDeviceStatus current, gi1::GameInputDeviceStatus previous)
    {
        auto* book = static_cast<ArrivalBook<gi1::IGameInputDevice>*>(context);
        if (!book) return;
        const bool connected = (static_cast<unsigned>(current) & static_cast<unsigned>(gi1::GameInputDeviceConnected)) != 0;
        book->onArrival(device, static_cast<unsigned>(current), static_cast<unsigned>(previous),
            GetCurrentThreadId(), connected);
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

    bool HashFile(const std::wstring& path, std::string& hash, uint64_t& size)
    {
        std::ifstream f(path.c_str(), std::ios::binary);
        if (!f) return false;
        std::vector<char> data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        if (f.bad()) return false;
        size = data.size();
        hash = sha256Hex(data.data(), data.size());
        return true;
    }

    std::wstring FullPath(const std::wstring& p)
    {
        wchar_t buf[32768];
        const DWORD n = GetFullPathNameW(p.c_str(), 32768, buf, nullptr);
        return (n > 0 && n < 32768) ? std::wstring(buf, n) : std::wstring();
    }

    // Exclusive creation: never overwrites an existing file (including the DLL).
    std::FILE* CreateLogExclusive(const std::wstring& path)
    {
        HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE) return nullptr;
        const int fd = _open_osfhandle(reinterpret_cast<intptr_t>(h), _O_WRONLY | _O_BINARY);
        if (fd < 0) { CloseHandle(h); return nullptr; }
        std::FILE* f = _fdopen(fd, "wb");
        if (!f) _close(fd);
        return f;
    }

    struct Args
    {
        std::wstring dll, out;
        bool rumble = false, help = false, selftest = false, bad = false;
        Expect expect = Expect::Unknown;
        unsigned waitMs = 1500;
        unsigned teardownTimeoutS = 30;
        bool watchdogSelftest = false;
        unsigned watchdogSelftestS = 0;
    };

    void Usage()
    {
        std::puts(
            "gameinput_guided_probe_v1 <chemin\\gameinput.dll> [options]\n"
            "  --out <fichier.jsonl>      journal ; cree en exclusivite, jamais ecrase\n"
            "  --expect-device            manette branchee et allumee : son absence est un ECHEC\n"
            "  --expect-no-device         aucune manette branchee : sa presence est un ECHEC\n"
            "  --wait-ms <n>              fenetre d'observation des arrivees (defaut 1500, 0-60000)\n"
            "  --rumble                   ajoute une vibration breve a 30 % (jamais par defaut)\n"
            "  --teardown-timeout <s>     garde-fou si UnregisterCallback bloque (defaut 30, 1-600)\n"
            "  --selftest | --help\n"
            "  --selftest-watchdog <s>    test du garde-fou seul (exige --out) : bloque volontairement, attend le code 4\n"
            "Sans --expect-*, l'absence de manette est 'skip' (no_device_unconfirmed) : ce n'est pas un succes.\n"
            "Codes : 0 ok, 1 DLL non chargee, 2 arguments, 3 echec, 4 desinscription bloquee, 5 journal incomplet.\n"
            "Aucune donnee personnelle n'est ecrite. Relisez le journal avant de le partager.");
    }

    // Watchdog around StopCallback + UnregisterCallback: never unloads the DLL; on expiry it
    // flushes the log and force-terminates the process (exit 4). It does not cover other
    // synchronous GameInput calls; a process-level external timeout belongs to the harness.
    struct Watchdog
    {
        std::atomic<bool> done{false};
        std::thread worker;
        void start(Out* out, unsigned seconds)
        {
            worker = std::thread([this, out, seconds] {
                const ULONGLONG begin = GetTickCount64();
                while (!done.load()) {
                    if (GetTickCount64() - begin > static_cast<ULONGLONG>(seconds) * 1000ull) {
                        JsonLine j;
                        j.str("type", "result").str("scenario", "v1").str("id", "callback_teardown")
                         .str("verdict", "fail").str("reason", "unregister_blocked").unum("watchdog_s", seconds);
                        out->line(j);
                        JsonLine s; s.str("type", "summary").flag("teardown_blocked", true).flag("incomplete", true);
                        out->line(s);
                        std::fputs("Appel de desinscription bloque : terminaison forcee (aucun nettoyage normal).\n", stderr);
                        // TerminateProcess: no DLL_PROCESS_DETACH, no loader lock needed. The log was
                        // flushed by line(); nothing is claimed about cleanup.
                        TerminateProcess(GetCurrentProcess(), 4);
                    }
                    Sleep(50);
                }
            });
        }
        void finish() { done = true; if (worker.joinable()) worker.join(); }
    };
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
        else if (arg == L"--expect-device") { if (a.expect == Expect::Absent) a.bad = true; a.expect = Expect::Present; }
        else if (arg == L"--expect-no-device") { if (a.expect == Expect::Present) a.bad = true; a.expect = Expect::Absent; }
        else if (arg == L"--out" && i + 1 < argc) a.out = argv[++i];
        else if (arg == L"--wait-ms" && i + 1 < argc) { if (!ParseUInt(argv[++i], 0, 60000, a.waitMs)) a.bad = true; }
        else if (arg == L"--teardown-timeout" && i + 1 < argc) { if (!ParseUInt(argv[++i], 1, 600, a.teardownTimeoutS)) a.bad = true; }
        else if (arg == L"--selftest-watchdog" && i + 1 < argc) { if (ParseUInt(argv[++i], 1, 60, a.watchdogSelftestS)) a.watchdogSelftest = true; else a.bad = true; }
        else if (arg.size() > 1 && arg[0] == L'-') a.bad = true;
        else if (a.dll.empty()) a.dll = arg;
        else a.bad = true;
    }
    if (a.help) { Usage(); return 0; }
    if (a.selftest)
    {
        Tally t; t.add(deviceStep(false, false));
        const bool ok = sha256Hex("abc", 3) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"
            && exitCode(t, false, false) == 0 && interfaceStep(false) == Verdict::Fail
            && classifyArrival(Expect::Present, true, true, false, false).verdict == Verdict::Fail
            && sizeof(gi1::GameInputRumbleParams) == 16;
        std::puts(ok ? "selftest: OK" : "selftest: ECHEC");
        return ok ? 0 : 1;
    }
    if (a.watchdogSelftest)
    {
        if (a.out.empty()) { std::fprintf(stderr, "--selftest-watchdog exige --out.\n"); return 2; }
        std::FILE* f = CreateLogExclusive(FullPath(a.out));
        if (!f) { std::fprintf(stderr, "Journal non cree.\n"); return 2; }
        g_t0 = GetTickCount64();
        Out o; o.file = f;
        JsonLine j; j.str("type", "session").str("probe", "v1").str("mode", "watchdog_selftest");
        o.line(j);
        Watchdog dog; dog.start(&o, a.watchdogSelftestS);
        Sleep(INFINITE); // never returns: the watchdog must terminate the process with code 4
        return 0;
    }
    if (a.bad || a.dll.empty()) { std::fprintf(stderr, "Arguments invalides.\n"); Usage(); return 2; }

    // Absolute path first: LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR requires a fully qualified path,
    // and the same string is hashed and loaded.
    const std::wstring dllPath = FullPath(a.dll);
    if (dllPath.empty()) { std::fprintf(stderr, "Chemin de DLL invalide.\n"); return 2; }
    std::string hash; uint64_t size = 0;
    if (!HashFile(dllPath, hash, size)) { std::fprintf(stderr, "Impossible de lire la DLL.\n"); return 2; }

    if (a.out.empty())
    {
        wchar_t name[96];
        const std::time_t now = std::time(nullptr);
        std::tm tmv = {};
        localtime_s(&tmv, &now);
        wchar_t stamp[48];
        std::wcsftime(stamp, 48, L"%Y%m%d_%H%M%S", &tmv);
        std::swprintf(name, 96, L"guided_probe_v1_%ls_%lu.jsonl", stamp, GetCurrentProcessId());
        a.out = name;
    }
    const std::wstring outPath = FullPath(a.out);
    if (outPath.empty() || _wcsicmp(outPath.c_str(), dllPath.c_str()) == 0) { std::fprintf(stderr, "Chemin de journal invalide.\n"); return 2; }
    std::FILE* file = CreateLogExclusive(outPath);
    if (!file) { std::fprintf(stderr, "Journal non cree (existe deja, ou acces refuse). Aucun fichier n'est ecrase.\n"); return 2; }

    g_t0 = GetTickCount64();
    const bool handlerOk = SetConsoleCtrlHandler(OnConsoleControl, TRUE) != FALSE;
    Out out; out.file = file;

    {
        JsonLine j;
        j.str("type", "session").str("probe", "v1").str("probe_version", ProbeVersion)
         .str("dll_name", BaseName(dllPath)).str("dll_sha256", hash).unum("dll_size", size)
         .num("process_bits", static_cast<long long>(sizeof(void*) * 8))
         .str("sdk_package", GAMEINPUT_SDK_PACKAGE_VERSION)
         .str("expect", a.expect == Expect::Present ? "device" : a.expect == Expect::Absent ? "no_device" : "unknown")
         .unum("wait_ms", a.waitMs).flag("ctrl_handler_installed", handlerOk).flag("rumble_requested", a.rumble);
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
    std::printf("Sonde GameInput v1.\nDLL: %s\nSHA-256: %s\n\n", BaseName(dllPath).c_str(), hash.c_str());

    auto finishEarly = [&](bool loadFailed) {
        JsonLine j; j.str("type", "summary").unum("pass", out.tally.pass).unum("fail", out.tally.fail)
            .unum("skip", out.tally.skip).unum("info", out.tally.info).flag("load_failed", loadFailed);
        out.line(j);
        if (std::fclose(file) != 0) out.broken = true;
        return exitCode(out.tally, loadFailed, false, false, out.broken);
    };

    // ---- load
    HMODULE dll = LoadLibraryExW(dllPath.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
    {
        JsonLine j; if (!dll) j.num("win32_error", static_cast<long long>(GetLastError()));
        out.result("load", interfaceStep(dll != nullptr), j);
    }
    if (!dll) return finishEarly(true);

    // ---- the module actually loaded is the file we hashed (no path published)
    {
        wchar_t loaded[32768];
        const DWORD n = GetModuleFileNameW(dll, loaded, 32768);
        std::string h2; uint64_t s2 = 0;
        const bool ok = n > 0 && n < 32768 && HashFile(loaded, h2, s2) && h2 == hash;
        JsonLine j; j.flag("loaded_file_sha256_matches", ok);
        out.result("loaded_module_identity", interfaceStep(ok), j);
    }

    // ---- factory by name and by ordinal 1 (ordinal 1 is a requirement of the Proton #10366 case
    //      and of the RC4 packages; it is not claimed for every Microsoft runtime)
    using CreateFn = HRESULT (WINAPI*)(void**);
    const FARPROC byName = GetProcAddress(dll, "GameInputCreate");
    const FARPROC byOrdinal = GetProcAddress(dll, MAKEINTRESOURCEA(1));
    {
        JsonLine j; j.flag("name_found", byName != nullptr).flag("ordinal1_found", byOrdinal != nullptr);
        out.result("factory_name", interfaceStep(byName != nullptr), j);
        const bool same = byName && byOrdinal && byName == byOrdinal;
        JsonLine k; k.flag("same_address", same);
        out.result("factory_ordinal", factoryOrdinal(byName != nullptr, byOrdinal != nullptr, same), k);
    }

    // ---- create (the dynamic export, never the SDK's inline GameInputCreate)
    void* rawBase = nullptr;
    HRESULT createHr = E_POINTER;
    if (byName) createHr = reinterpret_cast<CreateFn>(byName)(&rawBase);
    IUnknown* base = static_cast<IUnknown*>(rawBase);
    const bool createOk = SUCCEEDED(createHr) && base;
    {
        JsonLine j; j.str("hr", Hr(createHr)).flag("pointer_nonnull", base != nullptr);
        out.result("create", dependency(byName != nullptr, interfaceStep(createOk)), j.merge(byName ? JsonLine() : Reason("dependency")));
    }

    // ---- QI v1 and IUnknown identity (non-null on both sides)
    gi1::IGameInput* input = nullptr;
    HRESULT qiHr = E_NOINTERFACE;
    if (createOk) qiHr = base->QueryInterface(__uuidof(gi1::IGameInput), reinterpret_cast<void**>(&input));
    const bool qiOk = SUCCEEDED(qiHr) && input;
    {
        JsonLine j; j.str("hr", Hr(qiHr)).flag("pointer_nonnull", input != nullptr);
        out.result("qi_v1", dependency(createOk, interfaceStep(qiOk)), createOk ? j : Reason("dependency"));
    }
    if (qiOk)
    {
        IUnknown* x = nullptr; IUnknown* y = nullptr;
        const HRESULT h1 = base->QueryInterface(__uuidof(IUnknown), reinterpret_cast<void**>(&x));
        const HRESULT h2 = input->QueryInterface(__uuidof(IUnknown), reinterpret_cast<void**>(&y));
        const bool same = SUCCEEDED(h1) && SUCCEEDED(h2) && x && y && x == y;
        JsonLine j; j.str("hr_base", Hr(h1)).str("hr_v1", Hr(h2)).flag("both_nonnull", x && y).flag("same_pointer", same);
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

    // ---- device callback + bounded observation window
    auto* book = new ArrivalBook<gi1::IGameInputDevice>(); // never freed unless unregister is proven
    gi1::GameInputCallbackToken token = 0;
    bool registered = false;
    bool arrived = false;
    gi1::IGameInputDevice* device = nullptr; // borrowed from the book
    if (qiOk)
    {
        const HRESULT hr = input->RegisterDeviceCallback(nullptr, gi1::GameInputKindGamepad,
            gi1::GameInputDeviceConnected, gi1::GameInputBlockingEnumeration, book, OnDevice, &token);
        registered = SUCCEEDED(hr);
        const ULONGLONG w0 = GetTickCount64();
        while (registered && book->snapshot().device == nullptr && !Interrupted() && GetTickCount64() - w0 < a.waitMs) Sleep(20);
        auto snap = book->snapshot();
        arrived = snap.device != nullptr;

        // Does a usable reading exist although no connected device was announced? During a real
        // hotplug the global reading can appear just before the callback: re-observe briefly and
        // record the unstable state instead of concluding "inconsistent facade" too early.
        bool readingWithoutArrival = false, lateArrival = false;
        if (registered && !arrived)
        {
            gi1::IGameInputReading* r = nullptr;
            const HRESULT rh = input->GetCurrentReading(gi1::GameInputKindGamepad, nullptr, &r);
            gi1::GameInputGamepadState s = {};
            const bool usable = SUCCEEDED(rh) && r && r->GetGamepadState(&s);
            if (r) r->Release();
            if (usable)
            {
                const ULONGLONG g0 = GetTickCount64();
                while (book->snapshot().device == nullptr && !Interrupted() && GetTickCount64() - g0 < 500) Sleep(20);
                snap = book->snapshot();
                arrived = snap.device != nullptr;
                lateArrival = arrived;
                readingWithoutArrival = !arrived;
            }
        }
        device = snap.device;
        const ArrivalVerdict av = classifyArrival(a.expect, registered, token != 0, arrived, readingWithoutArrival);
        JsonLine j; j.str("hr", Hr(hr)).unum("arrival_count", snap.count).flag("token_nonzero", token != 0)
            .flag("reading_without_arrival", readingWithoutArrival).flag("arrival_after_reading", lateArrival);
        if (snap.count) j.hex("last_status", snap.lastStatus).hex("previous_status", snap.previousStatus)
            .flag("callback_on_caller_thread", snap.thread == GetCurrentThreadId());
        j.merge(Reason(av.reason));
        out.result("device_callback", av.verdict, j);
    }
    else out.result("device_callback", Verdict::Skip, Reason("dependency"));

    const bool present = arrived && device;
    const char* devReason = skipReason(present, qiOk && registered);

    // ---- device info
    unsigned motors = 0;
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
            motors = static_cast<unsigned>(info->supportedRumbleMotors);
            j.hex("kinds", static_cast<unsigned>(info->supportedInput)).hex("rumble_motors", motors);
        }
        out.result("device_info", deviceStep(true, SUCCEEDED(hr) && info), j);
    }
    else out.result("device_info", Verdict::Skip, Reason(devReason));

    // ---- first reading and gamepad state (void/bool returns are recorded as such)
    bool readingOk = false;
    if (present)
    {
        gi1::IGameInputReading* r = nullptr;
        const HRESULT hr = input->GetCurrentReading(gi1::GameInputKindGamepad, device, &r);
        bool state = false; gi1::GameInputGamepadState s = {}; uint64_t ts = 0;
        if (SUCCEEDED(hr) && r) { state = r->GetGamepadState(&s); ts = r->GetTimestamp(); }
        readingOk = SUCCEEDED(hr) && r && state;
        JsonLine j; j.str("hr", Hr(hr)).flag("reading_nonnull", r != nullptr);
        out.result("first_reading", deviceStep(true, SUCCEEDED(hr) && r), j);
        JsonLine k; k.flag("gamepad_state_returned_bool", state);
        if (state) k.hex("buttons", static_cast<unsigned>(s.buttons)).real("lt", s.leftTrigger).real("rt", s.rightTrigger)
            .real("lx", s.leftThumbstickX).real("ly", s.leftThumbstickY).real("rx", s.rightThumbstickX).real("ry", s.rightThumbstickY)
            .unum("reading_timestamp", ts);
        out.result("gamepad_state", deviceStep(true, readingOk), k);
        if (r) r->Release();
    }
    else
    {
        out.result("first_reading", Verdict::Skip, Reason(devReason));
        out.result("gamepad_state", Verdict::Skip, Reason(devReason));
    }

    // ---- bounded rumble (opt-in). The stop is sent before the prompts; the probe cannot
    //      observe physical vibration, only the operator's answers.
    if (!a.rumble) out.result("rumble_bounded", Verdict::Skip, Reason("not_requested"));
    else if (!present) out.result("rumble_bounded", Verdict::Skip, Reason(devReason));
    else if (!readingOk) out.result("rumble_bounded", Verdict::Skip, Reason("no_valid_reading"));
    else if (!(motors & 1u)) out.result("rumble_bounded", Verdict::Skip, Reason("motor_not_advertised"));
    else
    {
        RumbleGuard guard; guard.device = device;
        std::puts("\n-> Vibration basse frequence a 30 % pendant 0,5 s. Tenez la manette.");
        gi1::GameInputRumbleParams p = {}; p.lowFrequency = 0.3f;
        guard.active = true;
        device->SetRumbleState(&p);
        const ULONGLONG start = GetTickCount64();
        while (!Interrupted() && GetTickCount64() - start < 500) Sleep(10);
        guard.stop();
        const Verdict felt = Ask("Avez-vous senti la vibration ?");
        JsonLine j; j.str("felt", verdictName(felt));
        out.result("rumble_bounded", felt, j);
        if (felt == Verdict::Pass)
            out.result("rumble_stopped", Ask("La vibration s'est-elle bien arretee ?"));
        else
            out.result("rumble_stopped", Verdict::Skip, Reason("not_felt"));
    }

    // ---- teardown: stop, then unregister (v1 has no timeout), outside any callback.
    //      A false return is a failure and keeps the DLL and the context alive.
    bool removed = true;
    bool incompleteTeardown = false;
    if (registered)
    {
        Watchdog dog; dog.start(&out, a.teardownTimeoutS);
        const ULONGLONG u0 = GetTickCount64();
        input->StopCallback(token);
        removed = input->UnregisterCallback(token);
        dog.finish();
        JsonLine j; j.flag("unregister_returned_true", removed).num("unregister_ms", static_cast<long long>(GetTickCount64() - u0));
        if (!removed) { j.str("reason", "unregister_returned_false"); incompleteTeardown = true; }
        out.result("callback_teardown", removed ? Verdict::Pass : Verdict::Fail, j);
    }
    else out.result("callback_teardown", Verdict::Skip, Reason("dependency"));

    {
        JsonLine j;
        j.str("type", "summary").unum("pass", out.tally.pass).unum("fail", out.tally.fail)
         .unum("skip", out.tally.skip).unum("info", out.tally.info).flag("interrupted", Interrupted())
         .flag("teardown_incomplete", incompleteTeardown).num("t_ms", NowMs());
        out.line(j);
    }
    if (std::fclose(file) != 0) out.broken = true;
    std::printf("\nResume : %u ok, %u echec, %u ignore, %u info. Journal : %s%s\n",
        out.tally.pass, out.tally.fail, out.tally.skip, out.tally.info, BaseName(outPath).c_str(),
        out.broken ? "  [JOURNAL INCOMPLET : inutilisable comme preuve]" : "");

    const int code = exitCode(out.tally, false, false, false, out.broken);
    if (removed)
    {
        book->releaseRetained();
        delete book;
        if (input) input->Release();
        if (base) base->Release();
        FreeLibrary(dll);
    }
    else std::puts("Desinscription incomplete : DLL et contexte conserves (volontaire).");
    if (handlerOk) SetConsoleCtrlHandler(OnConsoleControl, FALSE);
    return code;
}
