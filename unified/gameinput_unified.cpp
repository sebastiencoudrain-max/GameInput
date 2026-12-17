// Common facade derived from the pinned SDL3 POC 0.7 runtime; upstream remains unchanged.
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#define SDL_MAIN_HANDLED
#include <windows.h>
#include "../backends/xinput/integration/gameinput.h"
// Archived SDK v1, pinned build-only dependency. See the 1.5 adapter.
#pragma push_macro("GAMEINPUT_E_DEVICE_DISCONNECTED")
#pragma push_macro("GAMEINPUT_E_DEVICE_NOT_FOUND")
#pragma push_macro("GAMEINPUT_E_READING_NOT_FOUND")
#pragma push_macro("GAMEINPUT_E_REFERENCE_READING_TOO_OLD")
#undef GAMEINPUT_E_DEVICE_DISCONNECTED
#undef GAMEINPUT_E_DEVICE_NOT_FOUND
#undef GAMEINPUT_E_READING_NOT_FOUND
#undef GAMEINPUT_E_REFERENCE_READING_TOO_OLD
#define GameInputCreate GameInputV1SdkClientFactory
#include <v1/GameInput.h>
#undef GameInputCreate
#pragma pop_macro("GAMEINPUT_E_REFERENCE_READING_TOO_OLD")
#pragma pop_macro("GAMEINPUT_E_READING_NOT_FOUND")
#pragma pop_macro("GAMEINPUT_E_DEVICE_NOT_FOUND")
#pragma pop_macro("GAMEINPUT_E_DEVICE_DISCONNECTED")
#include "../backends/sdl3/sdl3_poc/sdl_port.hpp"
#include "../backends/sdl3/sdl3_poc/history.hpp"
#include "callback_registry.hpp"
#include "observation.hpp"
#include "adjacent_history.hpp"
#include "../backends/sdl3/sdl3_poc/owner_loop.hpp"
#include "trace.hpp"
#include "backend_loader.hpp"
#include "hybrid_backend.hpp"
#include <SDL3/SDL_main.h>
#include <array>
#include <atomic>
#include <cstring>
#include <mutex>
#include <new>

// Delay-loaded SDL3 imports are resolved only after a local module is admitted.
extern "C" const PfnDliHook __pfnDliNotifyHook2 = unified::delayHook;
namespace gi1=GameInput::v1;
using namespace gi_sdl;
namespace {
static_assert(GAMEINPUT_API_VERSION==1);
static_assert(sizeof(gi1::GameInputGamepadState)==sizeof(State));
static_assert(sizeof(GameInputGamepadState)==sizeof(State));
static_assert(static_cast<unsigned>(gi1::GameInputKindGamepad)==static_cast<unsigned>(GameInputKindGamepad));
template<class T> HRESULT unsupported(T** out) noexcept {
    if(!out)return E_POINTER;*out=nullptr;return E_NOTIMPL;
}
template<class T> HRESULT tokenUnsupported(T* token) noexcept {if(token)*token=0;return E_NOTIMPL;}
template<class T> bool noState(T* value) noexcept {if(value)*value={};return false;}
template<class T> class Ref {
public:
    T* p=nullptr;
    ~Ref(){if(p)p->Release();}
    Ref()=default;Ref(const Ref&)=delete;Ref& operator=(const Ref&)=delete;
};
template<class T,class U> HRESULT as(U* source,T** out) noexcept {
    if(!out)return E_POINTER;*out=nullptr;
    if(!source)return E_POINTER;
    void* v=nullptr;
    HRESULT hr=source->QueryInterface(__uuidof(T),&v);
    if(SUCCEEDED(hr))*out=static_cast<T*>(v);
    return hr;
}
template<class V0,class V1> class View : public V1 {
protected:
    V0& owner_;
    explicit View(V0& owner):owner_(owner){}
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out) noexcept override{return owner_.QueryInterface(id,out);}
    ULONG STDMETHODCALLTYPE AddRef() noexcept override{return owner_.AddRef();}
    ULONG STDMETHODCALLTYPE Release() noexcept override{return owner_.Release();}
};
template<class V0,class V1> HRESULT query(V0* owner,V1* view,REFIID id,void** out) noexcept {
    if(!out)return E_POINTER;*out=nullptr;
    if(id==__uuidof(IUnknown)||id==__uuidof(V0))*out=static_cast<V0*>(owner);
    else if(id==__uuidof(V1))*out=static_cast<V1*>(view);
    else {static std::atomic<unsigned> unknown{0};if(++unknown<=32)trace("QueryInterface unsupported IID=%08lx-%04x-%04x",static_cast<unsigned long>(id.Data1),static_cast<unsigned>(id.Data2),static_cast<unsigned>(id.Data3));return E_NOINTERFACE;}
    owner->AddRef();return S_OK;
}
template<class Interface,class Self> class Counted : public Interface {
    std::atomic<ULONG> refs_{1};
public:
    ULONG STDMETHODCALLTYPE AddRef() noexcept override{return ++refs_;}
    ULONG STDMETHODCALLTYPE Release() noexcept override{auto n=--refs_;if(!n)delete static_cast<Self*>(this);return n;}
};

struct Runtime;
class Device;
class DeviceV1 final : public View<::IGameInputDevice,gi1::IGameInputDevice> {
    gi1::GameInputDeviceInfo info_{};
public:
    DeviceV1(::IGameInputDevice& owner,const ControllerValue& c,const char* name);
    HRESULT STDMETHODCALLTYPE GetDeviceInfo(const gi1::GameInputDeviceInfo** info) noexcept override {
        if(!info)return E_POINTER;*info=&info_;return S_OK;
    }
    gi1::GameInputDeviceStatus STDMETHODCALLTYPE GetDeviceStatus() noexcept override {
        return owner_.GetDeviceStatus()&GameInputDeviceConnected?gi1::GameInputDeviceConnected:gi1::GameInputDeviceNoStatus;
    }
    HRESULT STDMETHODCALLTYPE CreateForceFeedbackEffect(uint32_t,const gi1::GameInputForceFeedbackParams*,gi1::IGameInputForceFeedbackEffect** x) noexcept override{return unsupported(x);}
    bool STDMETHODCALLTYPE IsForceFeedbackMotorPoweredOn(uint32_t) noexcept override{return false;}
    void STDMETHODCALLTYPE SetForceFeedbackMotorGain(uint32_t,float) noexcept override{}
    void STDMETHODCALLTYPE SetRumbleState(const gi1::GameInputRumbleParams* p) noexcept override{
        if(!p){owner_.SetRumbleState(nullptr);return;}
        const ::GameInputRumbleParams v{p->lowFrequency,p->highFrequency,p->leftTrigger,p->rightTrigger};owner_.SetRumbleState(&v);
    }
};
static APP_LOCAL_DEVICE_ID idFor(Connection c) noexcept {
    APP_LOCAL_DEVICE_ID id{};
    // Only session-scoped, no fabricated physical identity or reuse on hotplug.
    static_assert(sizeof(id)>=sizeof(c.id)+sizeof(c.epoch));
    std::memcpy(&id,&c.id,sizeof(c.id));
    std::memcpy(reinterpret_cast<unsigned char*>(&id)+sizeof(c.id),&c.epoch,sizeof(c.epoch));
    return id;
}
DeviceV1::DeviceV1(::IGameInputDevice& owner,const ControllerValue& c,const char* name):View(owner) {
    info_.vendorId=c.vendor;info_.productId=c.product;
    info_.usage={1,5};info_.deviceId=idFor(c.connection);info_.deviceRootId=info_.deviceId;
    info_.deviceFamily=gi1::GameInputFamilyHid;
    info_.supportedInput=gi1::GameInputKindGamepad;
    info_.supportedRumbleMotors=static_cast<gi1::GameInputRumbleMotors>((c.mainRumble?3u:0u)|(c.triggerRumble?12u:0u));
    info_.displayName=name;
    static const gi1::GameInputGamepadInfo labels{
        gi1::GameInputLabelXboxStart,gi1::GameInputLabelXboxBack,gi1::GameInputLabelXboxA,gi1::GameInputLabelXboxB,
        gi1::GameInputLabelXboxX,gi1::GameInputLabelXboxY,gi1::GameInputLabelXboxDPadUp,gi1::GameInputLabelXboxDPadDown,
        gi1::GameInputLabelXboxDPadLeft,gi1::GameInputLabelXboxDPadRight,gi1::GameInputLabelXboxLeftShoulder,
        gi1::GameInputLabelXboxRightShoulder,gi1::GameInputLabelXboxLeftStickButton,gi1::GameInputLabelXboxRightStickButton};
    info_.gamepadInfo=&labels;
}
class Device final : public Counted<::IGameInputDevice,Device> {
    Runtime& runtime_;
    const ControllerValue value_;
    const Lease lease_;
    GameInputDeviceInfo info_{};
    GameInputString name_{};
    std::atomic<bool> connected_{true};
    unified::Observation observation_;
    DeviceV1 v1_;
public:
    Device(Runtime& r,const ControllerValue& c,Lease l):runtime_(r),value_(c),lease_(l),v1_(*this,value_,value_.name.c_str()) {
        info_.infoSize=static_cast<uint32_t>(sizeof(info_));info_.vendorId=c.vendor;info_.productId=c.product;info_.revisionNumber=c.revision;
        info_.usage={1,5};info_.deviceId=idFor(c.connection);info_.deviceRootId=info_.deviceId;
        info_.deviceFamily=GameInputFamilyHid;info_.supportedInput=GameInputKindGamepad;
        info_.supportedRumbleMotors=static_cast<GameInputRumbleMotors>((c.mainRumble?3u:0u)|(c.triggerRumble?12u:0u));
        name_.sizeInBytes=static_cast<uint32_t>(value_.name.size()+1);name_.data=value_.name.c_str();
        // UTF-8 code point count (SDL names are UTF-8); no raw HID descriptor.
        for(char ch:value_.name)if((static_cast<unsigned char>(ch)&0xc0u)!=0x80u)++name_.codePointCount;
        info_.displayName=&name_;
        static const GameInputGamepadInfo labels{GameInputLabelXboxStart,GameInputLabelXboxBack,GameInputLabelXboxA,GameInputLabelXboxB,
            GameInputLabelXboxX,GameInputLabelXboxY,GameInputLabelXboxDPadUp,GameInputLabelXboxDPadDown,GameInputLabelXboxDPadLeft,
            GameInputLabelXboxDPadRight,GameInputLabelXboxLeftShoulder,GameInputLabelXboxRightShoulder,GameInputLabelXboxLeftStickButton,GameInputLabelXboxRightStickButton};
        info_.gamepadInfo=&labels;
    }
    Lease lease()const noexcept{return lease_;}
    void invalidateObservation()noexcept{observation_.invalidate();}
    void confirmObservation(uint64_t timestamp)noexcept{observation_.confirm(timestamp);}
    bool permitsTemporal(uint64_t timestamp)const noexcept{return observation_.permitsTemporal(timestamp);}
    unified::ObservationDiagnostic diagnoseObservation(uint64_t now)noexcept{return observation_.diagnose(now);}
    void disconnect()noexcept{invalidateObservation();connected_=false;}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out) noexcept override{return query<::IGameInputDevice,gi1::IGameInputDevice>(this,&v1_,id,out);}
    const GameInputDeviceInfo* STDMETHODCALLTYPE GetDeviceInfo() noexcept override{return &info_;}
    GameInputDeviceStatus STDMETHODCALLTYPE GetDeviceStatus() noexcept override{return connected_?GameInputDeviceConnected|GameInputDeviceInputEnabled:GameInputDeviceNoStatus;}
    void STDMETHODCALLTYPE GetBatteryState(GameInputBatteryState* s) noexcept override{if(s){*s={};s->status=GameInputBatteryUnknown;}}
    HRESULT STDMETHODCALLTYPE CreateForceFeedbackEffect(uint32_t,const GameInputForceFeedbackParams*,IGameInputForceFeedbackEffect** x) noexcept override{return unsupported(x);}
    bool STDMETHODCALLTYPE IsForceFeedbackMotorPoweredOn(uint32_t) noexcept override{return false;}
    void STDMETHODCALLTYPE SetForceFeedbackMotorGain(uint32_t,float) noexcept override{}
    HRESULT STDMETHODCALLTYPE SetHapticMotorState(uint32_t,const GameInputHapticFeedbackParams*) noexcept override{return E_NOTIMPL;}
    void STDMETHODCALLTYPE SetRumbleState(const GameInputRumbleParams* p) noexcept override;
    void STDMETHODCALLTYPE SetInputSynchronizationState(bool) noexcept override{}
    void STDMETHODCALLTYPE SendInputSynchronizationHint() noexcept override{}
    void STDMETHODCALLTYPE PowerOff() noexcept override{}
    HRESULT STDMETHODCALLTYPE CreateRawDeviceReport(uint32_t,GameInputRawDeviceReportKind,IGameInputRawDeviceReport** x) noexcept override{return unsupported(x);}
    HRESULT STDMETHODCALLTYPE GetRawDeviceFeature(uint32_t,IGameInputRawDeviceReport** x) noexcept override{return unsupported(x);}
    HRESULT STDMETHODCALLTYPE SetRawDeviceFeature(IGameInputRawDeviceReport*) noexcept override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE SendRawDeviceOutput(IGameInputRawDeviceReport*) noexcept override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE SendRawDeviceOutputWithResponse(IGameInputRawDeviceReport*,IGameInputRawDeviceReport** x) noexcept override{return unsupported(x);}
    HRESULT STDMETHODCALLTYPE ExecuteRawDeviceIoControl(uint32_t,size_t,const void*,size_t,void*,size_t* size) noexcept override{if(size)*size=0;return E_NOTIMPL;}
    bool STDMETHODCALLTYPE AcquireExclusiveRawDeviceAccess(uint64_t) noexcept override{return false;}
    void STDMETHODCALLTYPE ReleaseExclusiveRawDeviceAccess() noexcept override{}
};

