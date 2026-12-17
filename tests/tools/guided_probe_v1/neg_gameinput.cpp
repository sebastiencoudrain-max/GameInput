// Deliberately broken "GameInput" DLLs used only to test the v1 probe's negative paths
// (no SDK header needed). Mode is chosen at compile time:
//   NEG_FACTORY_FAIL : factory returns E_FAIL
//   NEG_QI_FAIL      : factory succeeds, object refuses every interface but IUnknown
//   NEG_NOEXPORT     : no GameInputCreate export (see neg_other.def)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <unknwn.h>

namespace {
    struct Obj : IUnknown {
        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** out) override {
            if (!out) return E_POINTER;
            *out = nullptr;
            if (iid == __uuidof(IUnknown)) { *out = static_cast<IUnknown*>(this); return S_OK; }
            return E_NOINTERFACE;
        }
        ULONG STDMETHODCALLTYPE AddRef() override { return 2; }
        ULONG STDMETHODCALLTYPE Release() override { return 1; }
    };
    Obj g_obj;
}

#if defined(NEG_FACTORY_FAIL)
extern "C" HRESULT WINAPI GameInputCreate(void** out) { if (out) *out = nullptr; return E_FAIL; }
#elif defined(NEG_QI_FAIL)
extern "C" HRESULT WINAPI GameInputCreate(void** out) { if (!out) return E_POINTER; *out = static_cast<IUnknown*>(&g_obj); return S_OK; }
#elif defined(NEG_NOEXPORT)
extern "C" int WINAPI Other() { return 0; }
#else
#error "choose a NEG_* mode"
#endif