class ReadingV1 final : public View<::IGameInputReading,gi1::IGameInputReading> {
public:
    explicit ReadingV1(::IGameInputReading& owner):View(owner){}
    gi1::GameInputKind STDMETHODCALLTYPE GetInputKind() noexcept override{return gi1::GameInputKindGamepad;}
    uint64_t STDMETHODCALLTYPE GetTimestamp() noexcept override{return owner_.GetTimestamp();}
    void STDMETHODCALLTYPE GetDevice(gi1::IGameInputDevice** x) noexcept override{
        if(!x)return;*x=nullptr;Ref<::IGameInputDevice> old;owner_.GetDevice(&old.p);if(old.p)as(old.p,x);
    }
    uint32_t STDMETHODCALLTYPE GetControllerAxisCount() noexcept override{return 0;}
    uint32_t STDMETHODCALLTYPE GetControllerAxisState(uint32_t,float*) noexcept override{return 0;}
    uint32_t STDMETHODCALLTYPE GetControllerButtonCount() noexcept override{return 0;}
    uint32_t STDMETHODCALLTYPE GetControllerButtonState(uint32_t,bool*) noexcept override{return 0;}
    uint32_t STDMETHODCALLTYPE GetControllerSwitchCount() noexcept override{return 0;}
    uint32_t STDMETHODCALLTYPE GetControllerSwitchState(uint32_t,gi1::GameInputSwitchPosition*) noexcept override{return 0;}
    uint32_t STDMETHODCALLTYPE GetKeyCount() noexcept override{return 0;}
    uint32_t STDMETHODCALLTYPE GetKeyState(uint32_t,gi1::GameInputKeyState*) noexcept override{return 0;}
    bool STDMETHODCALLTYPE GetMouseState(gi1::GameInputMouseState* x) noexcept override{return noState(x);}
    bool STDMETHODCALLTYPE GetArcadeStickState(gi1::GameInputArcadeStickState* x) noexcept override{return noState(x);}
    bool STDMETHODCALLTYPE GetFlightStickState(gi1::GameInputFlightStickState* x) noexcept override{return noState(x);}
    bool STDMETHODCALLTYPE GetGamepadState(gi1::GameInputGamepadState* x) noexcept override{
        if(!x)return false;::GameInputGamepadState s{};
        if(!owner_.GetGamepadState(&s))return noState(x);
        *x={static_cast<gi1::GameInputGamepadButtons>(s.buttons),s.leftTrigger,s.rightTrigger,s.leftThumbstickX,s.leftThumbstickY,s.rightThumbstickX,s.rightThumbstickY};return true;
    }
    bool STDMETHODCALLTYPE GetRacingWheelState(gi1::GameInputRacingWheelState* x) noexcept override{return noState(x);}
    bool STDMETHODCALLTYPE GetUiNavigationState(gi1::GameInputUiNavigationState* x) noexcept override{return noState(x);}
};
class Reading final : public Counted<::IGameInputReading,Reading> {
    Device& device_;const Snapshot value_;ReadingV1 v1_;
public:
    Reading(Device& d,Snapshot s):device_(d),value_(s),v1_(*this){device_.AddRef();}
    ~Reading(){device_.Release();}
    const Snapshot& snapshot() const noexcept{return value_;}
    bool permitsTemporal(uint64_t timestamp)const noexcept{return device_.permitsTemporal(timestamp);}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out) noexcept override{return query<::IGameInputReading,gi1::IGameInputReading>(this,&v1_,id,out);}
    GameInputKind STDMETHODCALLTYPE GetInputKind() noexcept override{return GameInputKindGamepad;}
    uint64_t STDMETHODCALLTYPE GetSequenceNumber(GameInputKind kind) noexcept override{return kind&GameInputKindGamepad?value_.sequence:0;}
    uint64_t STDMETHODCALLTYPE GetTimestamp() noexcept override{return value_.timestamp;}
    void STDMETHODCALLTYPE GetDevice(IGameInputDevice** x) noexcept override{if(x){device_.AddRef();*x=&device_;}}
    bool STDMETHODCALLTYPE GetRawReport(IGameInputRawDeviceReport** x) noexcept override{if(x)*x=nullptr;return false;}
    uint32_t STDMETHODCALLTYPE GetControllerAxisCount() noexcept override{return 0;}
    uint32_t STDMETHODCALLTYPE GetControllerAxisState(uint32_t,float*) noexcept override{return 0;}
    uint32_t STDMETHODCALLTYPE GetControllerButtonCount() noexcept override{return 0;}
    uint32_t STDMETHODCALLTYPE GetControllerButtonState(uint32_t,bool*) noexcept override{return 0;}
    uint32_t STDMETHODCALLTYPE GetControllerSwitchCount() noexcept override{return 0;}
    uint32_t STDMETHODCALLTYPE GetControllerSwitchState(uint32_t,GameInputSwitchPosition*) noexcept override{return 0;}
    uint32_t STDMETHODCALLTYPE GetKeyCount() noexcept override{return 0;}
    uint32_t STDMETHODCALLTYPE GetKeyState(uint32_t,GameInputKeyState*) noexcept override{return 0;}
    bool STDMETHODCALLTYPE GetMouseState(GameInputMouseState* x) noexcept override{return noState(x);}
    uint32_t STDMETHODCALLTYPE GetTouchCount() noexcept override{return 0;}
    uint32_t STDMETHODCALLTYPE GetTouchState(uint32_t,GameInputTouchState*) noexcept override{return 0;}
    bool STDMETHODCALLTYPE GetMotionState(GameInputMotionState* x) noexcept override{return noState(x);}
    bool STDMETHODCALLTYPE GetArcadeStickState(GameInputArcadeStickState* x) noexcept override{return noState(x);}
    bool STDMETHODCALLTYPE GetFlightStickState(GameInputFlightStickState* x) noexcept override{return noState(x);}
    bool STDMETHODCALLTYPE GetGamepadState(GameInputGamepadState* x) noexcept override{
        if(!x)return false;const auto& s=value_.state;
        *x={static_cast<GameInputGamepadButtons>(s.buttons),s.leftTrigger,s.rightTrigger,s.leftThumbstickX,s.leftThumbstickY,s.rightThumbstickX,s.rightThumbstickY};return true;
    }
    bool STDMETHODCALLTYPE GetRacingWheelState(GameInputRacingWheelState* x) noexcept override{return noState(x);}
    bool STDMETHODCALLTYPE GetUiNavigationState(GameInputUiNavigationState* x) noexcept override{return noState(x);}
};

template<class T> std::shared_ptr<T> adopt(T* p) {
    return std::shared_ptr<T>(p,[](T* value){value->Release();});
}
constexpr auto connectedStatus=static_cast<GameInputDeviceStatus>(static_cast<unsigned>(GameInputDeviceConnected)|static_cast<unsigned>(GameInputDeviceInputEnabled));
struct Event {
    std::shared_ptr<Device> device;
    std::shared_ptr<Reading> reading; // null for topology events
    uint64_t timestamp{};
    GameInputDeviceStatus current{},previous{};
};
using Callbacks=unified::CallbackRegistry<Event>;
using Worker=OwnerLoop<128>;
struct Runtime {
    const std::thread::id owner=std::this_thread::get_id();
    Worker* const worker;
    const bool gameMode;
    const unified::Mode mode;
    const uint32_t rumblePulseMs;
    const bool heldEnabled;
    std::mutex stateLock;
    std::atomic<uint64_t> lastFrame{0},readCount{0},readErrors{0};
    std::atomic<uint64_t> noReading{0},oldReference{0},missingDevice{0},staleFrame{0},otherErrors{0};
    // Read counters are protected by stateLock, copied before any trace I/O.
    using AdjacentCounts=std::array<uint64_t,static_cast<std::size_t>(unified::AdjacentReason::count)>;
    AdjacentCounts nextCounts{},previousCounts{};
    // v0 core includes forwarded v1 operations; v1 entry counters reveal
    // calls at the actual modern interface, including early validation failures.
    std::atomic<uint64_t> coreCurrent{0},coreCurrentGlobal{0},coreNext{0},corePrevious{0},coreTemporal{0};
    std::atomic<uint64_t> v1Current{0},v1Next{0},v1Previous{0};
    uint64_t partialFrames=0,lastReport=0,hybridRevision=0,correlationRevision=0,lastCorrelationReport=0;
    const unified::Mode hybridPrimary;
    uint64_t lastXInputReport=0,hybridStopSince=0;
    bool hybridStopWarned=false;
    struct PendingMotor {Lease lease;Motors value;uint32_t duration;uint64_t issued;};
    std::map<uint64_t,PendingMotor> pendingMotors;
    // Held only: keep stop edges separate from coalesced latest starts.
    std::map<uint64_t,PendingMotor> pendingHeldStops;
    struct Credit {Lease lease;uint64_t returned;};
    std::map<uint64_t,Credit> pendingCredits;
    // Never destroyed from loader lock. The module is pinned; owner explicitly closes.
    std::unique_ptr<Backend> backend;
    std::unique_ptr<unified::Win32XInputTransport> xtransport;
    std::unique_ptr<SdlPort> sdlPort;
    std::unique_ptr<unified::XInputBackend> xPort;
    unified::HybridBackend* hybridPort=nullptr;
    std::unique_ptr<InputBackend> port;
    std::unique_ptr<InputSession> session;
    std::map<uint64_t,std::shared_ptr<Device>> devices;
    std::map<uint64_t,std::shared_ptr<Reading>> latest;
    std::vector<uint64_t> readable; // successful observations in the last published poll
    History<std::shared_ptr<Reading>> history;
    Callbacks callbacks;
    std::map<uint64_t,std::vector<Event>> deferredEnumeration;
    std::atomic<bool> closed{false};
    bool refreshing=false;
    explicit Runtime(Worker* w,unified::Mode selected,unified::XInputBinding binding,const unified::HybridConfig& hybrid,uint32_t pulseMs,unified::HeldConfig held)
        :worker(w),gameMode(true),mode(selected),rumblePulseMs(pulseMs),heldEnabled(held.enabled&&selected==unified::Mode::xinput),hybridPrimary(hybrid.primary) {
        if(mode==unified::Mode::sdl3||mode==unified::Mode::hybrid){
            backend=std::make_unique<Backend>(false);
            sdlPort=std::make_unique<SdlPort>(*backend);
        }
        if(mode==unified::Mode::xinput||mode==unified::Mode::hybrid){
            xtransport=std::make_unique<unified::Win32XInputTransport>(binding.get,binding.set,gameTrace.load()!=nullptr);
            held.enabled=heldEnabled;
            xPort=std::make_unique<unified::XInputBackend>(*xtransport,held);
        }
        if(mode==unified::Mode::hybrid){
            auto combined=std::make_unique<unified::HybridBackend>(*xPort,*sdlPort,hybrid);
            hybridPort=combined.get();port=std::move(combined);
        }else if(mode==unified::Mode::sdl3)port=std::move(sdlPort);
        else port=std::move(xPort);
        session=std::make_unique<InputSession>(*port);
    }
    bool owns()const noexcept{return worker?worker->owns():std::this_thread::get_id()==owner;}
    template<class F> HRESULT dispatch(F&& f,bool waitForRoom=false) {
        if(closed)return GAMEINPUT_E_DEVICE_DISCONNECTED;
        if(owns())return std::forward<F>(f)();
        if(!worker)return RPC_E_WRONG_THREAD;
        auto r=worker->invoke(std::forward<F>(f),waitForRoom);
        if(r.status==DispatchStatus::full)return HRESULT_FROM_WIN32(ERROR_BUSY);
        if(r.status==DispatchStatus::closed)return GAMEINPUT_E_DEVICE_DISCONNECTED;
        return r.value;
    }
    template<class F> HRESULT readDispatch(F&& f) {
        if(!gameMode)return dispatch(std::forward<F>(f));
        // Game profile never waits behind a game callback for a read.
        // Lock only the committed values, not SDL IO or user callbacks.
        std::lock_guard<std::mutex> guard(stateLock);
        if(closed)return GAMEINPUT_E_DEVICE_DISCONNECTED;
        const auto stamp=lastFrame.load();
        if(!stamp||micros()-stamp>500000u){++readErrors;++staleFrame;return E_FAIL;}
        const auto result=std::forward<F>(f)();
        if(SUCCEEDED(result))++readCount;
        else {
            if(result==GAMEINPUT_E_READING_NOT_FOUND)++noReading;
            else {
                ++readErrors;
                if(result==GAMEINPUT_E_REFERENCE_READING_TOO_OLD)++oldReference;
                else if(result==GAMEINPUT_E_DEVICE_NOT_FOUND||result==GAMEINPUT_E_DEVICE_DISCONNECTED)++missingDevice;
                else ++otherErrors;
            }
        }
        return result;
    }
    uint64_t epochFor(IGameInputDevice* device,bool includeHistory=false) const noexcept {
        if(!device)return 0;
        for(const auto& item:devices)if(device==static_cast<IGameInputDevice*>(item.second.get()))return item.first;
        if(includeHistory)for(const auto& e:history.entries()){
            Ref<IGameInputDevice> d;e.value->GetDevice(&d.p);
            if(device==d.p)return e.snapshot.epoch;
        }
        return UINT64_MAX;
    }
    void reportXInput(bool final=false) noexcept {
        if(!xtransport||!gameTrace.load())return;
        auto& diagnostic=xtransport->diagnostics();
        const auto now=micros();
        if(!final&&lastXInputReport&&now-lastXInputReport<60000000u&&
            (!diagnostic.newAnomaly()||now-lastXInputReport<1000000u))return;
        lastXInputReport=now;diagnostic.reported();
        unsigned index=0;
        for(const auto& slot:diagnostic.slots()){
            trace("xinput probes slot=%u missing_function=%llu overflow_samples=%llu final=%u",index,
                static_cast<unsigned long long>(slot.missing),static_cast<unsigned long long>(slot.overflow),static_cast<unsigned>(final));
            for(const auto& e:slot.entries)if(e.count)trace(
                "xinput result slot=%u code=%lu count=%llu first_probe_ms=%llu last_probe_ms=%llu longest_run=%llu longest_span_ms=%llu",
                index,static_cast<unsigned long>(e.code),static_cast<unsigned long long>(e.count),
                static_cast<unsigned long long>(e.firstUs/1000u),static_cast<unsigned long long>(e.lastUs/1000u),
                static_cast<unsigned long long>(e.longestRun),static_cast<unsigned long long>(e.longestSpanUs/1000u));
            ++index;
        }
    }
    unified::XInputBackend& heldBackend() noexcept {
        // Only exclusive XInput admits this experimental policy.
        return *static_cast<unified::XInputBackend*>(port.get());
    }
    void drainHeld() {
        std::map<uint64_t,PendingMotor> starts,stops;
        std::map<uint64_t,Credit> credits;
        {std::lock_guard<std::mutex> lock(stateLock);
        starts.swap(pendingMotors);stops.swap(pendingHeldStops);credits.swap(pendingCredits);}
        auto& heldPort=heldBackend();
        bool stopFailed=false;
        for(const auto& item:stops){
            const auto& m=item.second;
            if(!session->read(m.lease).snapshot)continue;
            const auto reply=heldPort.heldOutput(m.lease.connection,{},0,m.issued);
            if(reply.main==Output::error){stopFailed=true;trace("held explicit stop failed");}
        }
        // No credit can reopen a latched episode, and no new starts after a
        // failed stop. The backend also enforces its complete/stop barrier.
        if(stopFailed)return;
        for(const auto& item:credits){
            const auto& c=item.second;
            const auto access=session->read(c.lease).access;
            const bool extended=access==Access::ok&&heldPort.credit(c.lease.connection,c.returned);
#ifdef GAMEINPUT_UNIFIED_TEST_TRANSPORT
            static unsigned creditReports=0;
            if(creditReports<24){++creditReports;trace("held test credit epoch=%llu returned=%llu access=%u extended=%u",
                static_cast<unsigned long long>(c.lease.connection.epoch),static_cast<unsigned long long>(c.returned),
                static_cast<unsigned>(access),static_cast<unsigned>(extended));}
#else
            (void)extended;
#endif
        }
        for(const auto& item:starts){
            const auto& m=item.second;
            if(micros()-m.issued>100000u||session->read(m.lease).access!=Access::ok)continue;
            const auto reply=heldPort.heldOutput(m.lease.connection,m.value,m.duration,m.issued);
            if(reply.main==Output::error)trace("held start/update failed");
#ifdef GAMEINPUT_UNIFIED_TEST_TRANSPORT
            static unsigned startReports=0;
            if(startReports<8){++startReports;trace("held test request epoch=%llu issued=%llu duration=%u main=%u",
                static_cast<unsigned long long>(m.lease.connection.epoch),static_cast<unsigned long long>(m.issued),
                m.duration,static_cast<unsigned>(reply.main));}
#endif
        }
    }
    // Owner-only periodic snapshot. No I/O per read; the only additional
    // work in hot read paths is a bounded counter increment when logging.
    void reportReadingHistory(bool final=false) noexcept {
        if(!gameTrace.load())return;
        AdjacentCounts forward{},backward{};
        {std::lock_guard<std::mutex> guard(stateLock);forward=nextCounts;backward=previousCounts;}
        const auto report=[&](const char* direction,const AdjacentCounts& c){
            trace("adjacent direction=%s retained_found=%llu retained_end=%llu quiet_current_end=%llu current_other_filter=%llu current_previous=%llu current_unavailable=%llu unknown_reference=%llu final=%u",
                direction,static_cast<unsigned long long>(c[0]),static_cast<unsigned long long>(c[1]),
                static_cast<unsigned long long>(c[2]),static_cast<unsigned long long>(c[3]),
                static_cast<unsigned long long>(c[4]),static_cast<unsigned long long>(c[5]),
                static_cast<unsigned long long>(c[6]),static_cast<unsigned>(final));
        };
        report("next",forward);report("previous",backward);
        trace("api_reads core_current=%llu core_current_global=%llu core_next=%llu core_previous=%llu core_temporal=%llu v1_current=%llu v1_next=%llu v1_previous=%llu final=%u",
            static_cast<unsigned long long>(coreCurrent.load()),static_cast<unsigned long long>(coreCurrentGlobal.load()),
            static_cast<unsigned long long>(coreNext.load()),static_cast<unsigned long long>(corePrevious.load()),
            static_cast<unsigned long long>(coreTemporal.load()),static_cast<unsigned long long>(v1Current.load()),
            static_cast<unsigned long long>(v1Next.load()),static_cast<unsigned long long>(v1Previous.load()),static_cast<unsigned>(final));
        const auto now=micros();
        const auto& entries=history.entries();
        trace("history_window size=%u capacity=512 oldest_order=%llu newest_order=%llu final=%u",
            static_cast<unsigned>(entries.size()),
            static_cast<unsigned long long>(entries.empty()?0:entries.front().snapshot.order),
            static_cast<unsigned long long>(entries.empty()?0:entries.back().snapshot.order),static_cast<unsigned>(final));
        // These collections are mutated only on this owner, readers cannot
        // change them. Bounded by current devices and 512 retained entries.
        for(const auto& item:latest){
            const auto& snapshot=item.second->snapshot();
            const auto retained=std::count_if(entries.begin(),entries.end(),[&](const auto& e){return e.snapshot.epoch==item.first;});
            trace("history_device id=%u epoch=%llu sequence=%llu latest_order=%llu age_ms=%llu retained=%u latest_in_ring=%u readable=%u final=%u",
                static_cast<unsigned>(snapshot.id),static_cast<unsigned long long>(item.first),
                static_cast<unsigned long long>(snapshot.sequence),static_cast<unsigned long long>(snapshot.order),
                static_cast<unsigned long long>(now>=snapshot.timestamp?(now-snapshot.timestamp)/1000u:0),
                static_cast<unsigned>(retained),static_cast<unsigned>(history.byOrder(snapshot.order)!=nullptr),
                static_cast<unsigned>(std::find(readable.begin(),readable.end(),item.first)!=readable.end()),static_cast<unsigned>(final));
        }
    }
    void reportHeartbeat(bool final=false) noexcept {
        if(!gameTrace.load())return;
        trace("heartbeat devices=%u history=%u reads=%llu errors=%llu no_reading=%llu legacy_errors=%llu old_reference=%llu missing_device=%llu stale_frame=%llu other=%llu partial_frames=%llu final=%u",
            static_cast<unsigned>(devices.size()),static_cast<unsigned>(history.entries().size()),
            static_cast<unsigned long long>(readCount.load()),static_cast<unsigned long long>(readErrors.load()),
            static_cast<unsigned long long>(noReading.load()),static_cast<unsigned long long>(readErrors.load()+noReading.load()),static_cast<unsigned long long>(oldReference.load()),
            static_cast<unsigned long long>(missingDevice.load()),static_cast<unsigned long long>(staleFrame.load()),
            static_cast<unsigned long long>(otherErrors.load()),static_cast<unsigned long long>(partialFrames),static_cast<unsigned>(final));
        reportReadingHistory(final);
    }
    HRESULT refresh() {
        if(!owns())return RPC_E_WRONG_THREAD;
        if(closed)return GAMEINPUT_E_DEVICE_DISCONNECTED;
        // A callback may read the already committed frame, never pump recursively.
        if(refreshing||callbacks.busy())return S_OK;
        struct Guard {bool& flag;explicit Guard(bool& f):flag(f){flag=true;}~Guard(){flag=false;}} guard(refreshing);
        // Async enumeration is deferred until the next owner refresh, not
        // performed on an autonomous thread. Deliver before new topology.
        auto pending=std::move(deferredEnumeration);
        deferredEnumeration.clear();
        bool callbackOk=true;
        for(const auto& item:pending)for(const auto& event:item.second)
            if(!callbacks.enumerate(item.first,event))callbackOk=false;
        auto frame=session->poll();
        reportXInput();
        if(hybridPort){
            const auto now=micros();
            if(hybridPort->status().stopPending){
                if(!hybridStopSince)hybridStopSince=now;
                if(!hybridStopWarned&&now-hybridStopSince>=2000000u){
                    hybridStopWarned=true;
                    trace("hybrid stop barrier pending observed_ms=%llu",static_cast<unsigned long long>((now-hybridStopSince)/1000u));
                }
            }else if(hybridStopSince){
                if(hybridStopWarned)trace("hybrid stop barrier recovered observed_ms=%llu",static_cast<unsigned long long>((now-hybridStopSince)/1000u));
                hybridStopSince=0;hybridStopWarned=false;
            }
        }
        if(hybridPort&&hybridRevision!=hybridPort->status().revision){
            const auto& status=hybridPort->status();hybridRevision=status.revision;
            trace("hybrid primary=%s primary_count=%u secondary_count=%u visible=%u complete=%u,%u partition=%s stop_pending=%u adaptive=%u",
                unified::modeName(hybridPrimary),static_cast<unsigned>(status.primaryCount),static_cast<unsigned>(status.secondaryCount),
                static_cast<unsigned>(status.visible),static_cast<unsigned>(status.primaryComplete),static_cast<unsigned>(status.secondaryComplete),
                unified::partitionName(status.partition),static_cast<unsigned>(status.stopPending),static_cast<unsigned>(status.adaptiveCount));
            for(const auto& item:hybridPort->candidates())
                trace("hybrid candidate provider=%s native_id=%u epoch=%llu VID=%04x PID=%04x",unified::modeName(item.key.provider),
                    static_cast<unsigned>(item.key.connection.id),static_cast<unsigned long long>(item.key.connection.epoch),
                    static_cast<unsigned>(item.value.vendor),static_cast<unsigned>(item.value.product));
            for(const auto& item:hybridPort->routes())
                trace("hybrid route owner=%s native_id=%u logical_id=%u epoch=%llu",unified::modeName(item.source.provider),
                    static_cast<unsigned>(item.source.connection.id),static_cast<unsigned>(item.logical.connection.id),
                    static_cast<unsigned long long>(item.logical.connection.epoch));
        }
        if(hybridPort&&correlationRevision!=hybridPort->correlation().revision()&&
            (!lastCorrelationReport||micros()-lastCorrelationReport>=1000000u)){
            lastCorrelationReport=micros();
            const auto& correlation=hybridPort->correlation();correlationRevision=correlation.revision();
            unsigned confirmed=0;
            for(const auto& e:correlation.evidence())if(e.confirmed())++confirmed;
            trace("correlation mode=%s candidates=%u confirmed=%u revision=%llu",
                unified::correlationName(hybridPort->correlationMode()),static_cast<unsigned>(correlation.evidence().size()),
                confirmed,static_cast<unsigned long long>(correlationRevision));
            for(const auto& e:correlation.evidence())
                trace("correlation pair primary=%s:%u/%llu secondary=%s:%u/%llu matches=%u distinct=%u confirmed=%u",
                    unified::modeName(e.primary.provider),static_cast<unsigned>(e.primary.connection.id),static_cast<unsigned long long>(e.primary.connection.epoch),
                    unified::modeName(e.secondary.provider),static_cast<unsigned>(e.secondary.connection.id),static_cast<unsigned long long>(e.secondary.connection.epoch),
                    e.matches,e.distinct,static_cast<unsigned>(e.confirmed()));
            if(!correlation.hints().empty()){
                const auto& h=correlation.hints().back();
                trace("correlation topology_hint event=%s primary=%s:%u/%llu secondary=%s:%u/%llu delta_us=%llu evidence_only=1",
                    h.arrival?"arrival":"departure",unified::modeName(h.primary.provider),static_cast<unsigned>(h.primary.connection.id),static_cast<unsigned long long>(h.primary.connection.epoch),
                    unified::modeName(h.secondary.provider),static_cast<unsigned>(h.secondary.connection.id),static_cast<unsigned long long>(h.secondary.connection.epoch),static_cast<unsigned long long>(h.delay));
            }
        }
        const bool complete=frame.access==Access::ok;
        const bool partial=frame.access==Access::incomplete;
        if(partial)++partialFrames;
        std::vector<Event> events;
        std::vector<std::pair<uint64_t,unified::ObservationDiagnostic>> notices;
        {std::lock_guard<std::mutex> guardState(stateLock);
        readable.clear();
        for(const auto& item:devices)item.second->invalidateObservation();
        if(complete){
            for(auto it=devices.begin();it!=devices.end();) {
                const auto token=it->second->lease().connection;
                const auto found=std::find_if(frame.batch.controllers.begin(),frame.batch.controllers.end(),[token](const auto& c){return c.connection==token;});
                if(found==frame.batch.controllers.end()){
                    it->second->disconnect();
                    if(gameMode)trace("disconnect epoch=%llu",static_cast<unsigned long long>(it->first));
                    pendingMotors.erase(it->first);pendingHeldStops.erase(it->first);pendingCredits.erase(it->first);
                    events.push_back({it->second,{},micros(),GameInputDeviceNoStatus,connectedStatus});
                    latest.erase(it->first);it=devices.erase(it);
                }else ++it;
            }
            for(const auto& c:frame.batch.controllers)if(!devices.count(c.connection.epoch)){
                auto d=adopt(new Device(*this,c,session->lease(c.connection)));
                devices.emplace(c.connection.epoch,d);
                if(gameMode)trace("connect id=%u epoch=%llu VID=%04x PID=%04x rumble=%u trigger=%u",static_cast<unsigned>(c.connection.id),static_cast<unsigned long long>(c.connection.epoch),static_cast<unsigned>(c.vendor),static_cast<unsigned>(c.product),static_cast<unsigned>(c.mainRumble),static_cast<unsigned>(c.triggerRumble));
                events.push_back({d,{},micros(),connectedStatus,GameInputDeviceNoStatus});
            }
        } // never publish topology from an incomplete inventory
        // Read latest values rather than trusting only the delta list. This
        // recovers the latest observation after an incomplete scan.
        std::vector<Snapshot> changes;
        for(const auto& item:devices){
            std::optional<Snapshot> sample;
            const auto lease=item.second->lease();
            if(complete){
                auto reply=session->read(lease);
                if(reply.access==Access::ok)sample=reply.snapshot;
            }else if(partial){
                // Exclusive mode transfers ownership of xPort into port.
                // Hybrid keeps the native adapter separately owned.
                if(mode==unified::Mode::xinput)
                    sample=static_cast<unified::XInputBackend*>(port.get())->confirmedLatest(lease.connection);
                else if(hybridPort&&xPort)
                    sample=hybridPort->partialLatest(lease.connection,
                        [this](Connection c){return xPort->confirmedLatest(c);});
            }
            if(!sample)continue;
            item.second->confirmObservation(std::max(micros(),sample->timestamp));
            readable.push_back(item.first);
            auto prev=latest.find(item.first);
            if(prev==latest.end()||prev->second->snapshot().order!=sample->order)changes.push_back(*sample);
        }
        const auto observedAt=micros();
        for(const auto& item:devices){
            const auto diagnostic=item.second->diagnoseObservation(observedAt);
            if(diagnostic.notice!=unified::ObservationNotice::none)notices.emplace_back(item.first,diagnostic);
        }
        std::sort(changes.begin(),changes.end(),[](const Snapshot& a,const Snapshot& b){return a.order<b.order;});
        for(const auto& s:changes){
            const auto& d=devices.at(s.epoch);
            auto reading=adopt(new Reading(*d,s));
            latest[s.epoch]=reading;
            if(history.append(s,reading))events.push_back({d,reading,s.timestamp,connectedStatus,connectedStatus});
        }
        lastFrame=(complete||!readable.empty())?micros():0;
        }
        // Trace rare diagnostic transitions outside the published-state lock.
        for(const auto& item:notices)trace("observation %s epoch=%llu uncertain_ms=%llu",
            item.second.notice==unified::ObservationNotice::recovered?"recovered":"unavailable",
            static_cast<unsigned long long>(item.first),static_cast<unsigned long long>(item.second.durationUs/1000u));
        // Game callbacks run after releasing the published-state lock.
        // Drain coalesced motor requests on owner, outside that lock.
        if(gameMode){
            if(heldEnabled)drainHeld();
            else {
            std::map<uint64_t,PendingMotor> output;
            {std::lock_guard<std::mutex> lock(stateLock);output.swap(pendingMotors);}
            // Drain explicit stops before starts across all active leases.
            // A failed stop makes the backend reject subsequent starts.
            for(bool startPass:{false,true})for(const auto& item:output){
                const auto& m=item.second;
                const bool start=m.duration&&(m.value.low||m.value.high||m.value.left||m.value.right);
                if(start!=startPass||(start&&micros()-m.issued>100000u))continue;
                const auto result=session->output(m.lease,m.value,m.duration);
                if(result.access!=Access::ok)trace("rumble rejected access=%u",static_cast<unsigned>(result.access));
            }
            }
            if(micros()-lastReport>=5000000u){
                lastReport=micros();
                reportHeartbeat();
            }
        }
        for(const auto& event:events)if(!callbacks.deliver(event))callbackOk=false;
        return complete&&callbackOk?S_OK:E_FAIL;
    }
    HRESULT getCurrent(IGameInputDevice* device,IGameInputReading** out) {
        if(!gameMode){const auto hr=refresh();if(FAILED(hr))return hr;}
        const auto epoch=epochFor(device);
        if(epoch==UINT64_MAX)return GAMEINPUT_E_DEVICE_DISCONNECTED;
        Reading* result=nullptr;
        for(const auto& item:latest)if((!epoch||item.first==epoch)&&std::find(readable.begin(),readable.end(),item.first)!=readable.end()){
            if(!result||item.second->snapshot().order>result->snapshot().order)result=item.second.get();
        }
        if(!result)return GAMEINPUT_E_READING_NOT_FOUND;
        if(heldEnabled){
            // Exact actually returned device, even for an unfiltered reading.
            // Credit collection is under readDispatch's published-state lock.
            const auto id=result->snapshot().epoch;
            const auto deviceIt=devices.find(id);
            if(deviceIt!=devices.end())pendingCredits[id]={deviceIt->second->lease(),micros()};
        }
        result->AddRef();*out=result;return S_OK;
    }
    HRESULT adjacent(IGameInputReading* reference,IGameInputDevice* device,bool next,IGameInputReading** out) {
        if(!reference)return E_INVALIDARG;
        if(!gameMode){const auto hr=refresh();if(FAILED(hr))return hr;}
        const auto epoch=epochFor(device,true);
        if(epoch==UINT64_MAX)return GAMEINPUT_E_DEVICE_NOT_FOUND;
        const bool fresh=epoch&&std::find(readable.begin(),readable.end(),epoch)!=readable.end();
        const auto result=unified::findAdjacent(history,latest,reference,epoch,next,fresh,
            [](const auto& value){return static_cast<IGameInputReading*>(value.get());});
        if(gameTrace.load())++(next?nextCounts:previousCounts)[static_cast<std::size_t>(result.reason)];
        if(result.value){(*result.value)->AddRef();*out=result.value->get();return S_OK;}
        return unified::adjacentNoReading(result.reason)?GAMEINPUT_E_READING_NOT_FOUND:GAMEINPUT_E_REFERENCE_READING_TOO_OLD;
    }
    HRESULT temporal(uint64_t timestamp,IGameInputDevice* device,IGameInputReading** out) {
        if(!device)return E_INVALIDARG;
        if(!gameMode){const auto hr=refresh();if(FAILED(hr))return hr;}
        const auto epoch=epochFor(device,true);
        if(epoch==UINT64_MAX)return GAMEINPUT_E_DEVICE_NOT_FOUND;
        if(timestamp>micros())return GAMEINPUT_E_TIMESTAMP_OUT_OF_RANGE;
        const auto* found=history.atOrBefore(timestamp,epoch);
        if(!found||!found->value->permitsTemporal(timestamp))return GAMEINPUT_E_READING_NOT_FOUND;
        found->value->AddRef();*out=found->value.get();return S_OK;
    }
    HRESULT addReading(const Callbacks::Scope& scope,IGameInputDevice* device,GameInputKind kind,
        float threshold,void* context,GameInputReadingCallback legacy,gi1::GameInputReadingCallback modern,GameInputCallbackToken* token) {
        if(token)*token=0;
        if(!legacy&&!modern)return E_INVALIDARG;
        if(!(kind&GameInputKindGamepad)||threshold!=0.0f)return E_NOTIMPL;
        if(!owns())return RPC_E_WRONG_THREAD;
        if(refreshing||callbacks.busy())return HRESULT_FROM_WIN32(ERROR_BUSY);
        auto hr=refresh();if(FAILED(hr))return hr;
        const auto epoch=epochFor(device);if(epoch==UINT64_MAX)return GAMEINPUT_E_DEVICE_NOT_FOUND;
        bool quotaWarning=false;
        const auto id=callbacks.add(scope,[epoch,context,legacy,modern](uint64_t t,const Event& event){
            if(!event.reading||(epoch&&event.device->lease().connection.epoch!=epoch))return;
            if(legacy)legacy(t,context,event.reading.get(),false);
            else {Ref<gi1::IGameInputReading> r;if(SUCCEEDED(as(event.reading.get(),&r.p)))modern(t,context,r.p);}
        },&quotaWarning);
        if(!id){
            if(quotaWarning)trace("callback quota reached; stop does not unregister a token");
            return HRESULT_FROM_WIN32(ERROR_TOO_MANY_CMDS);
        }
        if(token)*token=id;if(gameMode)trace("reading callback registered token=%llu",static_cast<unsigned long long>(id));return S_OK;
    }
    HRESULT addDevice(const Callbacks::Scope& scope,IGameInputDevice* device,GameInputKind kind,
        GameInputDeviceStatus filter,GameInputEnumerationKind enumeration,void* context,
        GameInputDeviceCallback legacy,gi1::GameInputDeviceCallback modern,GameInputCallbackToken* token) {
        if(token)*token=0;
        if((!legacy&&!modern)||!filter)return E_INVALIDARG;
        if(!(kind&GameInputKindGamepad))return E_NOTIMPL;
        if(enumeration!=GameInputBlockingEnumeration&&enumeration!=GameInputNoEnumeration&&enumeration!=GameInputAsyncEnumeration)return E_INVALIDARG;
        if(!owns())return RPC_E_WRONG_THREAD;
        if(refreshing||callbacks.busy())return HRESULT_FROM_WIN32(ERROR_BUSY);
        auto hr=refresh();if(FAILED(hr))return hr;
        const auto epoch=epochFor(device);if(epoch==UINT64_MAX)return GAMEINPUT_E_DEVICE_NOT_FOUND;
        bool quotaWarning=false;
        const auto id=callbacks.add(scope,[epoch,filter,context,legacy,modern](uint64_t t,const Event& event){
            if(event.reading||(epoch&&event.device->lease().connection.epoch!=epoch))return;
            if(!(filter&(event.current^event.previous)))return;
            if(legacy)legacy(t,context,event.device.get(),event.timestamp,event.current,event.previous);
            else{
                Ref<gi1::IGameInputDevice> d;
                auto status=[](GameInputDeviceStatus s){return s&GameInputDeviceConnected?gi1::GameInputDeviceConnected:gi1::GameInputDeviceNoStatus;};
                if(SUCCEEDED(as(event.device.get(),&d.p)))modern(t,context,d.p,event.timestamp,status(event.current),status(event.previous));
            }
        },&quotaWarning);
        if(!id){
            if(quotaWarning)trace("callback quota reached; stop does not unregister a token");
            return HRESULT_FROM_WIN32(ERROR_TOO_MANY_CMDS);
        }
        if(enumeration==GameInputAsyncEnumeration){
            try{
                std::vector<Event> initial;
                for(const auto& item:devices)initial.push_back({item.second,{},micros(),connectedStatus,GameInputDeviceNoStatus});
                deferredEnumeration.emplace(id,std::move(initial));
            }catch(...){callbacks.remove(scope,id);throw;}
        }
        if(token)*token=id;
        if(gameMode)trace("device callback registered token=%llu enumeration=%u",static_cast<unsigned long long>(id),static_cast<unsigned>(enumeration));
        if(enumeration==GameInputBlockingEnumeration){
            for(const auto& item:devices)if(!callbacks.enumerate(id,{item.second,{},micros(),connectedStatus,GameInputDeviceNoStatus})){
                callbacks.remove(scope,id);if(token)*token=0;return E_FAIL;
            }
        }
        return S_OK;
    }
    HRESULT findDevice(const APP_LOCAL_DEVICE_ID* id,IGameInputDevice** out) {
        if(!gameMode){const auto hr=refresh();if(FAILED(hr))return hr;}
        for(const auto& d:devices)if(!std::memcmp(id,&d.second->GetDeviceInfo()->deviceId,sizeof(*id))){
            d.second->AddRef();*out=d.second.get();return S_OK;
        }
        return GAMEINPUT_E_DEVICE_NOT_FOUND;
    }
    HRESULT queueMotor(Lease lease,Motors value,uint32_t duration) {
        std::lock_guard<std::mutex> guard(stateLock);
        if(closed||!devices.count(lease.connection.epoch))return GAMEINPUT_E_DEVICE_DISCONNECTED;
        // Last value per generation, maximum number of active pads. No
        // stale queued starts: worker checks age and session lease again.
        const PendingMotor request{lease,value,duration,micros()};
        if(heldEnabled&&(!duration||!(value.low||value.high||value.left||value.right))){
            pendingHeldStops[lease.connection.epoch]=request;
            pendingMotors.erase(lease.connection.epoch);
            pendingCredits.erase(lease.connection.epoch);
        }else pendingMotors[lease.connection.epoch]=request;
        return S_OK;
    }
    HRESULT rumble(Lease lease,Motors value,uint32_t duration) {
        if(closed)return GAMEINPUT_E_DEVICE_DISCONNECTED;
        // Don't enter SDL from a reentrant SDL hook while the scan is in
        // progress. Our own callbacks execute after polling and may output.
        if(refreshing&&!callbacks.busy())return HRESULT_FROM_WIN32(ERROR_BUSY);
        if(!callbacks.busy())refresh();
        const auto reply=session->output(lease,value,duration);
        return reply.access==Access::ok?S_OK:E_FAIL;
    }
    HRESULT shutdown() noexcept {
        if(!owns())return RPC_E_WRONG_THREAD;
        if(refreshing||callbacks.busy())return HRESULT_FROM_WIN32(ERROR_BUSY);
        if(closed)return S_FALSE;
        closed=true;
        reportHeartbeat(true);
        const auto result=session->close();
        callbacks.clear();deferredEnumeration.clear();
        {std::lock_guard<std::mutex> guard(stateLock);
        for(auto& d:devices)d.second->disconnect();
        latest.clear();readable.clear();history.clear();devices.clear();pendingMotors.clear();pendingHeldStops.clear();pendingCredits.clear();}
        if(result!=Access::ok&&port)port->stopOutputs(); // best-effort retry on owner
        reportXInput(true);
        session.reset();port.reset();hybridPort=nullptr;xPort.reset();sdlPort.reset();backend.reset();xtransport.reset();
        if(gameMode)trace("explicit shutdown completed");
        return result==Access::ok?S_OK:E_FAIL;
    }
};
template<class F> HRESULT guarded(F&& f) noexcept {
    try{return f();}catch(const std::bad_alloc&){return E_OUTOFMEMORY;}catch(...){return E_FAIL;}
}
void Device::SetRumbleState(const GameInputRumbleParams* p) noexcept {
    auto value=p?motors(p->lowFrequency,p->highFrequency,p->leftTrigger,p->rightTrigger):Motors{};
    if(p&&(runtime_.mode==unified::Mode::xinput||(runtime_.mode==unified::Mode::hybrid&&unified::hybridXInput(lease_.connection.id)))){
        const auto classic=input_math::ClassicRumble(p->lowFrequency,p->highFrequency,p->leftTrigger,p->rightTrigger);
        value={classic.low,classic.high,0,0}; // legacy XInput four-to-two policy
    }
    const auto duration=p?runtime_.rumblePulseMs:0u;
    // Both starts and stops are serialized and generation-checked. A stop
    // waits for mailbox admission instead of being silently dropped if full.
    guarded([&]{if(runtime_.gameMode)return runtime_.queueMotor(lease_,value,duration);return runtime_.dispatch([&]{return runtime_.rumble(lease_,value,duration);},duration==0||!(value.low||value.high||value.left||value.right));});
}

class InputV1 final : public View<::IGameInput,gi1::IGameInput> {
    Runtime& runtime_;
    const Callbacks::Scope& scope_;
public:
    InputV1(::IGameInput& owner,Runtime& runtime,const Callbacks::Scope& scope):View(owner),runtime_(runtime),scope_(scope){}
    uint64_t STDMETHODCALLTYPE GetCurrentTimestamp() noexcept override{return owner_.GetCurrentTimestamp();}
    HRESULT STDMETHODCALLTYPE GetCurrentReading(gi1::GameInputKind kind,gi1::IGameInputDevice* device,gi1::IGameInputReading** x) noexcept override{
        if(gameTrace.load())++runtime_.v1Current;
        if(!x)return E_POINTER;*x=nullptr;Ref<::IGameInputDevice> d;Ref<::IGameInputReading> reading;
        if(device&&FAILED(as(device,&d.p)))return GAMEINPUT_E_DEVICE_NOT_FOUND;
        const auto hr=owner_.GetCurrentReading(static_cast<GameInputKind>(kind),d.p,&reading.p);
        return FAILED(hr)?hr:as(reading.p,x);
    }
    HRESULT adjacent(gi1::IGameInputReading* ref,gi1::GameInputKind kind,gi1::IGameInputDevice* device,gi1::IGameInputReading** x,bool next) noexcept {
        if(gameTrace.load())++(next?runtime_.v1Next:runtime_.v1Previous);
        if(!x)return E_POINTER;*x=nullptr;
        Ref<::IGameInputReading> r,result;Ref<::IGameInputDevice> d;
        if(!ref||FAILED(as(ref,&r.p)))return E_INVALIDARG;
        if(device&&FAILED(as(device,&d.p)))return GAMEINPUT_E_DEVICE_NOT_FOUND;
        const auto hr=next?owner_.GetNextReading(r.p,static_cast<GameInputKind>(kind),d.p,&result.p):owner_.GetPreviousReading(r.p,static_cast<GameInputKind>(kind),d.p,&result.p);
        return FAILED(hr)?hr:as(result.p,x);
    }
    HRESULT STDMETHODCALLTYPE GetNextReading(gi1::IGameInputReading* r,gi1::GameInputKind kind,gi1::IGameInputDevice* d,gi1::IGameInputReading** x) noexcept override{return adjacent(r,kind,d,x,true);}
    HRESULT STDMETHODCALLTYPE GetPreviousReading(gi1::IGameInputReading* r,gi1::GameInputKind kind,gi1::IGameInputDevice* d,gi1::IGameInputReading** x) noexcept override{return adjacent(r,kind,d,x,false);}
    HRESULT STDMETHODCALLTYPE RegisterReadingCallback(gi1::IGameInputDevice* device,gi1::GameInputKind kind,void* context,gi1::GameInputReadingCallback cb,gi1::GameInputCallbackToken* t) noexcept override{
        if(t)*t=0;Ref<::IGameInputDevice> d;
        if(device&&FAILED(as(device,&d.p)))return GAMEINPUT_E_DEVICE_NOT_FOUND;
        return guarded([&]{if(runtime_.gameMode&&runtime_.callbacks.busy())return HRESULT_FROM_WIN32(ERROR_BUSY);return runtime_.dispatch([&]{return runtime_.addReading(scope_,d.p,static_cast<GameInputKind>(kind),0.0f,context,nullptr,cb,t);});});
    }
    HRESULT STDMETHODCALLTYPE RegisterDeviceCallback(gi1::IGameInputDevice* device,gi1::GameInputKind kind,gi1::GameInputDeviceStatus filter,gi1::GameInputEnumerationKind enumeration,void* context,gi1::GameInputDeviceCallback cb,gi1::GameInputCallbackToken* t) noexcept override{
        if(t)*t=0;Ref<::IGameInputDevice> d;
        if(device&&FAILED(as(device,&d.p)))return GAMEINPUT_E_DEVICE_NOT_FOUND;
        return guarded([&]{if(runtime_.gameMode&&runtime_.callbacks.busy())return HRESULT_FROM_WIN32(ERROR_BUSY);return runtime_.dispatch([&]{return runtime_.addDevice(scope_,d.p,static_cast<GameInputKind>(kind),static_cast<GameInputDeviceStatus>(filter),static_cast<GameInputEnumerationKind>(enumeration),context,nullptr,cb,t);});});
    }
    HRESULT STDMETHODCALLTYPE RegisterSystemButtonCallback(gi1::IGameInputDevice*,gi1::GameInputSystemButtons,void*,gi1::GameInputSystemButtonCallback,gi1::GameInputCallbackToken* t) noexcept override{return tokenUnsupported(t);}
    HRESULT STDMETHODCALLTYPE RegisterKeyboardLayoutCallback(gi1::IGameInputDevice*,void*,gi1::GameInputKeyboardLayoutCallback,gi1::GameInputCallbackToken* t) noexcept override{return tokenUnsupported(t);}
    void STDMETHODCALLTYPE StopCallback(gi1::GameInputCallbackToken t) noexcept override{owner_.StopCallback(t);}
    bool STDMETHODCALLTYPE UnregisterCallback(gi1::GameInputCallbackToken t) noexcept override{return runtime_.callbacks.removeWait(scope_,t,{[](std::uint64_t token,std::uint64_t ms,void*) noexcept {
        trace("callback unregister waiting token=%llu elapsed_ms=%llu",static_cast<unsigned long long>(token),static_cast<unsigned long long>(ms));
    }});}
    HRESULT STDMETHODCALLTYPE CreateDispatcher(gi1::IGameInputDispatcher** x) noexcept override{return unsupported(x);}
    HRESULT STDMETHODCALLTYPE FindDeviceFromId(const APP_LOCAL_DEVICE_ID* id,gi1::IGameInputDevice** x) noexcept override{
        if(!x)return E_POINTER;*x=nullptr;Ref<::IGameInputDevice> result;
        const auto hr=owner_.FindDeviceFromId(id,&result.p);return FAILED(hr)?hr:as(result.p,x);
    }
    HRESULT STDMETHODCALLTYPE FindDeviceFromPlatformString(LPCWSTR,gi1::IGameInputDevice** x) noexcept override{return unsupported(x);}
    void STDMETHODCALLTYPE SetFocusPolicy(gi1::GameInputFocusPolicy) noexcept override{}
};
class Input final : public Counted<::IGameInput,Input> {
    Runtime& runtime_;const Callbacks::Scope scope_=std::make_shared<int>(0);InputV1 v1_;
public:
    explicit Input(Runtime& r):runtime_(r),v1_(*this,r,scope_){}
    ~Input(){
        // Scope cancellation prevents new invocations but cannot revoke a
        // callback already executing. The caller must unregister successfully
        // before freeing its own callback context.
        if(runtime_.callbacks.removeScope(scope_))trace("callback scope released with invocation in flight; unregister before freeing context");
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out) noexcept override{return query<::IGameInput,gi1::IGameInput>(this,&v1_,id,out);}
    uint64_t STDMETHODCALLTYPE GetCurrentTimestamp() noexcept override{return micros();}
    HRESULT STDMETHODCALLTYPE GetCurrentReading(GameInputKind kind,IGameInputDevice* device,IGameInputReading** x) noexcept override{
        if(gameTrace.load()){++runtime_.coreCurrent;if(!device)++runtime_.coreCurrentGlobal;}
        if(!x)return E_POINTER;*x=nullptr;
        if(!(kind&GameInputKindGamepad))return GAMEINPUT_E_READING_NOT_FOUND;
        return guarded([&]{return runtime_.readDispatch([&]{return runtime_.getCurrent(device,x);});});
    }
    HRESULT adjacent(IGameInputReading* reference,GameInputKind kind,IGameInputDevice* device,IGameInputReading** x,bool next) noexcept {
        if(gameTrace.load())++(next?runtime_.coreNext:runtime_.corePrevious);
        if(!x)return E_POINTER;*x=nullptr;
        if(!(kind&GameInputKindGamepad))return GAMEINPUT_E_READING_NOT_FOUND;
        return guarded([&]{return runtime_.readDispatch([&]{return runtime_.adjacent(reference,device,next,x);});});
    }
    HRESULT STDMETHODCALLTYPE GetNextReading(IGameInputReading* r,GameInputKind k,IGameInputDevice* d,IGameInputReading** x) noexcept override{return adjacent(r,k,d,x,true);}
    HRESULT STDMETHODCALLTYPE GetPreviousReading(IGameInputReading* r,GameInputKind k,IGameInputDevice* d,IGameInputReading** x) noexcept override{return adjacent(r,k,d,x,false);}
    HRESULT STDMETHODCALLTYPE GetTemporalReading(uint64_t t,IGameInputDevice* d,IGameInputReading** x) noexcept override{
        if(gameTrace.load())++runtime_.coreTemporal;
        if(!x)return E_POINTER;*x=nullptr;return guarded([&]{return runtime_.readDispatch([&]{return runtime_.temporal(t,d,x);});});
    }
    HRESULT STDMETHODCALLTYPE RegisterReadingCallback(IGameInputDevice* d,GameInputKind k,float threshold,void* context,GameInputReadingCallback cb,GameInputCallbackToken* t) noexcept override{
        if(t)*t=0;return guarded([&]{if(runtime_.gameMode&&runtime_.callbacks.busy())return HRESULT_FROM_WIN32(ERROR_BUSY);return runtime_.dispatch([&]{return runtime_.addReading(scope_,d,k,threshold,context,cb,nullptr,t);});});
    }
    HRESULT STDMETHODCALLTYPE RegisterDeviceCallback(IGameInputDevice* d,GameInputKind k,GameInputDeviceStatus status,GameInputEnumerationKind enumeration,void* context,GameInputDeviceCallback cb,GameInputCallbackToken* t) noexcept override{
        if(t)*t=0;return guarded([&]{if(runtime_.gameMode&&runtime_.callbacks.busy())return HRESULT_FROM_WIN32(ERROR_BUSY);return runtime_.dispatch([&]{return runtime_.addDevice(scope_,d,k,status,enumeration,context,cb,nullptr,t);});});
    }
    HRESULT STDMETHODCALLTYPE RegisterGuideButtonCallback(IGameInputDevice*,void*,GameInputGuideButtonCallback,GameInputCallbackToken* t) noexcept override{return tokenUnsupported(t);}
    HRESULT STDMETHODCALLTYPE RegisterKeyboardLayoutCallback(IGameInputDevice*,void*,GameInputKeyboardLayoutCallback,GameInputCallbackToken* t) noexcept override{return tokenUnsupported(t);}
    void STDMETHODCALLTYPE StopCallback(GameInputCallbackToken t) noexcept override{
        if(runtime_.gameMode)runtime_.callbacks.stop(scope_,t);
        else guarded([&]{return runtime_.dispatch([&]{runtime_.callbacks.stop(scope_,t);return S_OK;},true);});
    }
    bool STDMETHODCALLTYPE UnregisterCallback(GameInputCallbackToken t,uint64_t timeout) noexcept override{
        return runtime_.callbacks.remove(scope_,t,timeout);
    }
    HRESULT STDMETHODCALLTYPE CreateDispatcher(IGameInputDispatcher** x) noexcept override{trace("CreateDispatcher E_NOTIMPL");return unsupported(x);}
    HRESULT STDMETHODCALLTYPE CreateAggregateDevice(GameInputKind,IGameInputDevice** x) noexcept override{return unsupported(x);}
    HRESULT STDMETHODCALLTYPE FindDeviceFromId(const APP_LOCAL_DEVICE_ID* id,IGameInputDevice** x) noexcept override{
        if(!x)return E_POINTER;*x=nullptr;if(!id)return E_POINTER;
        return guarded([&]{return runtime_.readDispatch([&]{return runtime_.findDevice(id,x);});});
    }
    HRESULT STDMETHODCALLTYPE FindDeviceFromObject(IUnknown*,IGameInputDevice** x) noexcept override{return unsupported(x);}
    HRESULT STDMETHODCALLTYPE FindDeviceFromPlatformHandle(HANDLE,IGameInputDevice** x) noexcept override{return unsupported(x);}
    HRESULT STDMETHODCALLTYPE FindDeviceFromPlatformString(LPCWSTR,IGameInputDevice** x) noexcept override{return unsupported(x);}
    HRESULT STDMETHODCALLTYPE EnableOemDeviceSupport(uint16_t,uint16_t,uint8_t,uint8_t) noexcept override{return E_NOTIMPL;}
    void STDMETHODCALLTYPE SetFocusPolicy(GameInputFocusPolicy) noexcept override{}
};
Runtime* runtime=nullptr; // pinned; backend disposed only by explicit shutdown
Worker* ownerWorker=nullptr; // intentionally no static thread destructor under loader lock
std::mutex factoryLock;
std::thread::id initThread;
bool starting=false,stopping=false;
HRESULT workerClose=E_FAIL;
int moduleAnchor=0;
// Only startup failures are eligible for Auto fallback. Both candidate
// resources are released on a failed attempt except an admitted SDL module
// with resolved delay-import addresses, retained for pinned module lifetime.
HRESULT startBackend(const unified::Config& cfg,unified::Mode selected) {
        unified::XInputBinding binding{};
        struct InitGuard {
            bool sdl=false;HMODULE xinput=nullptr;bool keep=false;
            ~InitGuard(){if(!keep){if(sdl)SDL_QuitSubSystem(SDL_INIT_GAMEPAD);if(xinput)FreeLibrary(xinput);}}
        } guard;
        if(selected==unified::Mode::sdl3||selected==unified::Mode::hybrid){
            const auto loaded=unified::loadSdl(cfg.directory);
            if(FAILED(loaded)){trace("SDL local load failed hr=%08lx",static_cast<unsigned long>(loaded));return loaded;}
            if(SDL_GetVersion()!=SDL_VERSIONNUM(3,4,22))return HRESULT_FROM_WIN32(ERROR_REVISION_MISMATCH);
            const auto existing=SDL_WasInit(0);
            if(existing&&(!cfg.share||!(existing&SDL_INIT_GAMEPAD)||!SDL_IsMainThread()))
                return HRESULT_FROM_WIN32(ERROR_BUSY);
            if(!existing){
                SDL_SetMainReady();
                const bool normal=SDL_SetHintWithPriority(SDL_HINT_JOYSTICK_GAMEINPUT,"0",SDL_HINT_OVERRIDE);
                const bool raw=SDL_SetHintWithPriority(SDL_HINT_JOYSTICK_GAMEINPUT_RAW,"0",SDL_HINT_OVERRIDE);
                if(!normal||!raw||SDL_GetHintBoolean(SDL_HINT_JOYSTICK_GAMEINPUT,true)||
                    SDL_GetHintBoolean(SDL_HINT_JOYSTICK_GAMEINPUT_RAW,true)){
                    trace("SDL GameInput hint guard failed");
                    return E_FAIL;
                }
                trace("SDL GameInput hints guarded gameinput=0 raw=0");
            }else{
                // Shared, already-initialized SDL cannot be safely
                // reconfigured; do not mutate the host's process-wide hints.
                if(SDL_GetHintBoolean(SDL_HINT_JOYSTICK_GAMEINPUT,false)||
                    SDL_GetHintBoolean(SDL_HINT_JOYSTICK_GAMEINPUT_RAW,false)){
                    trace("SDL shared GameInput hint active; refuse unsafe sharing");
                    return HRESULT_FROM_WIN32(ERROR_BUSY);
                }
                trace("SDL shared hints unchanged; preexisting driver state not guaranteed");
            }
            if(!SDL_InitSubSystem(SDL_INIT_GAMEPAD)){trace("SDL init failed: %s",SDL_GetError());return E_FAIL;}
            guard.sdl=true;
        }
        if(selected==unified::Mode::xinput||selected==unified::Mode::hybrid){
            binding=unified::loadXInput();
            if(!binding.get)return HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND);
            guard.xinput=binding.module;
        }
        auto w=std::make_unique<Worker>();
        auto slot=std::make_shared<Runtime*>(nullptr);
        Worker* raw=w.get();
        if(!w->start(std::chrono::milliseconds(8),[raw,slot,selected,binding,hybrid=cfg.hybrid,pulseMs=cfg.rumblePulseMs,held=cfg.held]{
            auto candidate=std::make_unique<Runtime>(raw,selected,binding,hybrid,pulseMs,held);
            trace("rumble requested=%s effective=%s pulse_ms=%u hold_liveness_ms=%u hold_cap_ms=%u",held.enabled?"held":"pulse",
                candidate->heldEnabled?"held":"pulse",pulseMs,held.livenessMs,held.capMs);
            // Prime the latest frame before publishing the facade. An empty
            // complete inventory is valid; a transient failure can recover.
            const auto initial=candidate->refresh();
            trace("initial inventory mode=%s status=%08lx",unified::modeName(selected),static_cast<unsigned long>(initial));
            *slot=candidate.release();return true;
        },[slot]{(*slot)->refresh();},[slot]{workerClose=(*slot)->shutdown();}))
            return E_FAIL;
        auto candidate=*slot;
        {
            std::lock_guard<std::mutex> lock(factoryLock);
            runtime=candidate;ownerWorker=w.release();initThread=std::this_thread::get_id();
            guard.keep=true; // module reference and optional SDL init live until explicit shutdown
        }
        return S_OK;
}

}
#ifdef _M_IX86
#pragma comment(linker,"/EXPORT:GameInputCreate=_GameInputCreate@4")
#pragma comment(linker,"/EXPORT:GameInputUnifiedShutdown=_GameInputUnifiedShutdown@0")
#pragma comment(linker,"/EXPORT:GameInputUnifiedPump=_GameInputUnifiedPump@0")
#pragma comment(linker,"/EXPORT:GameInputUnifiedGetBackend=_GameInputUnifiedGetBackend@4")
#endif
extern "C" __declspec(dllexport) HRESULT WINAPI GameInputCreate(IGameInput** output) noexcept {
    if(!output)return E_POINTER;*output=nullptr;
    return guarded([&]()->HRESULT{
        // Configuration is game-local and immutable after the first success.
        {
            std::lock_guard<std::mutex> lock(factoryLock);
            if(starting||stopping){trace("GameInputCreate reentrant or stopping rejected");return HRESULT_FROM_WIN32(ERROR_BUSY);}
            if(runtime){
                if(runtime->closed)return GAMEINPUT_E_DEVICE_DISCONNECTED;
                *output=new Input(*runtime);return S_OK;
            }
            starting=true;
        }
        struct StartingGuard {
            ~StartingGuard(){std::lock_guard<std::mutex> lock(factoryLock);starting=false;}
        } startingGuard;
        const auto cfg=unified::loadConfig(&moduleAnchor);
        if(cfg.logging&&!gameTrace.load()){
            auto log=std::make_unique<GameTrace>(cfg.directory);
            if(log->valid()){gameTrace.store(log.release());trace("logging format=rc5 cap_bytes=67108864 heartbeat_ms=5000 history=1");}
        }
        if(cfg.mode==unified::Mode::invalid){trace("invalid Backend/Hybrid configuration");return E_INVALIDARG;}
        trace("configuration environment backend_override=%u logging_override=%u",static_cast<unsigned>(cfg.envMode),static_cast<unsigned>(cfg.envLogging));
        trace("GameInput unified 0.1.0-rc.5 requested=%s priority=%s,%s fallback=%u",
            unified::modeName(cfg.mode),unified::modeName(cfg.priority.first),unified::modeName(cfg.priority.second),
            static_cast<unsigned>(cfg.fallback));
        HMODULE module=nullptr;
        if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN|GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
            reinterpret_cast<LPCWSTR>(&moduleAnchor),&module))return HRESULT_FROM_WIN32(GetLastError());
        const auto plan=unified::makePlan(cfg.mode,cfg.priority,cfg.fallback);
        const auto attempt=[&](unified::Mode candidate){
            trace("backend attempt=%s",unified::modeName(candidate));
            const auto result=startBackend(cfg,candidate);
            if(FAILED(result))trace("backend failed=%s hr=%08lx",unified::modeName(candidate),static_cast<unsigned long>(result));
            return result;
        };
        unified::Selection<HRESULT> chosen;
        if(cfg.mode==unified::Mode::hybrid){
            const auto hr=attempt(cfg.mode);
            chosen={SUCCEEDED(hr)?cfg.mode:unified::Mode::invalid,hr,1};
        }else chosen=unified::choose<HRESULT>(plan,E_INVALIDARG,attempt,[](HRESULT hr){return SUCCEEDED(hr);});
        if(chosen.selected==unified::Mode::invalid){
            trace("backend selection failed attempts=%u hr=%08lx",chosen.attempts,static_cast<unsigned long>(chosen.status));
            return chosen.status;
        }
        trace("backend selected=%s attempts=%u",unified::modeName(chosen.selected),chosen.attempts);
        *output=new Input(*runtime);trace("GameInputCreate success worker=1");return S_OK;
    });
}
extern "C" __declspec(dllexport) HRESULT WINAPI GameInputUnifiedShutdown() noexcept {
    return guarded([]()->HRESULT{
        Runtime* r=nullptr;Worker* w=nullptr;
        {
            std::lock_guard<std::mutex> lock(factoryLock);
            if(starting||stopping)return HRESULT_FROM_WIN32(ERROR_BUSY);
            if(!runtime)return S_FALSE;
            if(runtime->closed)return S_FALSE;
            if(std::this_thread::get_id()!=initThread)return ownerWorker&&ownerWorker->owns()?HRESULT_FROM_WIN32(ERROR_BUSY):RPC_E_WRONG_THREAD;
            if(!ownerWorker&&(runtime->refreshing||runtime->callbacks.busy()))return HRESULT_FROM_WIN32(ERROR_BUSY);
            r=runtime;w=ownerWorker;stopping=true;
        }
        // No factory lock while waiting: user callbacks may call the factory
        // or other methods. Stop admission, drain accepted commands, dispose
        // gamepads on owner, then release only our SDL reference on init thread.
        HRESULT hr=E_FAIL;
        if(w){if(w->stop())hr=workerClose;}
        else hr=r->shutdown();
        if(r->closed&&(r->mode==unified::Mode::sdl3||r->mode==unified::Mode::hybrid))SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
        {std::lock_guard<std::mutex> lock(factoryLock);stopping=false;}
        return hr;
    });
}
extern "C" __declspec(dllexport) HRESULT WINAPI GameInputUnifiedPump() noexcept {
    return guarded([]()->HRESULT{
        Runtime* r=nullptr;
        {std::lock_guard<std::mutex> lock(factoryLock);if(starting||stopping)return HRESULT_FROM_WIN32(ERROR_BUSY);r=runtime;}
        if(!r)return E_FAIL;
        return r->dispatch([&]{if(r->refreshing||r->callbacks.busy())return HRESULT_FROM_WIN32(ERROR_BUSY);return r->refresh();});
    });
}



// Diagnostics only: 0 = not selected, 1 = XInput, 2 = SDL3, 3 = Hybrid.
extern "C" __declspec(dllexport) HRESULT WINAPI GameInputUnifiedGetBackend(UINT32* selected) noexcept {
    if(!selected)return E_POINTER;*selected=0;
    return guarded([&]()->HRESULT{
        std::lock_guard<std::mutex> lock(factoryLock);
        if(starting||stopping)return HRESULT_FROM_WIN32(ERROR_BUSY);
        if(!runtime||runtime->closed)return S_FALSE;
        *selected=runtime->mode==unified::Mode::xinput?1u:runtime->mode==unified::Mode::sdl3?2u:3u;
        return S_OK;
    });
}

