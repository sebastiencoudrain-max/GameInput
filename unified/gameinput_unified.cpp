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
#include "published_state.hpp"
#include "../backends/sdl3/sdl3_poc/owner_loop.hpp"
#include "trace.hpp"
#include "trace_reports.hpp"
#include "api_gaps.hpp"
#include "dispatcher_state.hpp"
#include "reading_threshold.hpp"
#include "focus_policy.hpp"
#include "gameinput_v2.hpp"
#include "device_extras.hpp"
#include "joystick_state.hpp"
#include "force_feedback.hpp"
#include "ffb_lifecycle.hpp"
#include "keyboard_mouse.hpp"
#include "session_metrics.hpp"
#include "backend_loader.hpp"
#include "hybrid_backend.hpp"
#include <SDL3/SDL_main.h>
#include <array>
#include <atomic>
#include <cstring>
#include <mutex>
#include <set>
#include <new>

// Build-generated from unified/VERSION, also used by the PE resource.
#include "version_generated.h"
// Delay-loaded SDL3 imports are resolved only after a local module is admitted.
extern "C" const PfnDliHook __pfnDliNotifyHook2 = unified::delayHook;
namespace gi1=GameInput::v1;
using namespace gi_sdl;
namespace {
// 1.0, evidence only: count calls to unimplemented API surfaces while
// logging is enabled. No API result changes. Reported by the owner heartbeat.
unified::ApiGapCounters apiGaps;
inline void gap(unified::ApiGap g) noexcept {if(gameTrace.load())apiGaps.hit(g);}
// 1.6: GUIDs of the platform:Windows lines of [SDL3] MappingsFile. Written by
// the init thread before the owner worker starts, read-only afterwards.
std::vector<std::string> sdlFileMappings;
// 1.7: [SDL3Devices] registration (same lifetime rule; the owner appends to
// sdlKnownDevices after it starts).
std::wstring sdlIniPath;
bool sdlRegisterDevices=false;
std::vector<unified::hid_preferences::Id> sdlKnownDevices;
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
// 1.4: objects answering v0, v1 and v2 identities.
template<class V0,class V1,class V2> HRESULT query(V0* owner,V1* view1,V2* view2,REFIID id,void** out) noexcept {
    if(!out)return E_POINTER;*out=nullptr;
    if(id==__uuidof(V2)){*out=static_cast<V2*>(view2);owner->AddRef();return S_OK;}
    return query<V0,V1>(owner,view1,id,out);
}
template<class Interface,class Self> class Counted : public Interface {
    std::atomic<ULONG> refs_{1};
public:
    ULONG STDMETHODCALLTYPE AddRef() noexcept override{return ++refs_;}
    ULONG STDMETHODCALLTYPE Release() noexcept override{auto n=--refs_;if(!n)delete static_cast<Self*>(this);return n;}
};

// 1.1: IGameInputDispatcher. All GameInput work (polling, history, callback
// delivery) already runs on the runtime's serialized owner thread, so a
// dispatcher never has queued work: Dispatch() ignores its quota and returns
// false ("no work remaining"), and the wait handle duplicates a manual-reset
// event that is never signaled. Callbacks are not moved to the thread calling
// Dispatch(). Same observable contract as the third-party Baldur's Gate 3
// workaround reviewed for 1.1; see unified/README.md and dispatcher_state.hpp.
unified::DispatcherStats dispatcherStats;
// 1.5: motion sampling starts on the first v2 request for sensors (any thread).
unified::SensorDemand sensorDemand;
inline void requestSensors(const char* where) noexcept {
    if(sensorDemand.request())trace("sensors requested by=%s",where);
}
// 1.5: capabilities sampled once when a logical device is published.
// 1.5: SDL3 joystick (wheel, arcade/flight stick, generic controller) shape.
struct JoystickProfile {
    unified::JoystickLayout layout;
    uint32_t kinds=0;
    unified::WheelOptions wheel;
    // 1.5: one force feedback motor when SDL3 exposes a haptic device.
    uint32_t ffbKinds=0;   // unified::ffb::bit(Kind) mask
    uint32_t ffbAxes=0;    // GameInputFeedbackAxes
    bool ffbGain=false;
};
// Fills supportedAxes and the eleven is*EffectSupported flags, which follow
// GameInputForceFeedbackEffectKind order in every API version.
template<class MotorInfo> void fillMotor(MotorInfo& m,const JoystickProfile& p) noexcept {
    m.supportedAxes=static_cast<decltype(m.supportedAxes)>(p.ffbAxes);
    bool* flags=&m.isConstantEffectSupported;
    for(uint32_t k=0;k<static_cast<uint32_t>(unified::ffb::Kind::count);++k)
        flags[k]=unified::ffb::supported(p.ffbKinds,static_cast<unified::ffb::Kind>(k));
}
// Input kinds this runtime can publish (gamepads; SDL3 joysticks since 1.5).
constexpr uint32_t supportedKinds=unified::input_kind::gamepad|unified::input_kind::controller|
    unified::input_kind::racingWheel|unified::input_kind::arcadeStick|unified::input_kind::flightStick;
// 1.8: kbm is unified::kbm::kindKeyboard or kindMouse for the aggregate
// keyboard/mouse devices (zero otherwise).
struct DeviceCaps {uint32_t system=0;uint32_t sensors=0;bool battery=false;std::shared_ptr<const JoystickProfile> joystick;uint32_t kbm=0;};
// 1.8: descriptions shared by the v1/v2 views of the keyboard and mouse.
inline gi1::GameInputKeyboardInfo keyboardInfoV1() noexcept {
    gi1::GameInputKeyboardInfo k{};
    k.kind=static_cast<decltype(k.kind)>(-1);   // GameInputUnknownKeyboard
    k.maxSimultaneousKeys=static_cast<uint32_t>(unified::kbm::maxKeys);
    return k;
}
inline gi1::GameInputMouseInfo mouseInfoV1() noexcept {
    gi1::GameInputMouseInfo m{};
    m.supportedButtons=static_cast<gi1::GameInputMouseButtons>(unified::kbm::supportedButtons);
    m.hasWheelX=true;m.hasWheelY=true;
    return m;
}
static const gi1::GameInputKeyboardInfo sharedKeyboardInfoV1=keyboardInfoV1();
static const gi1::GameInputMouseInfo sharedMouseInfoV1=mouseInfoV1();
// Element descriptions shared by the v1/v2 views of a joystick device.
struct ControllerInfoV1 {
    std::vector<gi1::GameInputControllerAxisInfo> axes;
    std::vector<gi1::GameInputControllerButtonInfo> buttons;
    std::vector<gi1::GameInputControllerSwitchInfo> switches;
    gi1::GameInputRacingWheelInfo wheel{};
    gi1::GameInputFlightStickInfo flight{};
    gi1::GameInputArcadeStickInfo arcade{};
    gi1::GameInputForceFeedbackMotorInfo motor{};
    explicit ControllerInfoV1(const JoystickProfile& p){
        static_assert(offsetof(gi1::GameInputForceFeedbackMotorInfo,isInertiaEffectSupported)-offsetof(gi1::GameInputForceFeedbackMotorInfo,isConstantEffectSupported)==10,"motor flags");
        if(p.ffbKinds)fillMotor(motor,p);
        const auto kinds=static_cast<gi1::GameInputKind>(p.kinds);
        for(unsigned i=0;i<p.layout.axes;++i)axes.push_back({kinds,static_cast<gi1::GameInputLabel>(-1)});
        for(unsigned i=0;i<p.layout.buttons;++i)buttons.push_back({kinds,static_cast<gi1::GameInputLabel>(-1)});
        for(unsigned i=0;i<p.layout.hats;++i)switches.push_back({kinds,static_cast<gi1::GameInputLabel>(-1),static_cast<gi1::GameInputSwitchKind>(2)});
        auto* labels=reinterpret_cast<int32_t*>(&wheel);
        for(unsigned i=0;i<8;++i)labels[i]=-1;            // menu..dpadRight: GameInputLabelUnknown
        wheel.hasClutch=p.layout.axes>3;wheel.hasHandbrake=false;wheel.hasPatternShifter=false;
        wheel.maxWheelAngle=900.0f;                         // not reported by SDL: common default
        flight.menuButtonLabel=flight.viewButtonLabel=flight.firePrimaryButtonLabel=flight.fireSecondaryButtonLabel=static_cast<gi1::GameInputLabel>(-1);
        flight.hatSwitchKind=static_cast<gi1::GameInputSwitchKind>(p.layout.hats?2:-1);
        auto* arcadeLabels=reinterpret_cast<int32_t*>(&arcade);
        for(unsigned i=0;i<sizeof(arcade)/sizeof(int32_t);++i)arcadeLabels[i]=-1;
    }
    template<class Info> void fill(Info& info,const JoystickProfile& p) const {
        info.supportedInput=static_cast<gi1::GameInputKind>(p.kinds);
        info.gamepadInfo=nullptr;
        info.controllerAxisCount=static_cast<uint32_t>(axes.size());info.controllerAxisInfo=axes.empty()?nullptr:axes.data();
        info.controllerButtonCount=static_cast<uint32_t>(buttons.size());info.controllerButtonInfo=buttons.empty()?nullptr:buttons.data();
        info.controllerSwitchCount=static_cast<uint32_t>(switches.size());info.controllerSwitchInfo=switches.empty()?nullptr:switches.data();
        if(p.kinds&unified::input_kind::racingWheel)info.racingWheelInfo=&wheel;
        if(p.kinds&unified::input_kind::flightStick)info.flightStickInfo=&flight;
        if(p.kinds&unified::input_kind::arcadeStick)info.arcadeStickInfo=&arcade;
        if(p.ffbKinds){info.forceFeedbackMotorCount=1;info.forceFeedbackMotorInfo=&motor;}
    }
};
static_assert(sizeof(gi1::GameInputRacingWheelInfo)>=8*sizeof(int32_t)&&sizeof(gi1::GameInputArcadeStickInfo)==14*sizeof(int32_t),"label layout");
class DispatcherV1 final : public View<::IGameInputDispatcher,gi1::IGameInputDispatcher> {
public:
    explicit DispatcherV1(::IGameInputDispatcher& owner):View(owner){}
    bool STDMETHODCALLTYPE Dispatch(uint64_t quotaInMicroseconds) noexcept override{return owner_.Dispatch(quotaInMicroseconds);}
    HRESULT STDMETHODCALLTYPE OpenWaitHandle(HANDLE* waitHandle) noexcept override{return owner_.OpenWaitHandle(waitHandle);}
};
class Dispatcher final : public Counted<::IGameInputDispatcher,Dispatcher> {
    const HANDLE idle_; // manual-reset, never signaled: no queued work, ever
    DispatcherV1 v1_;
public:
    explicit Dispatcher(HANDLE idle) noexcept:idle_(idle),v1_(*this){}
    ~Dispatcher(){CloseHandle(idle_);}
    Dispatcher(const Dispatcher&)=delete;Dispatcher& operator=(const Dispatcher&)=delete;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out) noexcept override{return query<::IGameInputDispatcher,gi1::IGameInputDispatcher>(this,&v1_,id,out);}
    bool STDMETHODCALLTYPE Dispatch(uint64_t) noexcept override{dispatcherStats.dispatched();return false;}
    HRESULT STDMETHODCALLTYPE OpenWaitHandle(HANDLE* waitHandle) noexcept override{
        if(!waitHandle)return E_POINTER;*waitHandle=nullptr;
        HANDLE copy=nullptr;
        // The caller owns and closes the duplicate; our event lives with the dispatcher.
        if(!DuplicateHandle(GetCurrentProcess(),idle_,GetCurrentProcess(),&copy,0,FALSE,DUPLICATE_SAME_ACCESS)){
            const DWORD error=GetLastError();dispatcherStats.waitHandle(false);
            return HRESULT_FROM_WIN32(error?error:ERROR_INVALID_HANDLE);
        }
        dispatcherStats.waitHandle(true);*waitHandle=copy;return S_OK;
    }
};
template<class T> HRESULT createDispatcher(T** out,unified::DispatcherApi api) noexcept {
    if(!out)return E_POINTER;*out=nullptr;
    const HANDLE idle=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    if(!idle){const DWORD error=GetLastError();dispatcherStats.createFailed();return HRESULT_FROM_WIN32(error?error:ERROR_OUTOFMEMORY);}
    auto* dispatcher=new(std::nothrow) Dispatcher(idle);
    if(!dispatcher){CloseHandle(idle);dispatcherStats.createFailed();return E_OUTOFMEMORY;}
    void* result=nullptr;
    const HRESULT hr=dispatcher->QueryInterface(__uuidof(T),&result);
    dispatcher->Release(); // the interface returned to the caller keeps it alive
    if(FAILED(hr)){dispatcherStats.createFailed();return hr;}
    *out=static_cast<T*>(result);
    const auto ordinal=dispatcherStats.created(api);
    if(ordinal<=8)trace("dispatcher created api=%s ordinal=%llu queued_work=0 callbacks=owner_thread",
        api==unified::DispatcherApi::v1?"v1":"v0",static_cast<unsigned long long>(ordinal));
    return S_OK;
}

struct Runtime;
class Device;
class DeviceV1 final : public View<::IGameInputDevice,gi1::IGameInputDevice> {
    gi1::GameInputDeviceInfo info_{};
    std::unique_ptr<const ControllerInfoV1> controller_;
public:
    DeviceV1(::IGameInputDevice& owner,const ControllerValue& c,const char* name,DeviceCaps caps);
    HRESULT STDMETHODCALLTYPE GetDeviceInfo(const gi1::GameInputDeviceInfo** info) noexcept override {
        if(!info)return E_POINTER;*info=&info_;return S_OK;
    }
    gi1::GameInputDeviceStatus STDMETHODCALLTYPE GetDeviceStatus() noexcept override {
        return owner_.GetDeviceStatus()&GameInputDeviceConnected?gi1::GameInputDeviceConnected:gi1::GameInputDeviceNoStatus;
    }
    HRESULT STDMETHODCALLTYPE CreateForceFeedbackEffect(uint32_t motor,const gi1::GameInputForceFeedbackParams* params,gi1::IGameInputForceFeedbackEffect** x) noexcept override;
    bool STDMETHODCALLTYPE IsForceFeedbackMotorPoweredOn(uint32_t motor) noexcept override{return owner_.IsForceFeedbackMotorPoweredOn(motor);}
    void STDMETHODCALLTYPE SetForceFeedbackMotorGain(uint32_t motor,float gain) noexcept override{owner_.SetForceFeedbackMotorGain(motor,gain);}
    void STDMETHODCALLTYPE SetRumbleState(const gi1::GameInputRumbleParams* p) noexcept override{
        if(!p){owner_.SetRumbleState(nullptr);return;}
        const ::GameInputRumbleParams v{p->lowFrequency,p->highFrequency,p->leftTrigger,p->rightTrigger};owner_.SetRumbleState(&v);
    }
};
// 1.4: API v2 view. Same gamepad and rumble behaviour as v1; v2 additions
// report absence: no advanced haptics, no DirectInput escape, no sensors.
class DeviceV2 final : public View<::IGameInputDevice,gi2::IGameInputDevice> {
    gi2::GameInputDeviceInfo info_{};
    std::unique_ptr<const ControllerInfoV1> controller_;
public:
    DeviceV2(::IGameInputDevice& owner,const ControllerValue& c,const char* name,DeviceCaps caps);
    HRESULT STDMETHODCALLTYPE GetDeviceInfo(const gi2::GameInputDeviceInfo** info) noexcept override {
        if(!info)return E_POINTER;*info=&info_;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetHapticInfo(gi2::GameInputHapticInfo*) noexcept override{gap(unified::ApiGap::device_haptic_motor);return gi2::hapticInfoNotFound;}
    gi1::GameInputDeviceStatus STDMETHODCALLTYPE GetDeviceStatus() noexcept override {
        return owner_.GetDeviceStatus()&GameInputDeviceConnected?gi1::GameInputDeviceConnected:gi1::GameInputDeviceNoStatus;
    }
    HRESULT STDMETHODCALLTYPE CreateForceFeedbackEffect(uint32_t motor,const gi1::GameInputForceFeedbackParams* params,gi2::IGameInputForceFeedbackEffect** x) noexcept override;
    bool STDMETHODCALLTYPE IsForceFeedbackMotorPoweredOn(uint32_t motor) noexcept override{return owner_.IsForceFeedbackMotorPoweredOn(motor);}
    void STDMETHODCALLTYPE SetForceFeedbackMotorGain(uint32_t motor,float gain) noexcept override{owner_.SetForceFeedbackMotorGain(motor,gain);}
    void STDMETHODCALLTYPE SetRumbleState(const gi1::GameInputRumbleParams* p) noexcept override{
        if(!p){owner_.SetRumbleState(nullptr);return;}
        const ::GameInputRumbleParams v{p->lowFrequency,p->highFrequency,p->leftTrigger,p->rightTrigger};owner_.SetRumbleState(&v);
    }
    HRESULT STDMETHODCALLTYPE DirectInputEscape(uint32_t,const void*,uint32_t,void*,uint32_t,uint32_t* size) noexcept override{
        gap(unified::ApiGap::device_raw_report);if(size)*size=0;return E_NOTIMPL;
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
DeviceV1::DeviceV1(::IGameInputDevice& owner,const ControllerValue& c,const char* name,DeviceCaps caps):View(owner) {
    info_.supportedSystemButtons=static_cast<gi1::GameInputSystemButtons>(caps.system);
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
    if(caps.joystick){
        controller_=std::make_unique<ControllerInfoV1>(*caps.joystick);
        controller_->fill(info_,*caps.joystick);
        info_.supportedRumbleMotors=gi1::GameInputRumbleNone;
    }
    if(caps.kbm){
        const bool keyboard=caps.kbm==unified::kbm::kindKeyboard;
        info_.supportedInput=static_cast<gi1::GameInputKind>(caps.kbm);
        info_.usage={1,static_cast<uint16_t>(keyboard?6:2)};
        info_.gamepadInfo=nullptr;info_.supportedRumbleMotors=gi1::GameInputRumbleNone;
        if(keyboard)info_.keyboardInfo=&sharedKeyboardInfoV1;else info_.mouseInfo=&sharedMouseInfoV1;
    }
}
static const gi1::GameInputGamepadInfo xboxLabels{
    gi1::GameInputLabelXboxStart,gi1::GameInputLabelXboxBack,gi1::GameInputLabelXboxA,gi1::GameInputLabelXboxB,
    gi1::GameInputLabelXboxX,gi1::GameInputLabelXboxY,gi1::GameInputLabelXboxDPadUp,gi1::GameInputLabelXboxDPadDown,
    gi1::GameInputLabelXboxDPadLeft,gi1::GameInputLabelXboxDPadRight,gi1::GameInputLabelXboxLeftShoulder,
    gi1::GameInputLabelXboxRightShoulder,gi1::GameInputLabelXboxLeftStickButton,gi1::GameInputLabelXboxRightStickButton};
DeviceV2::DeviceV2(::IGameInputDevice& owner,const ControllerValue& c,const char* name,DeviceCaps caps):View(owner) {
    static const gi2::GameInputSensorsInfo sensorKinds[4]{{0},{1},{2},{3}};
    info_.supportedSystemButtons=static_cast<gi1::GameInputSystemButtons>(caps.system);
    if(caps.sensors&3u){
        info_.supportedInput=static_cast<gi1::GameInputKind>(static_cast<uint32_t>(gi1::GameInputKindGamepad)|gi2::kindSensors);
        info_.sensorsInfo=&sensorKinds[caps.sensors&3u];
    }
    // Same identity as the v1 view; versions, container ID and PnP path stay
    // zero/null (no physical identity is fabricated).
    info_.vendorId=c.vendor;info_.productId=c.product;info_.revisionNumber=c.revision;
    info_.usage={1,5};info_.deviceId=idFor(c.connection);info_.deviceRootId=info_.deviceId;
    info_.deviceFamily=gi1::GameInputFamilyHid;
    if(!info_.sensorsInfo)info_.supportedInput=gi1::GameInputKindGamepad;
    info_.supportedRumbleMotors=static_cast<gi1::GameInputRumbleMotors>((c.mainRumble?3u:0u)|(c.triggerRumble?12u:0u));
    info_.displayName=name;
    info_.gamepadInfo=&xboxLabels;
    if(caps.joystick){
        controller_=std::make_unique<ControllerInfoV1>(*caps.joystick);
        controller_->fill(info_,*caps.joystick);
        info_.supportedRumbleMotors=gi1::GameInputRumbleNone;
    }
    if(caps.kbm){
        const bool keyboard=caps.kbm==unified::kbm::kindKeyboard;
        info_.supportedInput=static_cast<gi1::GameInputKind>(caps.kbm);
        info_.usage={1,static_cast<uint16_t>(keyboard?6:2)};
        info_.gamepadInfo=nullptr;info_.supportedRumbleMotors=gi1::GameInputRumbleNone;
        if(keyboard)info_.keyboardInfo=&sharedKeyboardInfoV1;else info_.mouseInfo=&sharedMouseInfoV1;
    }
}
class Device final : public Counted<::IGameInputDevice,Device> {
    Runtime& runtime_;
    const ControllerValue value_;
    const Lease lease_;
    GameInputDeviceInfo info_{};
    GameInputString name_{};
    std::atomic<bool> connected_{true};
    unified::Observation observation_;
    const DeviceCaps caps_;
    std::atomic<uint32_t> battery_{0}; // unified::packBattery, written by the owner
    // 1.5: joystick element descriptions (v0 layout); empty for gamepads.
    std::vector<GameInputControllerAxisInfo> axes_;
    std::vector<GameInputControllerButtonInfo> buttons_;
    std::vector<GameInputControllerSwitchInfo> switches_;
    GameInputRacingWheelInfo wheelInfo_{};
    GameInputFlightStickInfo flightInfo_{};
    GameInputArcadeStickInfo arcadeInfo_{};
    GameInputForceFeedbackMotorInfo motorInfo_{};
    GameInputKeyboardInfo keyboardInfo_{};   // 1.8
    GameInputMouseInfo mouseInfo_{};         // 1.8
    DeviceV1 v1_;
    DeviceV2 v2_;
public:
    Device(Runtime& r,const ControllerValue& c,Lease l,DeviceCaps caps):runtime_(r),value_(c),lease_(l),caps_(caps),v1_(*this,value_,value_.name.c_str(),caps),v2_(*this,value_,value_.name.c_str(),caps) {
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
        if(const auto& p=caps_.joystick){
            const auto kinds=static_cast<GameInputKind>(p->kinds);
            info_.supportedInput=kinds;info_.gamepadInfo=nullptr;info_.supportedRumbleMotors=GameInputRumbleNone;
            for(unsigned i=0;i<p->layout.axes;++i){
                GameInputControllerAxisInfo a{};a.mappedInputKinds=kinds;a.label=static_cast<GameInputLabel>(-1);
                a.isContinuous=true;a.resolution=65536;a.legacyDInputIndex=static_cast<uint16_t>(i);a.legacyHidIndex=static_cast<uint16_t>(i);
                axes_.push_back(a);
            }
            for(unsigned i=0;i<p->layout.buttons;++i){
                GameInputControllerButtonInfo b{};b.mappedInputKinds=kinds;b.label=static_cast<GameInputLabel>(-1);
                b.legacyDInputIndex=static_cast<uint16_t>(i);b.legacyHidIndex=static_cast<uint16_t>(i);buttons_.push_back(b);
            }
            for(unsigned i=0;i<p->layout.hats;++i){
                GameInputControllerSwitchInfo w{};w.mappedInputKinds=kinds;w.label=static_cast<GameInputLabel>(-1);
                for(auto& position:w.positionLabels)position=static_cast<GameInputLabel>(-1);
                w.kind=GameInput8WaySwitch;w.legacyDInputIndex=static_cast<uint16_t>(i);w.legacyHidIndex=static_cast<uint16_t>(i);switches_.push_back(w);
            }
            info_.controllerAxisCount=static_cast<uint32_t>(axes_.size());info_.controllerAxisInfo=axes_.empty()?nullptr:axes_.data();
            info_.controllerButtonCount=static_cast<uint32_t>(buttons_.size());info_.controllerButtonInfo=buttons_.empty()?nullptr:buttons_.data();
            info_.controllerSwitchCount=static_cast<uint32_t>(switches_.size());info_.controllerSwitchInfo=switches_.empty()?nullptr:switches_.data();
            static_assert(sizeof(GameInputRacingWheelInfo)==sizeof(gi1::GameInputRacingWheelInfo)&&sizeof(GameInputFlightStickInfo)==sizeof(gi1::GameInputFlightStickInfo)&&
                sizeof(GameInputArcadeStickInfo)==sizeof(gi1::GameInputArcadeStickInfo),"v0/v1 info layout");
            const ControllerInfoV1 shared(*p);
            std::memcpy(&wheelInfo_,&shared.wheel,sizeof(wheelInfo_));
            std::memcpy(&flightInfo_,&shared.flight,sizeof(flightInfo_));
            std::memcpy(&arcadeInfo_,&shared.arcade,sizeof(arcadeInfo_));
            if(p->kinds&unified::input_kind::racingWheel)info_.racingWheelInfo=&wheelInfo_;
            if(p->kinds&unified::input_kind::flightStick)info_.flightStickInfo=&flightInfo_;
            if(p->kinds&unified::input_kind::arcadeStick)info_.arcadeStickInfo=&arcadeInfo_;
            if(p->ffbKinds){
                static_assert(offsetof(GameInputForceFeedbackMotorInfo,isInertiaEffectSupported)-offsetof(GameInputForceFeedbackMotorInfo,isConstantEffectSupported)==10,"motor flags");
                fillMotor(motorInfo_,*p);motorInfo_.maxSimultaneousEffects=16;
                info_.forceFeedbackMotorCount=1;info_.forceFeedbackMotorInfo=&motorInfo_;
            }
        }
        if(caps_.kbm){
            // 1.8: aggregate keyboard or mouse; no physical identity (VID/PID 0).
            const bool keyboard=caps_.kbm==unified::kbm::kindKeyboard;
            info_.supportedInput=static_cast<GameInputKind>(caps_.kbm);
            info_.usage={1,static_cast<uint16_t>(keyboard?6:2)};
            info_.gamepadInfo=nullptr;info_.supportedRumbleMotors=GameInputRumbleNone;
            if(keyboard){
                keyboardInfo_.kind=GameInputUnknownKeyboard;
                keyboardInfo_.maxSimultaneousKeys=static_cast<uint32_t>(unified::kbm::maxKeys);
                info_.keyboardInfo=&keyboardInfo_;
            }else{
                mouseInfo_.supportedButtons=static_cast<GameInputMouseButtons>(unified::kbm::supportedButtons);
                mouseInfo_.hasWheelX=true;mouseInfo_.hasWheelY=true;
                info_.mouseInfo=&mouseInfo_;
            }
        }
    }
    bool hasMotor(uint32_t motor)const noexcept{return motor==0&&caps_.joystick&&caps_.joystick->ffbKinds;}
    Runtime& runtime()const noexcept{return runtime_;}
    // GameInputKind bits of every reading of this device.
    uint32_t kinds()const noexcept{return caps_.kbm?caps_.kbm:caps_.joystick?caps_.joystick->kinds:unified::input_kind::gamepad;}
    uint32_t kbm()const noexcept{return caps_.kbm;}
    const JoystickProfile* joystick()const noexcept{return caps_.joystick.get();}
    Lease lease()const noexcept{return lease_;}
    const DeviceCaps& caps()const noexcept{return caps_;}
    // True when the published value changed.
    bool setBattery(unified::BatteryInfo b)noexcept{return battery_.exchange(unified::packBattery(b))!=unified::packBattery(b);}
    void invalidateObservation()noexcept{observation_.invalidate();}
    void confirmObservation(uint64_t timestamp)noexcept{observation_.confirm(timestamp);}
    bool permitsTemporal(uint64_t timestamp)const noexcept{return observation_.permitsTemporal(timestamp);}
    unified::ObservationDiagnostic diagnoseObservation(uint64_t now)noexcept{return observation_.diagnose(now);}
    void disconnect()noexcept{invalidateObservation();connected_=false;}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out) noexcept override{return query<::IGameInputDevice,gi1::IGameInputDevice,gi2::IGameInputDevice>(this,&v1_,&v2_,id,out);}
    const GameInputDeviceInfo* STDMETHODCALLTYPE GetDeviceInfo() noexcept override{return &info_;}
    GameInputDeviceStatus STDMETHODCALLTYPE GetDeviceStatus() noexcept override{return connected_?GameInputDeviceConnected|GameInputDeviceInputEnabled:GameInputDeviceNoStatus;}
    void STDMETHODCALLTYPE GetBatteryState(GameInputBatteryState* s) noexcept override{
        // 1.5: XInput or SDL3 battery when the source reports one, else Unknown.
        if(!caps_.battery)gap(unified::ApiGap::device_battery_state);
        if(!s)return;
        const auto f=unified::batteryFields(unified::unpackBattery(battery_.load()));
        *s={};s->chargeRate=f.chargeRate;s->maxChargeRate=f.maxChargeRate;
        s->remainingCapacity=f.remainingCapacity;s->fullChargeCapacity=f.fullChargeCapacity;
        s->status=static_cast<GameInputBatteryStatus>(f.status);
    }
    // 1.5: SDL3 haptic force feedback on joysticks (see Effect below).
    HRESULT STDMETHODCALLTYPE CreateForceFeedbackEffect(uint32_t motor,const GameInputForceFeedbackParams* params,IGameInputForceFeedbackEffect** x) noexcept override;
    bool STDMETHODCALLTYPE IsForceFeedbackMotorPoweredOn(uint32_t motor) noexcept override{
        if(!hasMotor(motor)){gap(unified::ApiGap::device_force_feedback);return false;}
        return connected_.load();
    }
    void STDMETHODCALLTYPE SetForceFeedbackMotorGain(uint32_t motor,float gain) noexcept override;
    HRESULT STDMETHODCALLTYPE SetHapticMotorState(uint32_t,const GameInputHapticFeedbackParams*) noexcept override{gap(unified::ApiGap::device_haptic_motor);return E_NOTIMPL;}
    void STDMETHODCALLTYPE SetRumbleState(const GameInputRumbleParams* p) noexcept override;
    void STDMETHODCALLTYPE SetInputSynchronizationState(bool) noexcept override{gap(unified::ApiGap::device_input_synchronization);}
    void STDMETHODCALLTYPE SendInputSynchronizationHint() noexcept override{gap(unified::ApiGap::device_input_synchronization);}
    void STDMETHODCALLTYPE PowerOff() noexcept override{gap(unified::ApiGap::device_power_off);}
    HRESULT STDMETHODCALLTYPE CreateRawDeviceReport(uint32_t,GameInputRawDeviceReportKind,IGameInputRawDeviceReport** x) noexcept override{gap(unified::ApiGap::device_raw_report);return unsupported(x);}
    HRESULT STDMETHODCALLTYPE GetRawDeviceFeature(uint32_t,IGameInputRawDeviceReport** x) noexcept override{gap(unified::ApiGap::device_raw_report);return unsupported(x);}
    HRESULT STDMETHODCALLTYPE SetRawDeviceFeature(IGameInputRawDeviceReport*) noexcept override{gap(unified::ApiGap::device_raw_report);return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE SendRawDeviceOutput(IGameInputRawDeviceReport*) noexcept override{gap(unified::ApiGap::device_raw_report);return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE SendRawDeviceOutputWithResponse(IGameInputRawDeviceReport*,IGameInputRawDeviceReport** x) noexcept override{gap(unified::ApiGap::device_raw_report);return unsupported(x);}
    HRESULT STDMETHODCALLTYPE ExecuteRawDeviceIoControl(uint32_t,size_t,const void*,size_t,void*,size_t* size) noexcept override{gap(unified::ApiGap::device_raw_report);if(size)*size=0;return E_NOTIMPL;}
    bool STDMETHODCALLTYPE AcquireExclusiveRawDeviceAccess(uint64_t) noexcept override{gap(unified::ApiGap::device_exclusive_access);return false;}
    void STDMETHODCALLTYPE ReleaseExclusiveRawDeviceAccess() noexcept override{gap(unified::ApiGap::device_exclusive_access);}
};

// 1.8: v1/v2 mouse state from the v0 one. Relative positions only: no
// absolute pointer is reported (positions = GameInputMouseRelativePosition).
inline bool mouseV1(::IGameInputReading& owner,gi1::GameInputMouseState* x) noexcept {
    ::GameInputMouseState s{};
    if(!owner.GetMouseState(&s))return noState(x);
    if(!x)return false;
    *x={};
    x->buttons=static_cast<gi1::GameInputMouseButtons>(s.buttons);
    x->positions=static_cast<decltype(x->positions)>(2);
    x->positionX=s.positionX;x->positionY=s.positionY;
    x->wheelX=s.wheelX;x->wheelY=s.wheelY;
    return true;
}
class ReadingV1 final : public View<::IGameInputReading,gi1::IGameInputReading> {
public:
    explicit ReadingV1(::IGameInputReading& owner):View(owner){}
    gi1::GameInputKind STDMETHODCALLTYPE GetInputKind() noexcept override{return static_cast<gi1::GameInputKind>(owner_.GetInputKind());}
    uint64_t STDMETHODCALLTYPE GetTimestamp() noexcept override{return owner_.GetTimestamp();}
    void STDMETHODCALLTYPE GetDevice(gi1::IGameInputDevice** x) noexcept override{
        if(!x)return;*x=nullptr;Ref<::IGameInputDevice> old;owner_.GetDevice(&old.p);if(old.p)as(old.p,x);
    }
    // 1.5: controller elements and wheel/stick states come from the v0 object.
    uint32_t STDMETHODCALLTYPE GetControllerAxisCount() noexcept override{return owner_.GetControllerAxisCount();}
    uint32_t STDMETHODCALLTYPE GetControllerAxisState(uint32_t n,float* x) noexcept override{return owner_.GetControllerAxisState(n,x);}
    uint32_t STDMETHODCALLTYPE GetControllerButtonCount() noexcept override{return owner_.GetControllerButtonCount();}
    uint32_t STDMETHODCALLTYPE GetControllerButtonState(uint32_t n,bool* x) noexcept override{return owner_.GetControllerButtonState(n,x);}
    uint32_t STDMETHODCALLTYPE GetControllerSwitchCount() noexcept override{return owner_.GetControllerSwitchCount();}
    uint32_t STDMETHODCALLTYPE GetControllerSwitchState(uint32_t n,gi1::GameInputSwitchPosition* x) noexcept override{
        static_assert(sizeof(gi1::GameInputSwitchPosition)==sizeof(::GameInputSwitchPosition));
        return owner_.GetControllerSwitchState(n,reinterpret_cast<::GameInputSwitchPosition*>(x));
    }
    // 1.8: keyboard and mouse come from the v0 object.
    uint32_t STDMETHODCALLTYPE GetKeyCount() noexcept override{return owner_.GetKeyCount();}
    uint32_t STDMETHODCALLTYPE GetKeyState(uint32_t n,gi1::GameInputKeyState* x) noexcept override{
        static_assert(sizeof(gi1::GameInputKeyState)==sizeof(::GameInputKeyState),"key state layout");
        return owner_.GetKeyState(n,reinterpret_cast<::GameInputKeyState*>(x));
    }
    bool STDMETHODCALLTYPE GetMouseState(gi1::GameInputMouseState* x) noexcept override{return mouseV1(owner_,x);}
    bool STDMETHODCALLTYPE GetArcadeStickState(gi1::GameInputArcadeStickState* x) noexcept override{
        static_assert(sizeof(gi1::GameInputArcadeStickState)==sizeof(::GameInputArcadeStickState));
        return owner_.GetArcadeStickState(reinterpret_cast<::GameInputArcadeStickState*>(x));
    }
    bool STDMETHODCALLTYPE GetFlightStickState(gi1::GameInputFlightStickState* x) noexcept override{
        static_assert(sizeof(gi1::GameInputFlightStickState)==sizeof(::GameInputFlightStickState));
        return owner_.GetFlightStickState(reinterpret_cast<::GameInputFlightStickState*>(x));
    }
    bool STDMETHODCALLTYPE GetGamepadState(gi1::GameInputGamepadState* x) noexcept override{
        if(!x)return false;::GameInputGamepadState s{};
        if(!owner_.GetGamepadState(&s))return noState(x);
        *x={static_cast<gi1::GameInputGamepadButtons>(s.buttons),s.leftTrigger,s.rightTrigger,s.leftThumbstickX,s.leftThumbstickY,s.rightThumbstickX,s.rightThumbstickY};return true;
    }
    bool STDMETHODCALLTYPE GetRacingWheelState(gi1::GameInputRacingWheelState* x) noexcept override{
        static_assert(sizeof(gi1::GameInputRacingWheelState)==sizeof(::GameInputRacingWheelState));
        return owner_.GetRacingWheelState(reinterpret_cast<::GameInputRacingWheelState*>(x));
    }
    bool STDMETHODCALLTYPE GetUiNavigationState(gi1::GameInputUiNavigationState* x) noexcept override{gap(unified::ApiGap::reading_non_gamepad_state);return noState(x);}
};
class ReadingV2 final : public View<::IGameInputReading,gi2::IGameInputReading> {
    const unified::MotionSample& motion_;
public:
    ReadingV2(::IGameInputReading& owner,const unified::MotionSample& motion):View(owner),motion_(motion){}
    gi1::GameInputKind STDMETHODCALLTYPE GetInputKind() noexcept override{
        return static_cast<gi1::GameInputKind>(static_cast<uint32_t>(owner_.GetInputKind())|(motion_.kinds?gi2::kindSensors:0u));
    }
    uint64_t STDMETHODCALLTYPE GetTimestamp() noexcept override{return owner_.GetTimestamp();}
    void STDMETHODCALLTYPE GetDevice(gi2::IGameInputDevice** x) noexcept override{
        if(!x)return;*x=nullptr;Ref<::IGameInputDevice> old;owner_.GetDevice(&old.p);if(old.p)as(old.p,x);
    }
    // 1.5: controller elements and wheel/stick states come from the v0 object.
    uint32_t STDMETHODCALLTYPE GetControllerAxisCount() noexcept override{return owner_.GetControllerAxisCount();}
    uint32_t STDMETHODCALLTYPE GetControllerAxisState(uint32_t n,float* x) noexcept override{return owner_.GetControllerAxisState(n,x);}
    uint32_t STDMETHODCALLTYPE GetControllerButtonCount() noexcept override{return owner_.GetControllerButtonCount();}
    uint32_t STDMETHODCALLTYPE GetControllerButtonState(uint32_t n,bool* x) noexcept override{return owner_.GetControllerButtonState(n,x);}
    uint32_t STDMETHODCALLTYPE GetControllerSwitchCount() noexcept override{return owner_.GetControllerSwitchCount();}
    uint32_t STDMETHODCALLTYPE GetControllerSwitchState(uint32_t n,gi1::GameInputSwitchPosition* x) noexcept override{
        static_assert(sizeof(gi1::GameInputSwitchPosition)==sizeof(::GameInputSwitchPosition));
        return owner_.GetControllerSwitchState(n,reinterpret_cast<::GameInputSwitchPosition*>(x));
    }
    // 1.8: keyboard and mouse come from the v0 object.
    uint32_t STDMETHODCALLTYPE GetKeyCount() noexcept override{return owner_.GetKeyCount();}
    uint32_t STDMETHODCALLTYPE GetKeyState(uint32_t n,gi1::GameInputKeyState* x) noexcept override{
        static_assert(sizeof(gi1::GameInputKeyState)==sizeof(::GameInputKeyState),"key state layout");
        return owner_.GetKeyState(n,reinterpret_cast<::GameInputKeyState*>(x));
    }
    bool STDMETHODCALLTYPE GetMouseState(gi1::GameInputMouseState* x) noexcept override{return mouseV1(owner_,x);}
    // No sensor is read; the opaque output is left untouched, as for "no data".
    bool STDMETHODCALLTYPE GetSensorsState(gi2::GameInputSensorsState* x) noexcept override;
    bool STDMETHODCALLTYPE GetArcadeStickState(gi1::GameInputArcadeStickState* x) noexcept override{
        static_assert(sizeof(gi1::GameInputArcadeStickState)==sizeof(::GameInputArcadeStickState));
        return owner_.GetArcadeStickState(reinterpret_cast<::GameInputArcadeStickState*>(x));
    }
    bool STDMETHODCALLTYPE GetFlightStickState(gi1::GameInputFlightStickState* x) noexcept override{
        static_assert(sizeof(gi1::GameInputFlightStickState)==sizeof(::GameInputFlightStickState));
        return owner_.GetFlightStickState(reinterpret_cast<::GameInputFlightStickState*>(x));
    }
    bool STDMETHODCALLTYPE GetGamepadState(gi1::GameInputGamepadState* x) noexcept override{
        if(!x)return false;::GameInputGamepadState s{};
        if(!owner_.GetGamepadState(&s))return noState(x);
        *x={static_cast<gi1::GameInputGamepadButtons>(s.buttons),s.leftTrigger,s.rightTrigger,s.leftThumbstickX,s.leftThumbstickY,s.rightThumbstickX,s.rightThumbstickY};return true;
    }
    bool STDMETHODCALLTYPE GetRacingWheelState(gi1::GameInputRacingWheelState* x) noexcept override{
        static_assert(sizeof(gi1::GameInputRacingWheelState)==sizeof(::GameInputRacingWheelState));
        return owner_.GetRacingWheelState(reinterpret_cast<::GameInputRacingWheelState*>(x));
    }
    bool STDMETHODCALLTYPE GetUiNavigationState(gi1::GameInputUiNavigationState* x) noexcept override{gap(unified::ApiGap::reading_non_gamepad_state);return noState(x);}
};
class Reading final : public Counted<::IGameInputReading,Reading> {
    // value_ is the published, immutable snapshot (runtime order/sequence;
    // neutral state while focus-suppressed). source_ is the backend sample it
    // presents, used for change detection and to restore focus. Identical
    // except order/sequence numbering when no focus policy suppresses input.
    // motion_ (1.5) is sampled with the reading once sensors were requested.
    // joy_/joySource_ (1.5) hold the raw SDL joystick state of a joystick device.
    // km_/kmSource_ (1.8) hold the keyboard or mouse state of such a device.
    Device& device_;const Snapshot value_;const Snapshot source_;const unified::MotionSample motion_;
    const unified::JoystickState joy_,joySource_;const unified::kbm::State km_,kmSource_;ReadingV1 v1_;ReadingV2 v2_;
    const JoystickProfile* joystick() const noexcept{return device_.joystick();}
    bool has(uint32_t kind) const noexcept{return (device_.kbm()&kind)!=0;}
public:
    Reading(Device& d,Snapshot published,Snapshot source,unified::MotionSample motion={},unified::JoystickState joy={},unified::JoystickState joySource={},
        const unified::kbm::State& km={},const unified::kbm::State& kmSource={})
        :device_(d),value_(published),source_(source),motion_(motion),joy_(joy),joySource_(joySource),km_(km),kmSource_(kmSource),v1_(*this),v2_(*this,motion_){device_.AddRef();}
    const unified::kbm::State& km() const noexcept{return km_;}
    const unified::kbm::State& kmSource() const noexcept{return kmSource_;}
    const unified::MotionSample& motion() const noexcept{return motion_;}
    const unified::JoystickState& joy() const noexcept{return joy_;}
    const unified::JoystickState& joySource() const noexcept{return joySource_;}
    uint32_t kinds() const noexcept{return device_.kinds();}
    ~Reading(){device_.Release();}
    const Snapshot& snapshot() const noexcept{return value_;}
    const Snapshot& source() const noexcept{return source_;}
    // Identity only, no AddRef: valid while this reading is owned (it holds device_).
    const IGameInputDevice* deviceRaw() const noexcept{return &device_;}
    bool permitsTemporal(uint64_t timestamp)const noexcept{return device_.permitsTemporal(timestamp);}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out) noexcept override{return query<::IGameInputReading,gi1::IGameInputReading,gi2::IGameInputReading>(this,&v1_,&v2_,id,out);}
    GameInputKind STDMETHODCALLTYPE GetInputKind() noexcept override{return static_cast<GameInputKind>(kinds());}
    uint64_t STDMETHODCALLTYPE GetSequenceNumber(GameInputKind kind) noexcept override{return static_cast<uint32_t>(kind)&kinds()?value_.sequence:0;}
    uint64_t STDMETHODCALLTYPE GetTimestamp() noexcept override{return value_.timestamp;}
    void STDMETHODCALLTYPE GetDevice(IGameInputDevice** x) noexcept override{if(x){device_.AddRef();*x=&device_;}}
    bool STDMETHODCALLTYPE GetRawReport(IGameInputRawDeviceReport** x) noexcept override{gap(unified::ApiGap::reading_raw_report);if(x)*x=nullptr;return false;}
    // 1.5: joystick elements (axes 0..1, buttons, 8-way switches); gamepads
    // expose none, as before.
    uint32_t STDMETHODCALLTYPE GetControllerAxisCount() noexcept override{
        if(const auto* j=joystick())return j->layout.axes;
        gap(unified::ApiGap::reading_non_gamepad_state);return 0;
    }
    uint32_t STDMETHODCALLTYPE GetControllerAxisState(uint32_t n,float* x) noexcept override{
        const auto* j=joystick();
        if(!j){gap(unified::ApiGap::reading_non_gamepad_state);return 0;}
        if(!x)return 0;
        const uint32_t count=n<j->layout.axes?n:j->layout.axes;
        for(uint32_t i=0;i<count;++i)x[i]=unified::controllerAxis(joy_.axes[i]);
        return count;
    }
    uint32_t STDMETHODCALLTYPE GetControllerButtonCount() noexcept override{
        if(const auto* j=joystick())return j->layout.buttons;
        gap(unified::ApiGap::reading_non_gamepad_state);return 0;
    }
    uint32_t STDMETHODCALLTYPE GetControllerButtonState(uint32_t n,bool* x) noexcept override{
        const auto* j=joystick();
        if(!j){gap(unified::ApiGap::reading_non_gamepad_state);return 0;}
        if(!x)return 0;
        const uint32_t count=n<j->layout.buttons?n:j->layout.buttons;
        for(uint32_t i=0;i<count;++i)x[i]=(joy_.buttons>>i)&1u;
        return count;
    }
    uint32_t STDMETHODCALLTYPE GetControllerSwitchCount() noexcept override{
        if(const auto* j=joystick())return j->layout.hats;
        gap(unified::ApiGap::reading_non_gamepad_state);return 0;
    }
    uint32_t STDMETHODCALLTYPE GetControllerSwitchState(uint32_t n,GameInputSwitchPosition* x) noexcept override{
        const auto* j=joystick();
        if(!j){gap(unified::ApiGap::reading_non_gamepad_state);return 0;}
        if(!x)return 0;
        const uint32_t count=n<j->layout.hats?n:j->layout.hats;
        for(uint32_t i=0;i<count;++i)x[i]=static_cast<GameInputSwitchPosition>(unified::switchPosition(joy_.hats[i]));
        return count;
    }
    // 1.8: keys held (press order, at most kbm::maxKeys) and mouse counters.
    uint32_t STDMETHODCALLTYPE GetKeyCount() noexcept override{
        if(!has(unified::kbm::kindKeyboard)){gap(unified::ApiGap::reading_non_gamepad_state);return 0;}
        return km_.keyCount;
    }
    uint32_t STDMETHODCALLTYPE GetKeyState(uint32_t n,GameInputKeyState* x) noexcept override{
        if(!has(unified::kbm::kindKeyboard)){gap(unified::ApiGap::reading_non_gamepad_state);return 0;}
        if(!x)return 0;
        const uint32_t count=n<km_.keyCount?n:km_.keyCount;
        for(uint32_t i=0;i<count;++i){
            const auto& k=km_.keys[i];
            x[i]={};x[i].scanCode=k.scanCode;x[i].codePoint=k.codePoint;x[i].virtualKey=k.virtualKey;x[i].isDeadKey=k.deadKey;
        }
        return count;
    }
    bool STDMETHODCALLTYPE GetMouseState(GameInputMouseState* x) noexcept override{
        if(!has(unified::kbm::kindMouse)){gap(unified::ApiGap::reading_non_gamepad_state);return noState(x);}
        if(!x)return false;
        *x={};x->buttons=static_cast<GameInputMouseButtons>(km_.buttons);
        x->positionX=km_.x;x->positionY=km_.y;x->wheelX=km_.wheelX;x->wheelY=km_.wheelY;
        return true;
    }
    uint32_t STDMETHODCALLTYPE GetTouchCount() noexcept override{gap(unified::ApiGap::reading_non_gamepad_state);return 0;}
    uint32_t STDMETHODCALLTYPE GetTouchState(uint32_t,GameInputTouchState*) noexcept override{gap(unified::ApiGap::reading_non_gamepad_state);return 0;}
    bool STDMETHODCALLTYPE GetMotionState(GameInputMotionState* x) noexcept override{gap(unified::ApiGap::reading_non_gamepad_state);return noState(x);}
    bool STDMETHODCALLTYPE GetArcadeStickState(GameInputArcadeStickState* x) noexcept override{
        const auto* j=joystick();
        if(!j||!(j->kinds&unified::input_kind::arcadeStick)){gap(unified::ApiGap::reading_non_gamepad_state);return noState(x);}
        if(!x)return false;
        *x={};x->buttons=static_cast<GameInputArcadeStickButtons>(unified::arcadeStick(j->layout,joy_));return true;
    }
    bool STDMETHODCALLTYPE GetFlightStickState(GameInputFlightStickState* x) noexcept override{
        const auto* j=joystick();
        if(!j||!(j->kinds&unified::input_kind::flightStick)){gap(unified::ApiGap::reading_non_gamepad_state);return noState(x);}
        if(!x)return false;
        const auto f=unified::flightStick(j->layout,joy_);
        *x={};x->buttons=static_cast<GameInputFlightStickButtons>(f.buttons);x->hatSwitch=static_cast<GameInputSwitchPosition>(f.hat);
        x->roll=f.roll;x->pitch=f.pitch;x->yaw=f.yaw;x->throttle=f.throttle;return true;
    }
    bool STDMETHODCALLTYPE GetGamepadState(GameInputGamepadState* x) noexcept override{
        if(joystick()||device_.kbm())return noState(x);
        if(!x)return false;const auto& s=value_.state;
        *x={static_cast<GameInputGamepadButtons>(s.buttons),s.leftTrigger,s.rightTrigger,s.leftThumbstickX,s.leftThumbstickY,s.rightThumbstickX,s.rightThumbstickY};return true;
    }
    bool STDMETHODCALLTYPE GetRacingWheelState(GameInputRacingWheelState* x) noexcept override{
        const auto* j=joystick();
        if(!j||!(j->kinds&unified::input_kind::racingWheel)){gap(unified::ApiGap::reading_non_gamepad_state);return noState(x);}
        if(!x)return false;
        const auto w=unified::racingWheel(j->layout,joy_,j->wheel);
        *x={};x->buttons=static_cast<GameInputRacingWheelButtons>(w.buttons);x->patternShifterGear=w.gear;
        x->wheel=w.wheel;x->throttle=w.throttle;x->brake=w.brake;x->clutch=w.clutch;x->handbrake=w.handbrake;return true;
    }
    bool STDMETHODCALLTYPE GetUiNavigationState(GameInputUiNavigationState* x) noexcept override{gap(unified::ApiGap::reading_non_gamepad_state);return noState(x);}
};

bool STDMETHODCALLTYPE ReadingV2::GetSensorsState(gi2::GameInputSensorsState* x) noexcept {
    requestSensors("reading");
    if(!x)return false;
    *x={};
    if(!motion_.kinds){gap(unified::ApiGap::reading_non_gamepad_state);return false;}
    x->accelerationInGX=motion_.accel[0];x->accelerationInGY=motion_.accel[1];x->accelerationInGZ=motion_.accel[2];
    x->angularVelocityInRadPerSecX=motion_.gyro[0];x->angularVelocityInRadPerSecY=motion_.gyro[1];x->angularVelocityInRadPerSecZ=motion_.gyro[2];
    return true; // no compass or fused orientation: heading/orientation stay zero, accuracy unknown
}
template<class T> std::shared_ptr<T> adopt(T* p) {
    return std::shared_ptr<T>(p,[](T* value){value->Release();});
}
constexpr auto connectedStatus=static_cast<GameInputDeviceStatus>(static_cast<unsigned>(GameInputDeviceConnected)|static_cast<unsigned>(GameInputDeviceInputEnabled));
struct Event {
    std::shared_ptr<Device> device;
    std::shared_ptr<Reading> reading; // null for topology events
    uint64_t timestamp{};
    GameInputDeviceStatus current{},previous{};
    // 1.5: Guide/Share edge (GameInputSystemButtons); never set with a reading.
    bool systemEvent=false;
    uint32_t system=0,systemPrevious=0;
};
using Callbacks=unified::CallbackRegistry<Event>;
// Versioned callback views (1.4): v1 and v2 share every type except the
// reading/device interfaces passed to the game.
struct ModernV1 {using Reading=gi1::IGameInputReading;using Device=gi1::IGameInputDevice;
    using ReadingCallback=gi1::GameInputReadingCallback;using DeviceCallback=gi1::GameInputDeviceCallback;
    using SystemCallback=gi1::GameInputSystemButtonCallback;};
struct ModernV2 {using Reading=gi2::IGameInputReading;using Device=gi2::IGameInputDevice;
    using ReadingCallback=gi2::GameInputReadingCallback;using DeviceCallback=gi2::GameInputDeviceCallback;
    using SystemCallback=gi2::GameInputSystemButtonCallback;};
using Worker=OwnerLoop<128>;
// 1.5: SDL3 joysticks that SDL does not map as gamepads (wheels, arcade and
// flight sticks, other controllers). Owner thread only, SDL3/Hybrid modes;
// must be destroyed before SDL is shut down. Logical IDs/epochs live in their
// own ranges so they never collide with gamepad generations.
class JoystickProvider {
    struct Entry {
        SDL_Joystick* handle=nullptr;
        SDL_Haptic* haptic=nullptr; // 1.5: force feedback, closed before the joystick
        std::optional<int> deferredGain;
        std::shared_ptr<const JoystickProfile> profile;
        ControllerValue value;
        unified::JoystickState state;
        Snapshot snapshot;
        bool sampled=false;
    };
    std::map<SDL_JoystickID,Entry> entries_;
    unified::ffb::Lifecycle effects_;
    std::array<unsigned,static_cast<std::size_t>(unified::ffb::Notice::count)> effectNotices_{};
    // Logs are bounded even if a game repeatedly issues requests while a
    // device is refusing stops. The retry barrier itself is not time-limited.
    void reportEffect(unified::ffb::Notice notice,unified::ffb::EffectKey key) noexcept {
        const auto i=static_cast<std::size_t>(notice);
        if(i>=effectNotices_.size()||effectNotices_[i]>=16)return;
        ++effectNotices_[i];
        const char* names[]={"stop_failed","stop_recovered","stop_exhausted","start_denied","run_failed","update_failed"};
        trace("ffb lifecycle event=%s epoch=%llu sdl_id=%d",names[i],static_cast<unsigned long long>(key.epoch),key.id);
    }
    bool nativeStop(unified::ffb::EffectKey key) {
        auto* entry=byEpoch(key.epoch);
        return entry&&entry->haptic&&SDL_StopHapticEffect(entry->haptic,key.id);
    }
    void nativeDestroy(unified::ffb::EffectKey key) {
        auto* entry=byEpoch(key.epoch);
        if(entry&&entry->haptic)SDL_DestroyHapticEffect(entry->haptic,key.id);
    }
    auto stopTransport(){return [this](unified::ffb::EffectKey key){return nativeStop(key);};}
    auto destroyTransport(){return [this](unified::ffb::EffectKey key){nativeDestroy(key);};}
    auto noticeTransport(){return [this](unified::ffb::Notice notice,unified::ffb::EffectKey key){reportEffect(notice,key);};}

    uint32_t nextId_=0;uint64_t nextEpoch_=0,order_=0;
    const unified::WheelOptions wheel_;
    static void close(Entry& e) noexcept {
        if(e.haptic){SDL_CloseHaptic(e.haptic);e.haptic=nullptr;} // also destroys its effects
        if(e.handle){SDL_CloseJoystick(e.handle);e.handle=nullptr;}
    }
    // SDL_GetHapticFeatures bits -> unified::ffb::bit(Kind) mask.
    static uint32_t ffbKinds(uint32_t features) noexcept {
        using unified::ffb::Kind;using unified::ffb::bit;
        uint32_t k=0;
        if(features&SDL_HAPTIC_CONSTANT)k|=bit(Kind::constant);
        if(features&SDL_HAPTIC_RAMP)k|=bit(Kind::ramp);
        if(features&SDL_HAPTIC_SINE)k|=bit(Kind::sine);
        if(features&SDL_HAPTIC_SQUARE)k|=bit(Kind::square);
        if(features&SDL_HAPTIC_TRIANGLE)k|=bit(Kind::triangle);
        if(features&SDL_HAPTIC_SAWTOOTHUP)k|=bit(Kind::sawtoothUp);
        if(features&SDL_HAPTIC_SAWTOOTHDOWN)k|=bit(Kind::sawtoothDown);
        if(features&SDL_HAPTIC_SPRING)k|=bit(Kind::spring);
        if(features&SDL_HAPTIC_FRICTION)k|=bit(Kind::friction);
        if(features&SDL_HAPTIC_DAMPER)k|=bit(Kind::damper);
        if(features&SDL_HAPTIC_INERTIA)k|=bit(Kind::inertia);
        return k;
    }
    static SDL_HapticEffect toSdl(const unified::ffb::Spec& s,uint32_t axes) noexcept {
        using unified::ffb::Kind;
        SDL_HapticEffect e;std::memset(&e,0,sizeof(e));
        SDL_HapticDirection dir;std::memset(&dir,0,sizeof(dir));
        // A single wheel motor: steering axis; otherwise the first cartesian axis.
        if(axes==unified::ffb::axisLinearX)dir.type=static_cast<decltype(dir.type)>(SDL_HAPTIC_STEERING_AXIS);
        else{dir.type=static_cast<decltype(dir.type)>(SDL_HAPTIC_CARTESIAN);dir.dir[0]=1;}
        const Uint32 length=s.infinite?SDL_HAPTIC_INFINITY:s.lengthMs;
        const auto envelope=[&](auto& x){x.direction=dir;x.length=length;x.attack_length=s.attackMs;x.attack_level=s.attackLevel;x.fade_length=s.fadeMs;x.fade_level=s.fadeLevel;};
        switch(s.kind){
        case Kind::constant:e.type=static_cast<decltype(e.type)>(SDL_HAPTIC_CONSTANT);envelope(e.constant);e.constant.level=s.level;break;
        case Kind::ramp:e.type=static_cast<decltype(e.type)>(SDL_HAPTIC_RAMP);envelope(e.ramp);e.ramp.start=s.startLevel;e.ramp.end=s.endLevel;break;
        case Kind::spring:case Kind::friction:case Kind::damper:case Kind::inertia:{
            const auto type=s.kind==Kind::spring?SDL_HAPTIC_SPRING:s.kind==Kind::friction?SDL_HAPTIC_FRICTION:s.kind==Kind::damper?SDL_HAPTIC_DAMPER:SDL_HAPTIC_INERTIA;
            e.type=static_cast<decltype(e.type)>(type);
            auto& c=e.condition;c.direction=dir;c.length=SDL_HAPTIC_INFINITY;
            c.right_sat[0]=s.rightSat;c.left_sat[0]=s.leftSat;c.right_coeff[0]=s.rightCoeff;c.left_coeff[0]=s.leftCoeff;
            c.deadband[0]=s.deadband;c.center[0]=s.center;
            break;}
        default:{
            const auto type=s.kind==Kind::sine?SDL_HAPTIC_SINE:s.kind==Kind::square?SDL_HAPTIC_SQUARE:s.kind==Kind::triangle?SDL_HAPTIC_TRIANGLE:
                s.kind==Kind::sawtoothUp?SDL_HAPTIC_SAWTOOTHUP:SDL_HAPTIC_SAWTOOTHDOWN;
            e.type=static_cast<decltype(e.type)>(type);
            envelope(e.periodic);e.periodic.period=s.periodMs;e.periodic.magnitude=s.magnitude;e.periodic.offset=s.offset;e.periodic.phase=s.phase;
            break;}
        }
        return e;
    }
    Entry* byEpoch(uint64_t epoch) noexcept {
        for(auto& item:entries_)if(item.second.value.connection.epoch==epoch)return &item.second;
        return nullptr;
    }
    auto updateTransport(){return [this](unified::ffb::EffectKey key,const unified::ffb::Spec& spec){
        auto* entry=byEpoch(key.epoch);
        if(!entry||!entry->haptic||!SDL_JoystickConnected(entry->handle))return false;
        auto native=toSdl(spec,entry->profile->ffbAxes);
        return SDL_UpdateHapticEffect(entry->haptic,key.id,&native);
    };}
    auto runTransport(){return [this](unified::ffb::EffectKey key,uint32_t iterations){
        auto* entry=byEpoch(key.epoch);
        if(!entry||!entry->haptic||!SDL_JoystickConnected(entry->handle))return false;
        if(entry->deferredGain){
            if(!SDL_SetHapticGain(entry->haptic,*entry->deferredGain))return false;
            entry->deferredGain.reset();
        }
        return SDL_RunHapticEffect(entry->haptic,key.id,iterations);
    };}

public:
    static constexpr uint32_t idBit=0x40000000u;
    static constexpr uint64_t epochBase=1ull<<48;
    static constexpr std::size_t capacity=8;
    explicit JoystickProvider(unified::WheelOptions wheel):wheel_(wheel){}
    JoystickProvider(const JoystickProvider&)=delete;JoystickProvider& operator=(const JoystickProvider&)=delete;
    ~JoystickProvider(){
        gi_sdl::JoystickLock lock;
        for(auto& item:entries_){
            if(item.second.haptic&&!SDL_StopHapticEffects(item.second.haptic))
                trace("ffb shutdown stop unconfirmed epoch=%llu",static_cast<unsigned long long>(item.second.value.connection.epoch));
            close(item.second);
        }
        effects_.retireAll();
    }
    struct Frame {std::vector<ControllerValue> controllers;std::map<uint64_t,std::shared_ptr<const JoystickProfile>> profiles;};
    Frame poll(uint64_t now,bool suppressed) {
        gi_sdl::JoystickLock lock;
        int count=0;
        std::unique_ptr<SDL_JoystickID,gi_sdl::SDLFree> ids(SDL_GetJoysticks(&count));
        if(ids&&count>=0){
            for(auto it=entries_.begin();it!=entries_.end();){
                const bool present=std::find(ids.get(),ids.get()+count,it->first)!=ids.get()+count;
                if(!present||!SDL_JoystickConnected(it->second.handle)){
                    const auto gone=it->second.value.connection.epoch;
                    trace("joystick disconnect epoch=%llu",static_cast<unsigned long long>(gone));
                    close(it->second);
                    effects_.retire(gone);it=entries_.erase(it);
                }else ++it;
            }
            for(int i=0;i<count;++i){
                const auto id=ids.get()[i];
                if(!id||entries_.count(id)||SDL_IsGamepad(id)||entries_.size()>=capacity)continue;
                SDL_Joystick* handle=SDL_OpenJoystick(id);
                if(!handle)continue;
                auto profile=std::make_shared<JoystickProfile>();
                profile->layout=unified::boundedLayout(unified::familyFromSdlType(static_cast<int>(SDL_GetJoystickType(handle))),
                    SDL_GetNumJoystickAxes(handle),SDL_GetNumJoystickButtons(handle),SDL_GetNumJoystickHats(handle));
                profile->kinds=unified::joystickKinds(profile->layout);
                profile->wheel=wheel_;
                if(!profile->kinds){SDL_CloseJoystick(handle);continue;}
                Entry e;e.handle=handle;
                if(SDL_IsJoystickHaptic(handle))if(auto* h=SDL_OpenHapticFromJoystick(handle)){
                    const auto features=SDL_GetHapticFeatures(h);
                    profile->ffbKinds=ffbKinds(features);
                    profile->ffbAxes=SDL_GetNumHapticAxes(h)>=2?(unified::ffb::axisLinearX|unified::ffb::axisLinearY):unified::ffb::axisLinearX;
                    profile->ffbGain=(features&SDL_HAPTIC_GAIN)!=0;
                    if(profile->ffbKinds)e.haptic=h;else{SDL_CloseHaptic(h);profile->ffbAxes=0;}
                }
                e.profile=profile;
                e.value={{++nextId_|idBit,epochBase+(++nextEpoch_)},safeText(SDL_GetJoystickName(handle)),
                    SDL_GetJoystickVendor(handle),SDL_GetJoystickProduct(handle),SDL_GetJoystickProductVersion(handle),false,false};
                trace("joystick connect id=%u epoch=%llu family=%s VID=%04x PID=%04x axes=%u buttons=%u hats=%u kinds=0x%x ffb=0x%x",
                    static_cast<unsigned>(e.value.connection.id),static_cast<unsigned long long>(e.value.connection.epoch),
                    unified::familyName(profile->layout.family),static_cast<unsigned>(e.value.vendor),static_cast<unsigned>(e.value.product),
                    static_cast<unsigned>(profile->layout.axes),static_cast<unsigned>(profile->layout.buttons),
                    static_cast<unsigned>(profile->layout.hats),static_cast<unsigned>(profile->kinds),static_cast<unsigned>(profile->ffbKinds));
                entries_.emplace(id,std::move(e));
            }
        }
        // Current inventory and focus are applied before any autonomous start.
        effects_.focus(suppressed,micros(),stopTransport(),destroyTransport(),noticeTransport());
        effects_.tick(micros(),ids&&count>=0,runTransport(),updateTransport(),stopTransport(),destroyTransport(),noticeTransport());
        Frame f;
        for(auto& item:entries_){
            auto& e=item.second;
            const auto& l=e.profile->layout;
            unified::JoystickState st{};
            for(unsigned a=0;a<l.axes;++a)st.axes[a]=SDL_GetJoystickAxis(e.handle,static_cast<int>(a));
            for(unsigned b=0;b<l.buttons;++b)if(SDL_GetJoystickButton(e.handle,static_cast<int>(b)))st.buttons|=1ull<<b;
            for(unsigned h=0;h<l.hats;++h)st.hats[h]=SDL_GetJoystickHat(e.handle,static_cast<int>(h));
            if(!e.sampled||st!=e.state){
                e.state=st;
                const auto timestamp=e.sampled?std::max(now,e.snapshot.timestamp):now;
                e.snapshot=Snapshot{e.value.connection.id,e.value.connection.epoch,e.snapshot.sequence+1,++order_,timestamp,State{}};
                e.sampled=true;
            }
            f.controllers.push_back(e.value);
            f.profiles.emplace(e.value.connection.epoch,e.profile);
        }
        return f;
    }
    std::optional<std::pair<Snapshot,unified::JoystickState>> latest(uint64_t epoch) const {
        for(const auto& item:entries_)if(item.second.value.connection.epoch==epoch&&item.second.sampled)
            return std::make_pair(item.second.snapshot,item.second.state);
        return std::nullopt;
    }
    std::size_t size() const noexcept{return entries_.size();}
    // 1.5 force feedback, owner thread. An effect belongs to one generation:
    // after a disconnect SDL_CloseHaptic has destroyed it and calls fail.
    int createEffect(uint64_t epoch,const unified::ffb::Spec& spec,uint32_t axes,
        std::shared_ptr<unified::ffb::EffectStatus>& published) {
        gi_sdl::JoystickLock lock;
        auto* entry=byEpoch(epoch);
        if(!entry||!entry->haptic||!SDL_JoystickConnected(entry->handle)||!effects_.canCreate())return -1;
        auto effect=toSdl(spec,axes);
        const int id=SDL_CreateHapticEffect(entry->haptic,&effect);
        if(id<0)return -1;
        try{published=effects_.add({epoch,id},spec);}
        catch(...){SDL_DestroyHapticEffect(entry->haptic,id);throw;}
        if(!published){SDL_DestroyHapticEffect(entry->haptic,id);return -1;}
        return id;
    }
    bool updateEffect(uint64_t epoch,int id,const unified::ffb::Spec& spec,uint32_t axes) {
        gi_sdl::JoystickLock lock;
        auto* entry=byEpoch(epoch);
        if(!entry||!entry->haptic||!SDL_JoystickConnected(entry->handle)||entry->profile->ffbAxes!=axes)return false;
        return effects_.configure({epoch,id},spec,updateTransport(),noticeTransport());
    }
    bool runEffect(uint64_t epoch,int id) {
        gi_sdl::JoystickLock lock;
        return effects_.start({epoch,id},micros(),runTransport(),updateTransport(),
            stopTransport(),destroyTransport(),noticeTransport());
    }
    bool stopEffect(uint64_t epoch,int id,unified::ffb::State wanted) {
        gi_sdl::JoystickLock lock;
        return effects_.stop({epoch,id},wanted,micros(),stopTransport(),destroyTransport(),noticeTransport());
    }
    void destroyEffect(uint64_t epoch,int id) {
        gi_sdl::JoystickLock lock;
        effects_.release({epoch,id},micros(),stopTransport(),destroyTransport(),noticeTransport());
    }
    bool setGain(uint64_t epoch,float gain) {
        gi_sdl::JoystickLock lock;
        auto* entry=byEpoch(epoch);
        if(!entry||!entry->haptic||!SDL_JoystickConnected(entry->handle)||!entry->profile->ffbGain)return false;
        const int value=static_cast<int>(unified::ffb::clampf(gain,0.0f,1.0f)*100.0f+0.5f);
        if(effects_.suppressed()){entry->deferredGain=value;return true;}
        if(!effects_.allowsOutput(epoch)||!SDL_SetHapticGain(entry->haptic,value))return false;
        entry->deferredGain.reset();return true;
    }

};
// 1.8: keyboard and mouse ([Input] Keyboard / Mouse, both off by default).
// Owner thread only, every backend mode. Win32 raw input is registered for a
// message-only window of the owner thread with RIDEV_INPUTSINK, so records
// arrive whichever window has the keyboard focus; values are accepted only
// while this process is in the foreground (never from another application),
// and everything held is released when it leaves the foreground.
// Raw input registration is per process and per device class: this provider
// never takes a class the game already registered, and if the game registers
// it later the game's registration wins and the provider gives that class up
// for the rest of the session (the device then disconnects). user32 is
// resolved dynamically, as for the focus query, so KERNEL32 stays the only
// static import. No key, character or position is ever written to the log.
class KeyboardMouseProvider {
public:
    static constexpr uint32_t idBit=0x20000000u;
    static constexpr uint64_t epochBase=2ull<<48;
    struct Frame {std::vector<ControllerValue> controllers;std::map<uint64_t,uint32_t> kinds;};
private:
    struct Api {
        decltype(&::RegisterClassExW) registerClass=nullptr;
        decltype(&::UnregisterClassW) unregisterClass=nullptr;
        decltype(&::CreateWindowExW) createWindow=nullptr;
        decltype(&::DestroyWindow) destroyWindow=nullptr;
        decltype(&::DefWindowProcW) defWindowProc=nullptr;
        decltype(&::PeekMessageW) peekMessage=nullptr;
        decltype(&::DispatchMessageW) dispatchMessage=nullptr;
        decltype(&::RegisterRawInputDevices) registerRawInput=nullptr;
        decltype(&::GetRegisteredRawInputDevices) registeredRawInput=nullptr;
        decltype(&::GetRawInputData) rawInputData=nullptr;
        decltype(&::MapVirtualKeyW) mapVirtualKey=nullptr;
        decltype(&::GetSystemMetrics) systemMetrics=nullptr;
        bool load() noexcept {
            HMODULE user=GetModuleHandleW(L"user32.dll");
            if(!user)user=LoadLibraryExW(L"user32.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
            if(!user)return false;
            bool ok=true;
            const auto get=[&](auto& fn,const char* name){
                const auto raw=GetProcAddress(user,name);
                static_assert(sizeof(fn)==sizeof(raw));
                std::memcpy(&fn,&raw,sizeof(raw));
                if(!raw)ok=false;
            };
            get(registerClass,"RegisterClassExW");get(unregisterClass,"UnregisterClassW");
            get(createWindow,"CreateWindowExW");get(destroyWindow,"DestroyWindow");
            get(defWindowProc,"DefWindowProcW");get(peekMessage,"PeekMessageW");get(dispatchMessage,"DispatchMessageW");
            get(registerRawInput,"RegisterRawInputDevices");get(registeredRawInput,"GetRegisteredRawInputDevices");
            get(rawInputData,"GetRawInputData");get(mapVirtualKey,"MapVirtualKeyW");get(systemMetrics,"GetSystemMetrics");
            return ok;
        }
    };
    // Status of one device class, reported by name in the journal.
    enum class Status {off,active,fixture,unavailable,takenByGame,registerFailed,replacedByGame};
    static const char* statusName(Status s) noexcept {
        switch(s){
        case Status::off:return "off";
        case Status::active:return "active";
        case Status::fixture:return "fixture";
        case Status::unavailable:return "unavailable";
        case Status::takenByGame:return "registered_by_game";
        case Status::registerFailed:return "register_failed";
        case Status::replacedByGame:return "replaced_by_game";
        }
        return "unknown";
    }
    struct Channel {
        Channel(const char* n,uint16_t u,uint32_t k) noexcept:name(n),usage(u),kind(k){}
        const char* name;uint16_t usage;uint32_t kind;
        Status status=Status::off;
        bool published=false,sampled=false;
        ControllerValue value;Snapshot snapshot;unified::kbm::State state;
        bool delivering() const noexcept{return status==Status::active||status==Status::fixture;}
    };
    static constexpr const wchar_t* className=L"GameInputUnifiedKeyboardMouse";
    Api api_;
    HWND window_=nullptr;
    HINSTANCE instance_=nullptr;
    bool classRegistered_=false;
    Channel keyboard_{"keyboard",6,unified::kbm::kindKeyboard},mouse_{"mouse",2,unified::kbm::kindMouse};
    unified::kbm::Keyboard keys_;
    unified::kbm::Mouse pointer_;
    unified::kbm::Stats stats_;
    bool foreground_=true;
    uint64_t lastCheck_=0,order_=0,nextEpoch_=0;
    uint32_t nextId_=0;
    std::vector<uint64_t> buffer_; // 8-byte aligned RAWINPUT storage
#ifdef GAMEINPUT_UNIFIED_TEST_TRANSPORT
    // Fixture DLL only: GAMEINPUT_UNIFIED_TEST_KBM="<step>|<script>" replaces raw
    // input (see unified/keyboard_mouse.hpp); a new step value applies its script.
    bool scripted_=false;
    std::wstring lastScript_;
    void applyScript() {
        wchar_t text[4200]{};
        const auto n=GetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_KBM",text,4200);
        if(!n||n>=4200)return;
        const std::wstring value(text,n);
        if(value==lastScript_)return;
        lastScript_=value;
        const auto bar=value.find(L'|');
        if(bar==std::wstring::npos)return;
        std::string script;
        for(auto c:value.substr(bar+1)){if(c>0x7f)return;script.push_back(static_cast<char>(c));}
        const auto events=unified::kbm::parseScript(script);
        if(!events){trace("kbm fixture script rejected");return;}
        if(!foreground_){stats_.ignoredBackground+=events->size();return;}
        std::vector<unified::kbm::ScriptEvent> allowed;
        for(const auto& e:*events){
            const bool key=e.kind==unified::kbm::ScriptEvent::Kind::keyDown||e.kind==unified::kbm::ScriptEvent::Kind::keyUp;
            if((key?keyboard_:mouse_).delivering())allowed.push_back(e);
        }
        unified::kbm::apply(allowed,keys_,pointer_,stats_);
    }
#endif
    // Another window of this process (the game) already receives this class?
    bool foreign(uint16_t usage,bool* ours=nullptr) {
        if(ours)*ours=false;
        UINT count=0;
        if(api_.registeredRawInput(nullptr,&count,sizeof(RAWINPUTDEVICE))==static_cast<UINT>(-1)&&!count)return false;
        if(!count)return false;
        std::vector<RAWINPUTDEVICE> list(count);
        const auto got=api_.registeredRawInput(list.data(),&count,sizeof(RAWINPUTDEVICE));
        if(got==static_cast<UINT>(-1))return false;
        for(UINT i=0;i<got&&i<list.size();++i){
            const auto& d=list[i];
            if(d.usUsagePage!=1||d.usUsage!=usage)continue;
            if(d.hwndTarget==window_){if(ours)*ours=true;return false;}
            return true;
        }
        return false;
    }
    void attach(Channel& c) {
        if(foreign(c.usage)){c.status=Status::takenByGame;}
        else{
            RAWINPUTDEVICE d{};d.usUsagePage=1;d.usUsage=c.usage;d.dwFlags=RIDEV_INPUTSINK;d.hwndTarget=window_;
            if(api_.registerRawInput(&d,1,sizeof(d)))c.status=Status::active;
            else{c.status=Status::registerFailed;trace("kbm %s register failed win32=%lu",c.name,static_cast<unsigned long>(GetLastError()));}
        }
        trace("kbm %s status=%s source=raw_input",c.name,statusName(c.status));
    }
    // The game's registration always wins: give the class up, never re-register.
    void verify(Channel& c) {
        if(c.status!=Status::active)return;
        bool ours=false;
        if(foreign(c.usage,&ours)||!ours){
            c.status=Status::replacedByGame;
            if(&c==&keyboard_)keys_.clear();else pointer_.release();
            trace("kbm %s status=%s source=raw_input",c.name,statusName(c.status));
        }
    }
    void read(HRAWINPUT handle) {
        UINT size=0;
        if(api_.rawInputData(handle,RID_INPUT,nullptr,&size,sizeof(RAWINPUTHEADER))!=0||size<sizeof(RAWINPUTHEADER)||size>4096){++stats_.ignoredRecords;return;}
        buffer_.assign((size+7u)/8u,0);
        UINT got=size;
        if(api_.rawInputData(handle,RID_INPUT,buffer_.data(),&got,sizeof(RAWINPUTHEADER))!=size){++stats_.ignoredRecords;return;}
        const auto* raw=reinterpret_cast<const RAWINPUT*>(buffer_.data());
        if(raw->header.dwType==RIM_TYPEKEYBOARD&&keyboard_.status==Status::active&&size>=sizeof(RAWINPUTHEADER)+sizeof(RAWKEYBOARD)){
            if(!foreground_){++stats_.ignoredBackground;return;}
            const auto& k=raw->data.keyboard;
            const auto key=unified::kbm::normalize(k.MakeCode,k.Flags,k.VKey);
            if(!key.valid){++stats_.ignoredRecords;return;}
            ++stats_.keyEvents;
            if(key.down)keys_.press(unified::kbm::keyFrom(key,api_.mapVirtualKey(key.virtualKey,MAPVK_VK_TO_CHAR)));
            else keys_.release(key.scanCode);
        }else if(raw->header.dwType==RIM_TYPEMOUSE&&mouse_.status==Status::active&&size>=sizeof(RAWINPUTHEADER)+sizeof(RAWMOUSE)){
            if(!foreground_){++stats_.ignoredBackground;return;}
            const auto& m=raw->data.mouse;
            ++stats_.mouseEvents;
            if(m.usFlags&unified::kbm::moveAbsolute){
                const bool desktop=(m.usFlags&unified::kbm::virtualDesktop)!=0;
                pointer_.absolute(m.lLastX,m.lLastY,api_.systemMetrics(desktop?SM_CXVIRTUALSCREEN:SM_CXSCREEN),
                    api_.systemMetrics(desktop?SM_CYVIRTUALSCREEN:SM_CYSCREEN));
            }else pointer_.move(m.lLastX,m.lLastY);
            pointer_.buttonFlags(m.usButtonFlags,static_cast<int16_t>(m.usButtonData));
        }else ++stats_.ignoredRecords;
    }
    void pump() {
        MSG message{};
        // Bounded per poll: a flood cannot hold the owner thread.
        for(unsigned budget=4096;budget&&api_.peekMessage(&message,window_,0,0,PM_REMOVE);--budget){
            if(message.message==WM_INPUT)read(reinterpret_cast<HRAWINPUT>(message.lParam));
            api_.dispatchMessage(&message); // DefWindowProcW: system cleanup of the raw input
        }
    }
    void publish(Channel& c,uint64_t now,Frame& f) {
        if(!c.delivering())return;
        if(!c.published){
            c.value={{++nextId_|idBit,epochBase+(++nextEpoch_)},&c==&keyboard_?"Keyboard":"Mouse",0,0,0,false,false};
            c.published=true;
            trace("kbm %s connect id=%u epoch=%llu",c.name,static_cast<unsigned>(c.value.connection.id),static_cast<unsigned long long>(c.value.connection.epoch));
        }
        unified::kbm::State s;
        if(&c==&keyboard_)keys_.fill(s);else pointer_.fill(s);
        if(!c.sampled||s!=c.state){
            c.state=s;
            const auto timestamp=c.sampled?std::max(now,c.snapshot.timestamp):now;
            c.snapshot=Snapshot{c.value.connection.id,c.value.connection.epoch,c.snapshot.sequence+1,++order_,timestamp,State{}};
            c.sampled=true;
        }
        f.controllers.push_back(c.value);
        f.kinds.emplace(c.value.connection.epoch,c.kind);
    }
public:
    KeyboardMouseProvider(bool keyboard,bool mouse) {
        if(!keyboard&&!mouse)return;
#ifdef GAMEINPUT_UNIFIED_TEST_TRANSPORT
        if(GetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_KBM",nullptr,0)){
            scripted_=true;
            if(keyboard)keyboard_.status=Status::fixture;
            if(mouse)mouse_.status=Status::fixture;
            trace("kbm keyboard status=%s mouse status=%s source=fixture",statusName(keyboard_.status),statusName(mouse_.status));
            return;
        }
#endif
        if(!api_.load()){
            if(keyboard)keyboard_.status=Status::unavailable;
            if(mouse)mouse_.status=Status::unavailable;
            trace("kbm unavailable reason=user32");
            return;
        }
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&epochBase),reinterpret_cast<HMODULE*>(&instance_));
        WNDCLASSEXW wc{};
        wc.cbSize=sizeof(wc);wc.lpfnWndProc=api_.defWindowProc;wc.hInstance=instance_;wc.lpszClassName=className;
        classRegistered_=api_.registerClass(&wc)!=0;
        if(!classRegistered_&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS){
            trace("kbm unavailable reason=window_class win32=%lu",static_cast<unsigned long>(GetLastError()));
            if(keyboard)keyboard_.status=Status::unavailable;
            if(mouse)mouse_.status=Status::unavailable;
            return;
        }
        window_=api_.createWindow(0,className,L"",0,0,0,0,0,HWND_MESSAGE,nullptr,instance_,nullptr);
        if(!window_){
            trace("kbm unavailable reason=window win32=%lu",static_cast<unsigned long>(GetLastError()));
            if(keyboard)keyboard_.status=Status::unavailable;
            if(mouse)mouse_.status=Status::unavailable;
            return;
        }
        if(keyboard)attach(keyboard_);
        if(mouse)attach(mouse_);
    }
    KeyboardMouseProvider(const KeyboardMouseProvider&)=delete;KeyboardMouseProvider& operator=(const KeyboardMouseProvider&)=delete;
    ~KeyboardMouseProvider(){
        if(!window_)return;
        for(auto* c:{&keyboard_,&mouse_}){
            // Remove only a registration that is still ours (checked just before).
            bool ours=false;
            if(c->status!=Status::active||foreign(c->usage,&ours)||!ours)continue;
            RAWINPUTDEVICE d{};d.usUsagePage=1;d.usUsage=c->usage;d.dwFlags=RIDEV_REMOVE;d.hwndTarget=nullptr;
            api_.registerRawInput(&d,1,sizeof(d));
        }
        api_.destroyWindow(window_);window_=nullptr;
        if(classRegistered_)api_.unregisterClass(className,instance_);
    }
    // foreground: this process owns the foreground window (or it is unknown).
    Frame poll(uint64_t now,bool foreground) {
        if(foreground_&&!foreground){
            // Leaving the foreground releases every key and button.
            keys_.clear();pointer_.release();++stats_.backgroundReleases;
        }
        foreground_=foreground;
#ifdef GAMEINPUT_UNIFIED_TEST_TRANSPORT
        if(scripted_)applyScript();
#endif
        if(window_){
            pump();
            if(!lastCheck_||now-lastCheck_>=1000000u){lastCheck_=now;verify(keyboard_);verify(mouse_);}
        }
        Frame f;
        publish(keyboard_,now,f);
        publish(mouse_,now,f);
        return f;
    }
    std::optional<std::pair<Snapshot,unified::kbm::State>> latest(uint64_t epoch) const {
        for(const auto* c:{&keyboard_,&mouse_})if(c->published&&c->sampled&&c->value.connection.epoch==epoch)
            return std::make_pair(c->snapshot,c->state);
        return std::nullopt;
    }
    // Journal line, only when a counter or a status changed (and at the end).
    struct Report {Status keyboard=Status::off,mouse=Status::off;unified::kbm::Stats stats;uint64_t overflow=0;
        bool operator==(const Report& o) const noexcept{return keyboard==o.keyboard&&mouse==o.mouse&&stats==o.stats&&overflow==o.overflow;}};
    Report report() const noexcept{return {keyboard_.status,mouse_.status,stats_,keys_.overflow};}
    static void traceReport(const Report& r,bool final) {
        trace("kbm keyboard=%s mouse=%s key_events=%llu mouse_events=%llu ignored_background=%llu ignored_records=%llu background_releases=%llu key_overflow=%llu final=%u",
            statusName(r.keyboard),statusName(r.mouse),unified::traceU64(r.stats.keyEvents),unified::traceU64(r.stats.mouseEvents),
            unified::traceU64(r.stats.ignoredBackground),unified::traceU64(r.stats.ignoredRecords),unified::traceU64(r.stats.backgroundReleases),
            unified::traceU64(r.overflow),static_cast<unsigned>(final));
    }
};
struct Runtime {
    const std::thread::id owner=std::this_thread::get_id();
    Worker* const worker;
    const bool gameMode;
    const unified::Mode mode;
    const uint32_t rumblePulseMs;
    const bool heldEnabled;
    // v0 core includes forwarded v1 operations; v1 entry counters reveal
    // calls at the actual modern interface, including early validation failures.
    std::atomic<uint64_t> coreCurrent{0},coreCurrentGlobal{0},coreNext{0},corePrevious{0},coreTemporal{0};
    std::atomic<uint64_t> v1Current{0},v1Next{0},v1Previous{0};
    uint64_t partialFrames=0,lastReport=0,hybridRevision=0,correlationRevision=0,lastCorrelationReport=0;
    const unified::Mode hybridPrimary;
    uint64_t lastXInputReport=0,hybridStopSince=0;
    bool hybridStopWarned=false;
    unified::SessionMetrics metrics{};
    const bool diagnosticsEnabled;
    const std::uint64_t reportIntervalUs;
    unified::CorrelationRejections reportedRejections{}; // owner only
    struct PendingMotor {Lease lease;Motors value;uint32_t duration;uint64_t issued;};
    struct Credit {Lease lease;uint64_t returned;};
    // Mutated by game threads (queueMotor, getCurrent credits): lock only.
    struct Pending {
        std::map<uint64_t,PendingMotor> motors;
        // Held only: keep stop edges separate from coalesced latest starts.
        std::map<uint64_t,PendingMotor> heldStops;
        std::map<uint64_t,Credit> credits;
    };
    // Everything formerly guarded by stateLock, with the same rules; see
    // published_state.hpp. Owner mutates; readers only through state.read().
    using Published=unified::PublishedState<std::shared_ptr<Device>,std::shared_ptr<Reading>,Pending>;
    using Data=Published::Data;
    Published state;
    using AdjacentCounts=unified::AdjacentCounts;
    // Never destroyed from loader lock. The module is pinned; owner explicitly closes.
    std::unique_ptr<Backend> backend;
    std::unique_ptr<unified::Win32XInputTransport> xtransport;
    std::unique_ptr<SdlPort> sdlPort;
    std::unique_ptr<unified::XInputBackend> xPort;
    unified::HybridBackend* hybridPort=nullptr;
    std::unique_ptr<InputBackend> port;
    std::unique_ptr<InputSession> session;
    Callbacks callbacks;
    std::map<uint64_t,std::vector<Event>> deferredEnumeration;
    bool refreshing=false;
    // 1.3: SetFocusPolicy and runtime-owned publication numbering (owner only,
    // except FocusGate::request). See unified/focus_policy.hpp.
    unified::FocusGate focus;
    uint64_t publishedOrder=0;
    std::map<uint64_t,uint64_t> publishedSequence; // per logical generation
    // 1.5: Guide/Share, battery and motion (owner only). See device_extras.hpp.
    unified::SystemButtonTracker systemButtons;
    unified::ExtrasStats extrasStats,extrasReported;
    bool extrasAny=false;
    uint64_t lastBatteryPoll=0;
    std::vector<uint32_t> sensorsEnabled; // SDL instance IDs with sensors switched on
    std::unique_ptr<JoystickProvider> joysticks; // 1.5, SDL3/Hybrid only
    // 1.8: keyboard/mouse ([Input] Keyboard/Mouse, off by default), any mode.
    std::unique_ptr<KeyboardMouseProvider> kbm;
    KeyboardMouseProvider::Report kbmReported{};
    bool kbmReportedAny=false;
    // GameInputKind bits this runtime can publish (keyboard/mouse when enabled).
    const uint32_t inputKinds;
    static constexpr uint32_t kbmKinds=unified::kbm::kindKeyboard|unified::kbm::kindMouse;
    // 1.6: one "sdl device" line per SDL joystick instance (owner only,
    // logging on). Says how SDL sees each device: bus, driver, mapping source.
    // 1.7: the same scan registers controllers received as HID in
    // [SDL3Devices] of gameinput.ini (RegisterDevices=true), once per VID:PID.
    std::set<SDL_JoystickID> sdlSeen;       // current instances already handled
    std::set<SDL_JoystickID> sdlDescribed;  // instances that got a line
    std::vector<SDL_JoystickID> sdlLastIds; // last SDL_GetJoysticks result
    unsigned sdlDescribedLines=0;
    bool sdlLimitTraced=false;
    unsigned sdlHidGamepads=0;                  // 1.7.1: SDL gamepads received as HID
    unified::hid_preferences::HiddenHint hiddenHint;
    static constexpr unsigned sdlDescribeLimit=256;
#ifdef GAMEINPUT_UNIFIED_TEST_TRANSPORT
    static constexpr bool testVirtual=true;    // fixture DLL only: SDL virtual joysticks stand in for HID
#else
    static constexpr bool testVirtual=false;
#endif
    void registerHidDevice(SDL_JoystickID id,const char* driver) {
        namespace hp=unified::hid_preferences;
        if(!sdlRegisterDevices||sdlIniPath.empty()||!hp::registrable(driver,testVirtual))return;
        const hp::Id device{SDL_GetJoystickVendorForID(id),SDL_GetJoystickProductForID(id)};
        if(!device.vendor||!device.product)return;
        for(const auto& k:sdlKnownDevices)if(k==device)return;
        sdlKnownDevices.push_back(device);
        const auto key=hp::key(device);
        const std::wstring wideKey(key.begin(),key.end());
        // Never rewrite an entry, even one added while the game runs.
        wchar_t existing[8]{};
        GetPrivateProfileStringW(L"SDL3Devices",wideKey.c_str(),L"\x01",existing,8,sdlIniPath.c_str());
        if(!(existing[0]==L'\x01'&&existing[1]==0)){   // present, even with an empty value
            trace("sdl device kept key=%s (already in gameinput.ini)",key.c_str());
            return;
        }
        const auto value=hp::value(driver,safeText(SDL_GetJoystickNameForID(id)));
        std::wstring wideValue;
        {
            const int n=MultiByteToWideChar(CP_UTF8,0,value.data(),static_cast<int>(value.size()),nullptr,0);
            if(n>0){wideValue.resize(static_cast<std::size_t>(n));MultiByteToWideChar(CP_UTF8,0,value.data(),static_cast<int>(value.size()),wideValue.data(),n);}
        }
        if(wideValue.empty()){trace("sdl device register failed key=%s win32=0",key.c_str());return;}
        if(!WritePrivateProfileStringW(L"SDL3Devices",wideKey.c_str(),wideValue.c_str(),sdlIniPath.c_str())){
            trace("sdl device register failed key=%s win32=%lu",key.c_str(),static_cast<unsigned long>(GetLastError()));
            return;
        }
        trace("sdl device registered key=%s driver=%s",key.c_str(),driver);
    }
    bool scanSdlDevices() {
        int count=0;
        std::unique_ptr<SDL_JoystickID,gi_sdl::SDLFree> ids(SDL_GetJoysticks(&count));
        if(!ids||count<0)return false;
        if(static_cast<std::size_t>(count)==sdlLastIds.size()&&std::equal(sdlLastIds.begin(),sdlLastIds.end(),ids.get(),ids.get()+count))return true;
        sdlHidGamepads=0;
        for(int i=0;i<count;++i){
            const auto id=ids.get()[i];
            if(!id||!SDL_IsGamepad(id))continue;
            char g[33]{};
            SDL_GUIDToString(SDL_GetJoystickGUIDForID(id),g,static_cast<int>(sizeof(g)));
            if(unified::hid_preferences::registrable(unified::sdl_mappings::driverName(g),testVirtual))++sdlHidGamepads;
        }
        sdlLastIds.assign(ids.get(),ids.get()+count);
        const std::set<SDL_JoystickID> present(ids.get(),ids.get()+count);
        for(auto it=sdlSeen.begin();it!=sdlSeen.end();){
            if(present.count(*it)){++it;continue;}
            if(sdlDescribed.erase(*it))trace("sdl device gone id=%u",static_cast<unsigned>(*it));
            it=sdlSeen.erase(it);
        }
        for(const auto id:present){
            if(!id||sdlSeen.count(id))continue;
            sdlSeen.insert(id);
            char guid[33]{};
            SDL_GUIDToString(SDL_GetJoystickGUIDForID(id),guid,static_cast<int>(sizeof(guid)));
            const char* driver=unified::sdl_mappings::driverName(guid);
            registerHidDevice(id,driver);
            if(!diagnosticsEnabled)continue;
            if(sdlDescribedLines>=sdlDescribeLimit){
                if(!sdlLimitTraced){sdlLimitTraced=true;trace("sdl device trace limit reached limit=%u",sdlDescribeLimit);}
                continue;
            }
            sdlDescribed.insert(id);
            ++sdlDescribedLines;
            const bool pad=SDL_IsGamepad(id);
            const char* type=pad?SDL_GetGamepadStringForType(SDL_GetGamepadTypeForID(id)):"none";
            if(!type)type="unknown";
            const char* mapping=!pad?"none":unified::sdl_mappings::fromFile(sdlFileMappings,guid)?"file":"sdl";
            const auto name=unified::sdl_mappings::logSafe(safeText(SDL_GetJoystickNameForID(id)),64);
            const auto path=unified::sdl_mappings::logSafe(safeText(SDL_GetJoystickPathForID(id)),120);
            trace("sdl device id=%u role=%s bus=%s driver=%s VID=%04x PID=%04x type=%s mapping=%s guid=%s name=\"%s\" path=\"%s\"",
                static_cast<unsigned>(id),pad?"gamepad":"joystick",unified::sdl_mappings::busName(guid),driver,
                static_cast<unsigned>(SDL_GetJoystickVendorForID(id)),static_cast<unsigned>(SDL_GetJoystickProductForID(id)),
                type,mapping,guid,name.c_str(),path.c_str());
        }
        return true;
    }
    explicit Runtime(Worker* w,unified::Mode selected,unified::XInputBinding binding,const unified::HybridConfig& hybrid,uint32_t pulseMs,unified::HeldConfig held,uint32_t reportMs,bool focusHonor,
        bool joysticksEnabled=false,bool invertPedals=false,bool keyboard=false,bool mouse=false)
        :worker(w),gameMode(true),focus(focusHonor?unified::FocusMode::honor:unified::FocusMode::ignore),mode(selected),rumblePulseMs(pulseMs),heldEnabled(held.enabled&&selected==unified::Mode::xinput),hybridPrimary(hybrid.primary),diagnosticsEnabled(gameTrace.load()!=nullptr),reportIntervalUs(static_cast<uint64_t>(reportMs)*1000u),
        inputKinds(supportedKinds|(keyboard?unified::kbm::kindKeyboard:0u)|(mouse?unified::kbm::kindMouse:0u)) {
        // 1.8: created on the owner thread, which then pumps its raw input.
        if(keyboard||mouse)kbm=std::make_unique<KeyboardMouseProvider>(keyboard,mouse);
        if(mode==unified::Mode::sdl3||mode==unified::Mode::hybrid){
            backend=std::make_unique<Backend>(false);
            sdlPort=std::make_unique<SdlPort>(*backend);
            if(joysticksEnabled)joysticks=std::make_unique<JoystickProvider>(unified::WheelOptions{invertPedals});
        }
        if(mode==unified::Mode::xinput||mode==unified::Mode::hybrid){
            xtransport=std::make_unique<unified::Win32XInputTransport>(binding.get,binding.set,gameTrace.load()!=nullptr,binding.guide,binding.battery);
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
        if(state.closed())return GAMEINPUT_E_DEVICE_DISCONNECTED;
        if(owns())return std::forward<F>(f)();
        if(!worker)return RPC_E_WRONG_THREAD;
        auto r=worker->invoke(std::forward<F>(f),waitForRoom);
        if(r.status==DispatchStatus::full){if(diagnosticsEnabled)++metrics.dispatchBusy;return HRESULT_FROM_WIN32(ERROR_BUSY);}
        if(r.status==DispatchStatus::closed)return GAMEINPUT_E_DEVICE_DISCONNECTED;
        return r.value;
    }
    static constexpr unified::ReadStatus readStatus{GAMEINPUT_E_DEVICE_DISCONNECTED,GAMEINPUT_E_READING_NOT_FOUND,
        GAMEINPUT_E_REFERENCE_READING_TOO_OLD,GAMEINPUT_E_DEVICE_NOT_FOUND,GAMEINPUT_E_DEVICE_DISCONNECTED,E_FAIL};
    // f(Data&) runs under the published-state lock: no I/O, no callbacks.
    template<class F> HRESULT readDispatch(F&& f) {
        // Non-game profile (unused: gameMode is always true) refreshes on the
        // owner first, then reads under the lock, instead of inside the reader.
        if(!gameMode)return dispatch([&]()->HRESULT{const auto hr=refresh();if(FAILED(hr))return hr;return state.locked(f);});
        // Game profile never waits behind a game callback for a read.
        // Lock only the committed values, not SDL IO or user callbacks.
        return state.read(readStatus,[]{return micros();},std::forward<F>(f));
    }
    // Data under lock, or state.ownerView() on the owner.
    template<class D> static uint64_t epochFor(const D& d,IGameInputDevice* device,bool includeHistory=false) noexcept {
        return unified::epochFor(d,static_cast<const IGameInputDevice*>(device),includeHistory,
            [](const std::shared_ptr<Reading>& r){return r->deviceRaw();});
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
        state.locked([&](Data& d){starts.swap(d.extra.motors);stops.swap(d.extra.heldStops);credits.swap(d.extra.credits);});
        auto& heldPort=heldBackend();
        bool stopFailed=false;
        for(const auto& item:stops){
            const auto& m=item.second;
            if(!session->read(m.lease).snapshot){if(diagnosticsEnabled)++metrics.outputRejected;continue;}
            const auto reply=heldPort.heldOutput(m.lease.connection,{},0,m.issued);
            if(diagnosticsEnabled){++metrics.outputDrained;if(reply.main==Output::error||reply.trigger==Output::error)++metrics.outputErrors;}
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
            if(micros()-m.issued>100000u){if(diagnosticsEnabled)++metrics.outputExpired;continue;}
            if(session->read(m.lease).access!=Access::ok){if(diagnosticsEnabled)++metrics.outputRejected;continue;}
            const auto reply=heldPort.heldOutput(m.lease.connection,m.value,m.duration,m.issued);
            if(diagnosticsEnabled){++metrics.outputDrained;if(reply.main==Output::error||reply.trigger==Output::error)++metrics.outputErrors;}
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
        state.locked([&](Data& d){forward=d.nextCounts;backward=d.previousCounts;});
        const auto emit=[](const char* fmt,auto... args){trace(fmt,args...);};
        unified::traceAdjacentReport(emit,"next",forward,final);
        unified::traceAdjacentReport(emit,"previous",backward,final);
        unified::traceApiReport(emit,{coreCurrent.load(),coreCurrentGlobal.load(),coreNext.load(),
            corePrevious.load(),coreTemporal.load(),v1Current.load(),v1Next.load(),v1Previous.load()},final);
        const auto now=micros();
        // Owner-only unlocked view: only the owner mutates these collections.
        const auto view=state.ownerView();
        const auto& history=view.history;const auto& latest=view.latest;const auto& readable=view.readable;
        const auto& entries=history.entries();
        unified::traceHistoryWindowReport(emit,static_cast<unsigned>(entries.size()),
            entries.empty()?0:entries.front().snapshot.order,entries.empty()?0:entries.back().snapshot.order,final);
        // Bounded by current devices and 512 retained entries.
        for(const auto& item:latest){
            const auto& snapshot=item.second->snapshot();
            const auto retained=std::count_if(entries.begin(),entries.end(),[&](const auto& e){return e.snapshot.epoch==item.first;});
            unified::traceHistoryDeviceReport(emit,{static_cast<unsigned>(snapshot.id),item.first,
                snapshot.sequence,snapshot.order,now>=snapshot.timestamp?(now-snapshot.timestamp)/1000u:0,
                static_cast<unsigned>(retained),history.byOrder(snapshot.order)!=nullptr,
                std::find(readable.begin(),readable.end(),item.first)!=readable.end()},final);
        }
    }
    void reportHeartbeat(bool final=false) noexcept {
        if(!gameTrace.load())return;
        const auto view=state.ownerView();
        const auto& c=state.counters;
        const auto emit=[](const char* fmt,auto... args){trace(fmt,args...);};
        unified::traceHeartbeatReport(emit,{static_cast<unsigned>(view.devices.size()),
            static_cast<unsigned>(view.history.entries().size()),c.reads.load(),c.errors.load(),
            c.noReading.load(),c.oldReference.load(),c.missingDevice.load(),c.staleFrame.load(),
            c.other.load(),partialFrames},final);
        reportReadingHistory(final);
        unified::reportSession(emit,metrics,final);
        if(auto* logger=gameTrace.load())emit("trace_health bytes=%llu dropped_long=%llu write_failures=%llu final=%u",
            unified::traceU64(logger->bytes()),unified::traceU64(logger->droppedLong()),unified::traceU64(logger->writeFailures()),static_cast<unsigned>(final));
        // 1.0, evidence only. Bounded: one line per gap whose count changed.
        apiGaps.report([&](const char* name,uint64_t count){
            emit("api_gap name=%s count=%llu final=%u",name,unified::traceU64(count),static_cast<unsigned>(final));
        },final);
        // 1.1: dispatcher use by the game (one line when changed, none if unused).
        dispatcherStats.report(emit,final);
        // 1.5: system buttons, battery and motion (only once any is available).
        unified::reportExtras(emit,extrasStats,extrasReported,extrasAny,final);
        // 1.3: focus policy requested by the game, and time spent in background.
        focus.report(emit,micros(),final);
        // 1.8: keyboard/mouse status and counters (never key or position values).
        if(kbm){
            const auto r=kbm->report();
            if(final||!kbmReportedAny||!(r==kbmReported)){kbmReported=r;kbmReportedAny=true;KeyboardMouseProvider::traceReport(r,final);}
        }
        if(hybridPort){
            const auto& r=hybridPort->correlation().rejections();
            if(final||r!=reportedRejections){
                reportedRejections=r;
                emit("correlation rejections unmatched_edges=%llu ambiguous_edges=%llu competing_pairs=%llu revoked_pairs=%llu expired_pairs=%llu fail_closed_scans=%llu overflow_resets=%llu evidence_only=1 final=%u",
                    unified::traceU64(r.unmatchedEdges),unified::traceU64(r.ambiguousEdges),unified::traceU64(r.competingPairs),
                    unified::traceU64(r.revokedPairs),unified::traceU64(r.expiredPairs),unified::traceU64(r.failClosedScans),
                    unified::traceU64(r.overflowResets),static_cast<unsigned>(final));
            }
        }
    }
    // 1.3: is this process in focus? Resolved dynamically so the DLL keeps
    // KERNEL32 as its only static import; any failure means "unknown", which
    // FocusGate treats as in focus (fail-open).
    static unified::Foreground foregroundState() noexcept {
#ifdef GAMEINPUT_UNIFIED_TEST_TRANSPORT
        // Fixture-only override; never compiled into the shipping DLL.
        wchar_t forced[16]{};
        const auto n=GetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_FOREGROUND",forced,16);
        if(n&&n<16){
            const std::wstring_view v(forced,n);
            if(v==L"fg")return unified::Foreground::foreground;
            if(v==L"bg")return unified::Foreground::background;
            if(v==L"unknown")return unified::Foreground::unknown;
        }
#endif
        using GetForeground=HWND(WINAPI*)();
        using GetOwner=DWORD(WINAPI*)(HWND,LPDWORD);
        // Owner thread only. A failed resolution is retried at the next poll, so a
        // user32 loaded after the first request is still picked up.
        struct Api {GetForeground foreground=nullptr;GetOwner owner=nullptr;};
        static Api resolve{};
        if(!resolve.foreground||!resolve.owner){
            if(const auto user=GetModuleHandleW(L"user32.dll")){
                auto a=GetProcAddress(user,"GetForegroundWindow");auto b=GetProcAddress(user,"GetWindowThreadProcessId");
                static_assert(sizeof(resolve.foreground)==sizeof(a)&&sizeof(resolve.owner)==sizeof(b));
                if(a&&b){std::memcpy(&resolve.foreground,&a,sizeof(a));std::memcpy(&resolve.owner,&b,sizeof(b));}
            }
        }
        if(!resolve.foreground||!resolve.owner)return unified::Foreground::unknown;
        const HWND window=resolve.foreground();
        if(!window)return unified::Foreground::unknown;
        DWORD pid=0;resolve.owner(window,&pid);
        if(!pid)return unified::Foreground::unknown;
        return pid==GetCurrentProcessId()?unified::Foreground::foreground:unified::Foreground::background;
    }
    // Publish one backend sample as a new immutable reading. Runtime order and
    // per-generation sequence keep history monotonic even for the rest-state
    // readings presented while focus-suppressed.
    std::shared_ptr<Reading> publish(const std::shared_ptr<Device>& device,const Snapshot& source,uint64_t timestamp,
        unified::MotionSample motion={},unified::JoystickState joySource={},const unified::kbm::State& kmSource={}) {
        Snapshot published=source;
        published.order=++publishedOrder;
        published.sequence=++publishedSequence[source.epoch];
        published.timestamp=timestamp;
        auto joy=joySource;
        auto km=kmSource;
        if(focus.suppressed()){
            published.state=State{};motion={};
            if(const auto* j=device->joystick())joy=unified::restState(j->layout,j->wheel);
            km=unified::kbm::rest(kmSource); // 1.8: no key or button held, counters kept
        }
        return adopt(new Reading(*device,published,source,motion,joy,joySource,km,kmSource));
    }
    // 1.5: native source of a logical connection (exclusive modes: itself;
    // Hybrid: the provider that currently owns the route).
    struct NativeSource {unified::Mode provider=unified::Mode::invalid;uint32_t id=0;};
    NativeSource sourceOf(Connection logical) const {
        if(mode==unified::Mode::xinput||mode==unified::Mode::sdl3)return {mode,logical.id};
        if(hybridPort)for(const auto& r:hybridPort->routes())
            if(r.logical.connection==logical)return {r.source.provider,r.source.connection.id};
        return {};
    }
    SDL_Gamepad* sdlPad(uint32_t id) const {
        if(!backend)return nullptr;
        const auto& devices=backend->devices();
        const auto it=devices.find(id);
        return it==devices.end()?nullptr:it->second.pad.get();
    }
    struct ExtrasSample {uint32_t system=0;bool batteryKnown=false;unified::BatteryInfo battery;unified::MotionSample motion;};
    // Owner only, outside the published-state lock (native I/O).
    DeviceCaps capsOf(Connection logical) const {
        DeviceCaps caps;
        const auto src=sourceOf(logical);
        if(src.provider==unified::Mode::xinput&&xtransport){
            if(xtransport->guideSupported())caps.system=unified::system_button::guide;
            caps.battery=xtransport->batterySupported();
        }else if(src.provider==unified::Mode::sdl3){
            gi_sdl::JoystickLock lock;
            if(auto* pad=sdlPad(src.id)){
                if(SDL_GamepadHasButton(pad,SDL_GAMEPAD_BUTTON_GUIDE))caps.system|=unified::system_button::guide;
                if(SDL_GamepadHasButton(pad,SDL_GAMEPAD_BUTTON_MISC1))caps.system|=unified::system_button::share;
                if(SDL_GamepadHasSensor(pad,SDL_SENSOR_ACCEL))caps.sensors|=unified::sensor_kind::accelerometer;
                if(SDL_GamepadHasSensor(pad,SDL_SENSOR_GYRO))caps.sensors|=unified::sensor_kind::gyrometer;
                caps.battery=true;
            }
        }
        return caps;
    }
    ExtrasSample sampleExtras(Connection logical,bool battery,bool motion) {
        ExtrasSample out;
        const auto src=sourceOf(logical);
        if(src.provider==unified::Mode::xinput&&xtransport&&src.id>=1&&src.id<=4){
            out.system=xtransport->systemButtons(src.id-1);
            if(battery&&xtransport->batterySupported()){out.batteryKnown=true;out.battery=xtransport->battery(src.id-1);}
        }else if(src.provider==unified::Mode::sdl3){
            gi_sdl::JoystickLock lock;
            auto* pad=sdlPad(src.id);
            if(!pad)return out;
            if(SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_GUIDE))out.system|=unified::system_button::guide;
            if(SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_MISC1))out.system|=unified::system_button::share;
            if(battery){int percent=-1;const auto power=SDL_GetGamepadPowerInfo(pad,&percent);out.batteryKnown=true;out.battery=unified::fromSdlPower(static_cast<int>(power),percent);}
            if(motion){
                const bool hasAccel=SDL_GamepadHasSensor(pad,SDL_SENSOR_ACCEL),hasGyro=SDL_GamepadHasSensor(pad,SDL_SENSOR_GYRO);
                if((hasAccel||hasGyro)&&std::find(sensorsEnabled.begin(),sensorsEnabled.end(),src.id)==sensorsEnabled.end()){
                    // Enabled once per SDL instance; SDL closes them with the pad.
                    const bool a=hasAccel&&SDL_SetGamepadSensorEnabled(pad,SDL_SENSOR_ACCEL,true);
                    const bool g=hasGyro&&SDL_SetGamepadSensorEnabled(pad,SDL_SENSOR_GYRO,true);
                    sensorsEnabled.push_back(src.id);
                    trace("sensors enabled sdl_id=%u accel=%u gyro=%u",static_cast<unsigned>(src.id),static_cast<unsigned>(a),static_cast<unsigned>(g));
                }
                float accel[3]{},gyro[3]{};
                const bool a=hasAccel&&SDL_GamepadSensorEnabled(pad,SDL_SENSOR_ACCEL)&&SDL_GetGamepadSensorData(pad,SDL_SENSOR_ACCEL,accel,3);
                const bool g=hasGyro&&SDL_GamepadSensorEnabled(pad,SDL_SENSOR_GYRO)&&SDL_GetGamepadSensorData(pad,SDL_SENSOR_GYRO,gyro,3);
                out.motion=unified::fromSdlSensors(a,accel,g,gyro);
            }
        }
        return out;
    }
    void requestFocus(uint32_t policy,const char* api) noexcept {
        const auto ordinal=focus.request(policy);
        if(ordinal<=8)trace("focus policy requested=0x%08x api=%s mode=%s",static_cast<unsigned>(policy),api,
            focus.mode()==unified::FocusMode::honor?"honor":"ignore");
    }
    HRESULT refresh() {
        if(!owns())return RPC_E_WRONG_THREAD;
        if(state.closed())return GAMEINPUT_E_DEVICE_DISCONNECTED;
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
        const auto pollStart=diagnosticsEnabled?micros():0;
        auto frame=session->poll();
        // 1.3: focus is only queried once a game asked for a policy.
        auto focusChange=unified::FocusChange::none;
        if(focus.requested()&&focus.mode()==unified::FocusMode::honor){
            focusChange=focus.update(foregroundState(),micros());
            if(focusChange!=unified::FocusChange::none)
                trace("focus %s policy=0x%08x neutral_input=%u",focusChange==unified::FocusChange::entered?"background":"foreground",
                    static_cast<unsigned>(focus.policy()),static_cast<unsigned>(focus.suppressed()));
        }
        if(diagnosticsEnabled)metrics.recordPoll(pollStart,micros(),frame.access==Access::ok?unified::PollOutcome::complete:
            frame.access==Access::incomplete?unified::PollOutcome::partial:unified::PollOutcome::failed);
        reportXInput();
        const bool currentSdlScan=backend&&(diagnosticsEnabled||sdlRegisterDevices)&&scanSdlDevices();
        if(hybridPort&&diagnosticsEnabled&&hybridPrimary==unified::Mode::xinput){
            namespace hp=unified::hid_preferences;
            const auto& status=hybridPort->status();
            const auto hint=hp::classifyHint(frame.access==Access::ok&&status.primaryComplete&&status.secondaryComplete,
                currentSdlScan,status.primaryCount,status.secondaryCount,sdlHidGamepads,status.visible,
                status.partition!=unified::Partition::active&&status.adaptiveCount==0&&!status.stopPending);
            if(hiddenHint.update(hint,micros())){
                if(hint==hp::HintKind::hidden)
                    trace("hybrid hint sdl3_only_hid_gamepads=%u xinput_devices=0: hidden from the game; use Mode=SDL3 or Priority=SDL3,XInput",sdlHidGamepads);
                else
                    trace("hybrid hint mixed_inventory xinput_devices=%u sdl3_devices=%u sdl3_hid_gamepads=%u visible=%u identity=uncertain evidence_only=1: compare SDL3 and XInput profiles; routing unchanged",
                        static_cast<unsigned>(status.primaryCount),static_cast<unsigned>(status.secondaryCount),sdlHidGamepads,static_cast<unsigned>(status.visible));
            }
        }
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
        // Topology lines are traced after the lock (0.1.0 wrote them inside it).
        struct TopologyNote {bool connect;unsigned id,vendor,product,rumble,trigger;uint64_t epoch;};
        std::vector<TopologyNote> topology;
        // 1.5: Guide/Share, battery (every 2 s) and, once requested, motion,
        // sampled from the native source before taking the published lock.
        std::map<uint64_t,ExtrasSample> extrasNow;
        std::map<uint64_t,DeviceCaps> capsNew;
        // 1.5: SDL3 joysticks (wheels, sticks, generic controllers), polled
        // after the gamepad backend so SDL state is already updated.
        JoystickProvider::Frame jframe;
        if(joysticks)jframe=joysticks->poll(micros(),focus.suppressed());
        std::map<uint64_t,unified::JoystickState> joyNow;
        // 1.8: keyboard/mouse records are accepted only while this process is
        // in the foreground (unknown counts as foreground, as for FocusGate).
        KeyboardMouseProvider::Frame kframe;
        if(kbm)kframe=kbm->poll(micros(),foregroundState()!=unified::Foreground::background);
        std::map<uint64_t,unified::kbm::State> kmNow;
        const bool motionWanted=sensorDemand.requested();
        if(motionWanted&&!extrasStats.sensorsRequested)extrasStats.sensorsRequested=true;
        {
            const auto now=micros();
            const bool batteryDue=!lastBatteryPoll||now-lastBatteryPoll>=2000000u;
            if(batteryDue)lastBatteryPoll=now;
            const auto& known=state.ownerView().devices;
            for(const auto& c:frame.batch.controllers){
                if(!known.count(c.connection.epoch))capsNew[c.connection.epoch]=capsOf(c.connection);
                extrasNow[c.connection.epoch]=sampleExtras(c.connection,batteryDue||!known.count(c.connection.epoch),motionWanted);
            }
            for(const auto& c:jframe.controllers)if(!known.count(c.connection.epoch)){
                DeviceCaps caps;caps.joystick=jframe.profiles.at(c.connection.epoch);
                capsNew[c.connection.epoch]=caps;
            }
            for(const auto& c:kframe.controllers)if(!known.count(c.connection.epoch)){
                DeviceCaps caps;caps.kbm=kframe.kinds.at(c.connection.epoch);
                capsNew[c.connection.epoch]=caps;
            }
        }
        const auto present=[&](Connection token){
            const auto same=[token](const auto& c){return c.connection==token;};
            return std::any_of(frame.batch.controllers.begin(),frame.batch.controllers.end(),same)||
                std::any_of(jframe.controllers.begin(),jframe.controllers.end(),same)||
                std::any_of(kframe.controllers.begin(),kframe.controllers.end(),same);
        };
        // Expected published motion: none while focus-suppressed (rest state).
        const auto motionFor=[&](uint64_t epoch){
            if(!motionWanted||focus.suppressed())return unified::MotionSample{};
            const auto it=extrasNow.find(epoch);
            return it==extrasNow.end()?unified::MotionSample{}:it->second.motion;
        };
        state.locked([&](Data& published){
        // Same body as 0.1.0, names bound to the published collections.
        auto& devices=published.devices;auto& latest=published.latest;auto& readable=published.readable;
        auto& history=published.history;auto& pending=published.extra;
        readable.clear();
        for(const auto& item:devices)item.second->invalidateObservation();
        if(complete){
            for(auto it=devices.begin();it!=devices.end();) {
                if(!present(it->second->lease().connection)){
                    it->second->disconnect();
                    if(gameMode)topology.push_back({false,0,0,0,0,0,it->first});
                    pending.motors.erase(it->first);pending.heldStops.erase(it->first);pending.credits.erase(it->first);
                    publishedSequence.erase(it->first);
                    systemButtons.forget(it->first);
                    events.push_back({it->second,{},micros(),GameInputDeviceNoStatus,connectedStatus});
                    latest.erase(it->first);it=devices.erase(it);
                }else ++it;
            }
            for(const auto* list:{&frame.batch.controllers,&jframe.controllers,&kframe.controllers})for(const auto& c:*list)if(!devices.count(c.connection.epoch)){
                const auto caps=capsNew.find(c.connection.epoch);
                auto d=adopt(new Device(*this,c,session->lease(c.connection),caps==capsNew.end()?DeviceCaps{}:caps->second));
                devices.emplace(c.connection.epoch,d);
                if(gameMode)topology.push_back({true,static_cast<unsigned>(c.connection.id),static_cast<unsigned>(c.vendor),static_cast<unsigned>(c.product),static_cast<unsigned>(c.mainRumble),static_cast<unsigned>(c.triggerRumble),c.connection.epoch});
                events.push_back({d,{},micros(),connectedStatus,GameInputDeviceNoStatus});
            }
        } // never publish topology from an incomplete inventory
        // Read latest values rather than trusting only the delta list. This
        // recovers the latest observation after an incomplete scan.
        std::vector<Snapshot> changes;
        for(const auto& item:devices){
            std::optional<Snapshot> sample;
            const auto lease=item.second->lease();
            if(item.second->kbm()){
                // 1.8: keyboard/mouse devices are owned by their provider.
                if(kbm)if(auto k=kbm->latest(item.first)){sample=k->first;kmNow[item.first]=k->second;}
            }else if(item.second->joystick()){
                // Joystick devices are owned by the joystick provider, not the session.
                if(joysticks)if(auto j=joysticks->latest(item.first)){sample=j->first;joyNow[item.first]=j->second;}
            }else if(complete){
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
            if(prev==latest.end()||prev->second->source().order!=sample->order||
                (motionWanted&&prev->second->motion()!=motionFor(item.first)))changes.push_back(*sample);
        }
        const auto observedAt=micros();
        for(const auto& item:devices){
            const auto diagnostic=item.second->diagnoseObservation(observedAt);
            if(diagnostic.notice!=unified::ObservationNotice::none)notices.emplace_back(item.first,diagnostic);
        }
        std::sort(changes.begin(),changes.end(),[](const Snapshot& a,const Snapshot& b){return a.order<b.order;});
        for(const auto& s:changes){
            const auto& d=devices.at(s.epoch);
            auto previous=latest.find(s.epoch);
            const auto timestamp=previous==latest.end()?s.timestamp:std::max(s.timestamp,previous->second->snapshot().timestamp);
            const auto joy=joyNow.find(s.epoch);
            const auto km=kmNow.find(s.epoch);
            auto reading=publish(d,s,timestamp,motionFor(s.epoch),joy==joyNow.end()?unified::JoystickState{}:joy->second,
                km==kmNow.end()?unified::kbm::State{}:km->second);
            if(reading->motion().kinds)++extrasStats.motionReadings;
            latest[s.epoch]=reading;
            if(history.append(reading->snapshot(),reading))events.push_back({d,reading,reading->snapshot().timestamp,connectedStatus,connectedStatus});
        }
        // 1.3: on a focus transition, present the rest state (or restore the
        // real latest state) as a genuine new reading for every device whose
        // current reading does not already match, so no button stays held.
        if(focusChange!=unified::FocusChange::none){
            const auto now=micros();
            for(auto& item:latest){
                const auto& d=devices.at(item.first);
                const auto& current=item.second->snapshot();
                if(d->kbm()){
                    const auto wantedKm=focus.suppressed()?unified::kbm::rest(item.second->kmSource()):item.second->kmSource();
                    if(item.second->km()==wantedKm)continue;
                }else if(const auto* j=d->joystick()){
                    const auto wantedJoy=focus.suppressed()?unified::restState(j->layout,j->wheel):item.second->joySource();
                    if(item.second->joy()==wantedJoy)continue;
                }else{
                    const State wanted=focus.suppressed()?State{}:item.second->source().state;
                    if(gi_sdl::equal(current.state,wanted))continue;
                }
                auto reading=publish(d,item.second->source(),std::max(now,current.timestamp),motionFor(item.first),item.second->joySource(),item.second->kmSource());
                item.second=reading;
                if(history.append(reading->snapshot(),reading))events.push_back({d,reading,reading->snapshot().timestamp,connectedStatus,connectedStatus});
            }
        }
        state.markFrame((complete||!readable.empty())?micros():0);
        });
        // 1.5: system button edges and battery, on the owner after the commit.
        {
            const auto& view=state.ownerView();
            for(const auto& item:view.devices){
                const auto sample=extrasNow.find(item.first);
                if(sample==extrasNow.end())continue;
                // Like every other input, system buttons rest while focus-suppressed.
                if(const auto edge=systemButtons.update(item.first,focus.suppressed()?0u:sample->second.system)){
                    ++extrasStats.systemEdges;
                    Event e{item.second,{},micros(),connectedStatus,connectedStatus};
                    e.systemEvent=true;e.system=edge->current;e.systemPrevious=edge->previous;
                    events.push_back(std::move(e));
                }
                if(sample->second.batteryKnown&&item.second->setBattery(sample->second.battery))++extrasStats.batteryUpdates;
            }
            unsigned guide=0,battery=0,sensors=0;
            for(const auto& item:view.devices){
                const auto& caps=item.second->caps();
                guide+=caps.system!=0;battery+=caps.battery;sensors+=caps.sensors!=0;
            }
            extrasStats.guideDevices=guide;extrasStats.batteryDevices=battery;extrasStats.sensorDevices=sensors;
        }
        // Trace rare diagnostic transitions outside the published-state lock.
        for(const auto& t:topology){
            if(diagnosticsEnabled){if(t.connect)++metrics.connects;else ++metrics.disconnects;}
            if(t.connect)trace("connect id=%u epoch=%llu VID=%04x PID=%04x rumble=%u trigger=%u",t.id,static_cast<unsigned long long>(t.epoch),t.vendor,t.product,t.rumble,t.trigger);
            else trace("disconnect epoch=%llu",static_cast<unsigned long long>(t.epoch));
        }
        for(const auto& item:notices)trace("observation %s epoch=%llu uncertain_ms=%llu",
            item.second.notice==unified::ObservationNotice::recovered?"recovered":"unavailable",
            static_cast<unsigned long long>(item.first),static_cast<unsigned long long>(item.second.durationUs/1000u));
        // 1.3: haptics are disabled while focus-suppressed (Microsoft focus
        // model). Entering the background queues an explicit stop per device;
        // while suppressed, queued starts and Held credits are discarded and
        // only stops reach the backend. Nothing is replayed on return: the
        // game's next request (Pulse) drives the motors again.
        // Force feedback focus/retirement is applied earlier, before joystick poll output.
        if(gameMode&&focus.suppressed()){
            state.locked([&](Data& d){
                if(focusChange==unified::FocusChange::entered)for(const auto& item:d.devices){
                    if(item.second->joystick()||item.second->kbm())continue; // no rumble motors: force feedback is stopped separately
                    const PendingMotor stop{item.second->lease(),Motors{},0,micros()};
                    if(heldEnabled){d.extra.heldStops[item.first]=stop;d.extra.motors.erase(item.first);}
                    else d.extra.motors[item.first]=stop;
                }
                for(auto it=d.extra.motors.begin();it!=d.extra.motors.end();){
                    const auto& m=it->second;
                    if(m.duration&&(m.value.low||m.value.high||m.value.left||m.value.right)){
                        if(diagnosticsEnabled)++metrics.outputDenied;
                        it=d.extra.motors.erase(it);
                    }else ++it;
                }
                d.extra.credits.clear();
            });
        }
        // Game callbacks run after releasing the published-state lock.
        // Drain coalesced motor requests on owner, outside that lock.
        if(gameMode){
            if(heldEnabled)drainHeld();
            else {
            std::map<uint64_t,PendingMotor> output;
            state.locked([&](Data& d){output.swap(d.extra.motors);});
            // Drain explicit stops before starts across all active leases.
            // A failed stop makes the backend reject subsequent starts.
            for(bool startPass:{false,true})for(const auto& item:output){
                const auto& m=item.second;
                const bool start=m.duration&&(m.value.low||m.value.high||m.value.left||m.value.right);
                if(start!=startPass)continue;
                if(start&&micros()-m.issued>100000u){if(diagnosticsEnabled)++metrics.outputExpired;continue;}
                const auto result=session->output(m.lease,m.value,m.duration);
                if(diagnosticsEnabled){++metrics.outputDrained;if(result.access!=Access::ok)++metrics.outputRejected;
                    if(result.result.main==Output::error||result.result.trigger==Output::error)++metrics.outputErrors;}
                if(result.access!=Access::ok)trace("rumble rejected access=%u",static_cast<unsigned>(result.access));
            }
            }
            if(diagnosticsEnabled&&micros()-lastReport>=reportIntervalUs){
                lastReport=micros();
                reportHeartbeat();
            }
        }
        for(const auto& event:events)if(!callbacks.deliver(event))callbackOk=false;
        return complete&&callbackOk?S_OK:E_FAIL;
    }
    // 1.5: readings are filtered by input kind (gamepad, controller, wheel...).
    static auto kindFilter(uint32_t kind) noexcept {
        return [kind](const std::shared_ptr<Reading>& r){return (r->kinds()&kind)!=0;};
    }
    HRESULT getCurrent(Data& d,IGameInputDevice* device,IGameInputReading** out,uint32_t kind=unified::input_kind::gamepad) {
        const auto epoch=epochFor(d,device);
        if(epoch==unified::unknownEpoch)return GAMEINPUT_E_DEVICE_DISCONNECTED;
        const auto* found=unified::selectCurrent(d,epoch,kindFilter(kind));
        if(!found)return GAMEINPUT_E_READING_NOT_FOUND;
        Reading* result=found->get();
        if(heldEnabled){
            // Exact actually returned device, even for an unfiltered reading.
            // Credit collection is under readDispatch's published-state lock.
            const auto id=result->snapshot().epoch;
            const auto deviceIt=d.devices.find(id);
            if(deviceIt!=d.devices.end())d.extra.credits[id]={deviceIt->second->lease(),micros()};
        }
        result->AddRef();*out=result;return S_OK;
    }
    HRESULT adjacent(Data& d,IGameInputReading* reference,IGameInputDevice* device,bool next,IGameInputReading** out,uint32_t kind=unified::input_kind::gamepad) {
        if(!reference)return E_INVALIDARG;
        const auto epoch=epochFor(d,device,true);
        if(epoch==unified::unknownEpoch)return GAMEINPUT_E_DEVICE_NOT_FOUND;
        const auto result=unified::selectAdjacent(d,reference,epoch,next,gameTrace.load()!=nullptr,
            [](const auto& value){return static_cast<IGameInputReading*>(value.get());},kindFilter(kind));
        if(result.value){(*result.value)->AddRef();*out=result.value->get();return S_OK;}
        return unified::adjacentNoReading(result.reason)?GAMEINPUT_E_READING_NOT_FOUND:GAMEINPUT_E_REFERENCE_READING_TOO_OLD;
    }
    HRESULT temporal(Data& d,uint64_t timestamp,IGameInputDevice* device,IGameInputReading** out) {
        if(!device)return E_INVALIDARG;
        const auto epoch=epochFor(d,device,true);
        if(epoch==unified::unknownEpoch)return GAMEINPUT_E_DEVICE_NOT_FOUND;
        if(timestamp>micros())return GAMEINPUT_E_TIMESTAMP_OUT_OF_RANGE;
        const auto* found=unified::selectTemporal(d,timestamp,epoch);
        if(!found)return GAMEINPUT_E_READING_NOT_FOUND;
        (*found)->AddRef();*out=found->get();return S_OK;
    }
    template<class M=ModernV1> HRESULT addReading(const Callbacks::Scope& scope,IGameInputDevice* device,GameInputKind kind,
        float threshold,void* context,GameInputReadingCallback legacy,typename M::ReadingCallback modern,GameInputCallbackToken* token) {
        if(token)*token=0;
        if(!legacy&&!modern)return E_INVALIDARG;
        // 1.2: accepted instead of E_NOTIMPL. A kind without Gamepad registers
        // a callback that never fires (this runtime only publishes gamepads);
        // a nonzero analogThreshold is honoured by ReadingThresholdFilter.
        // Both still count as evidence of a reduced/partial surface.
        // 1.5: any supported kind (gamepad, controller, wheel, sticks); the
        // analog threshold applies to gamepad readings only.
        const uint32_t wanted=static_cast<uint32_t>(kind)&inputKinds;
        const bool gamepad=(wanted&unified::input_kind::gamepad)!=0;
        const float analog=unified::readingThreshold(threshold);
        if((!gamepad&&!(wanted&kbmKinds))||analog>0.0f)gap(unified::ApiGap::v0_reading_callback_threshold);
        if(!owns())return RPC_E_WRONG_THREAD;
        if(refreshing||callbacks.busy())return HRESULT_FROM_WIN32(ERROR_BUSY);
        auto hr=refresh();if(FAILED(hr))return hr;
        const auto epoch=epochFor(state.ownerView(),device);if(epoch==unified::unknownEpoch)return GAMEINPUT_E_DEVICE_NOT_FOUND;
        bool quotaWarning=false;
        auto filter=std::make_shared<unified::ReadingThresholdFilter<State>>(analog);
        const auto id=callbacks.add(scope,[epoch,wanted,filter,context,legacy,modern](uint64_t t,const Event& event){
            if(!wanted||(epoch&&event.device->lease().connection.epoch!=epoch))return;
            if(!event.reading){
                // Topology event: forget the reference state of a retired generation.
                if(filter->active()&&!(event.current&GameInputDeviceConnected))filter->forget(event.device->lease().connection.epoch);
                return;
            }
            const auto readingKinds=event.reading->kinds();
            if(!(readingKinds&wanted))return;
            const auto& snapshot=event.reading->snapshot();
            if((readingKinds&unified::input_kind::gamepad)&&!filter->admit(snapshot.epoch,snapshot.state))return;
            if(legacy)legacy(t,context,event.reading.get(),false);
            else {Ref<typename M::Reading> r;if(SUCCEEDED(as(event.reading.get(),&r.p)))modern(t,context,r.p);}
        },&quotaWarning);
        if(!id){
            if(quotaWarning)trace("callback quota reached; stop does not unregister a token");
            return HRESULT_FROM_WIN32(ERROR_TOO_MANY_CMDS);
        }
        if(token)*token=id;
        if(gameMode)trace("reading callback registered token=%llu gamepad=%u analog_threshold=%.3f kinds=0x%x",static_cast<unsigned long long>(id),static_cast<unsigned>(gamepad),static_cast<double>(analog),static_cast<unsigned>(wanted));
        return S_OK;
    }
    template<class M=ModernV1> HRESULT addDevice(const Callbacks::Scope& scope,IGameInputDevice* device,GameInputKind kind,
        GameInputDeviceStatus filter,GameInputEnumerationKind enumeration,void* context,
        GameInputDeviceCallback legacy,typename M::DeviceCallback modern,GameInputCallbackToken* token) {
        if(token)*token=0;
        if((!legacy&&!modern)||!filter)return E_INVALIDARG;
        // 1.2: a kind without Gamepad is accepted (as the Microsoft runtime
        // does when no such device exists) and simply never reports a device.
        const uint32_t wanted=static_cast<uint32_t>(kind)&inputKinds;
        const bool gamepad=(wanted&unified::input_kind::gamepad)!=0;
        if(!gamepad&&!(wanted&kbmKinds))gap(unified::ApiGap::v0_device_callback_non_gamepad);
        if(enumeration!=GameInputBlockingEnumeration&&enumeration!=GameInputNoEnumeration&&enumeration!=GameInputAsyncEnumeration)return E_INVALIDARG;
        if(!owns())return RPC_E_WRONG_THREAD;
        if(refreshing||callbacks.busy())return HRESULT_FROM_WIN32(ERROR_BUSY);
        auto hr=refresh();if(FAILED(hr))return hr;
        const auto epoch=epochFor(state.ownerView(),device);if(epoch==unified::unknownEpoch)return GAMEINPUT_E_DEVICE_NOT_FOUND;
        bool quotaWarning=false;
        const auto id=callbacks.add(scope,[epoch,wanted,filter,context,legacy,modern](uint64_t t,const Event& event){
            if(!wanted||event.reading||event.systemEvent||(epoch&&event.device->lease().connection.epoch!=epoch))return;
            if(!(event.device->kinds()&wanted))return;
            if(!(filter&(event.current^event.previous)))return;
            if(legacy)legacy(t,context,event.device.get(),event.timestamp,event.current,event.previous);
            else{
                Ref<typename M::Device> d;
                auto status=[](GameInputDeviceStatus s){return s&GameInputDeviceConnected?gi1::GameInputDeviceConnected:gi1::GameInputDeviceNoStatus;};
                if(SUCCEEDED(as(event.device.get(),&d.p)))modern(t,context,d.p,event.timestamp,status(event.current),status(event.previous));
            }
        },&quotaWarning);
        if(!id){
            if(quotaWarning)trace("callback quota reached; stop does not unregister a token");
            return HRESULT_FROM_WIN32(ERROR_TOO_MANY_CMDS);
        }
        if(wanted&&enumeration==GameInputAsyncEnumeration){
            try{
                std::vector<Event> initial;
                for(const auto& item:state.ownerView().devices)initial.push_back({item.second,{},micros(),connectedStatus,GameInputDeviceNoStatus});
                deferredEnumeration.emplace(id,std::move(initial));
            }catch(...){callbacks.remove(scope,id);throw;}
        }
        if(token)*token=id;
        if(gameMode)trace("device callback registered token=%llu enumeration=%u gamepad=%u kinds=0x%x",static_cast<unsigned long long>(id),static_cast<unsigned>(enumeration),static_cast<unsigned>(gamepad),static_cast<unsigned>(wanted));
        if(wanted&&enumeration==GameInputBlockingEnumeration){
            for(const auto& item:state.ownerView().devices)if(!callbacks.enumerate(id,{item.second,{},micros(),connectedStatus,GameInputDeviceNoStatus})){
                callbacks.remove(scope,id);if(token)*token=0;return E_FAIL;
            }
        }
        return S_OK;
    }
    // 1.5: Guide (v0) and system-button (v1/v2) callbacks fire on Guide/Share
    // edges sampled by the owner (XInputGetStateEx or SDL3), filtered by the
    // requested buttons. A device without a readable Guide/Share still accepts
    // the registration (real token, never fires), as in 1.2.
    template<class M=ModernV1> HRESULT addSystem(const Callbacks::Scope& scope,IGameInputDevice* device,uint32_t filter,void* context,
        GameInputGuideButtonCallback legacy,typename M::SystemCallback modern,const char* kind,GameInputCallbackToken* token) {
        if(token)*token=0;
        if(!legacy&&!modern)return E_INVALIDARG;
        if(!owns())return RPC_E_WRONG_THREAD;
        if(refreshing||callbacks.busy())return HRESULT_FROM_WIN32(ERROR_BUSY);
        auto hr=refresh();if(FAILED(hr))return hr;
        const auto epoch=epochFor(state.ownerView(),device);
        if(epoch==unified::unknownEpoch)return GAMEINPUT_E_DEVICE_NOT_FOUND;
        bool quotaWarning=false;
        const auto id=callbacks.add(scope,[epoch,filter,context,legacy,modern](uint64_t t,const Event& event){
            if(!event.systemEvent||(epoch&&event.device->lease().connection.epoch!=epoch))return;
            if(!((event.system^event.systemPrevious)&filter))return;
            if(legacy)legacy(t,context,event.device.get(),event.timestamp,(event.system&unified::system_button::guide)!=0);
            else{
                Ref<typename M::Device> d;
                if(SUCCEEDED(as(event.device.get(),&d.p)))modern(t,context,d.p,event.timestamp,
                    static_cast<gi1::GameInputSystemButtons>(event.system),static_cast<gi1::GameInputSystemButtons>(event.systemPrevious));
            }
        },&quotaWarning);
        if(!id){
            if(quotaWarning)trace("callback quota reached; stop does not unregister a token");
            return HRESULT_FROM_WIN32(ERROR_TOO_MANY_CMDS);
        }
        if(token)*token=id;
        if(gameMode)trace("%s callback registered token=%llu filter=0x%x",kind,static_cast<unsigned long long>(id),static_cast<unsigned>(filter));
        return S_OK;
    }
    HRESULT findDevice(Data& d,const APP_LOCAL_DEVICE_ID* id,IGameInputDevice** out) {
        for(const auto& item:d.devices)if(!std::memcmp(id,&item.second->GetDeviceInfo()->deviceId,sizeof(*id))){
            item.second->AddRef();*out=item.second.get();return S_OK;
        }
        return GAMEINPUT_E_DEVICE_NOT_FOUND;
    }
    HRESULT queueMotor(Lease lease,Motors value,uint32_t duration) {
        return state.locked([&](Data& d)->HRESULT{
            if(state.closed()||!d.devices.count(lease.connection.epoch)){if(diagnosticsEnabled)++metrics.outputDenied;return GAMEINPUT_E_DEVICE_DISCONNECTED;}
            if(diagnosticsEnabled){++metrics.outputQueued;if(d.extra.motors.count(lease.connection.epoch)||d.extra.heldStops.count(lease.connection.epoch))++metrics.outputCoalesced;}
            // Last value per generation, maximum number of active pads. No
            // stale queued starts: worker checks age and session lease again.
            const PendingMotor request{lease,value,duration,micros()};
            if(heldEnabled&&(!duration||!(value.low||value.high||value.left||value.right))){
                d.extra.heldStops[lease.connection.epoch]=request;
                d.extra.motors.erase(lease.connection.epoch);
                d.extra.credits.erase(lease.connection.epoch);
            }else d.extra.motors[lease.connection.epoch]=request;
            return S_OK;
        });
    }
    HRESULT rumble(Lease lease,Motors value,uint32_t duration) {
        if(state.closed())return GAMEINPUT_E_DEVICE_DISCONNECTED;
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
        if(state.closed())return S_FALSE;
        state.close();
        reportHeartbeat(true);
        const auto result=session->close();
        callbacks.clear();deferredEnumeration.clear();
        state.locked([](Data& d){
            for(auto& item:d.devices)item.second->disconnect();
            d.latest.clear();d.readable.clear();d.history.clear();d.devices.clear();
            d.extra.motors.clear();d.extra.heldStops.clear();d.extra.credits.clear();
        });
        if(result!=Access::ok&&port)port->stopOutputs(); // best-effort retry on owner
        reportXInput(true);
        joysticks.reset(); // closes SDL joysticks before the SDL backend goes away
        kbm.reset();       // 1.8: removes its raw input registrations and window (owner thread)
        session.reset();port.reset();hybridPort=nullptr;xPort.reset();sdlPort.reset();backend.reset();xtransport.reset();
        if(gameMode)trace("explicit shutdown completed");
        return result==Access::ok?S_OK:E_FAIL;
    }
};
template<class F> HRESULT guarded(F&& f) noexcept {
    try{return f();}catch(const std::bad_alloc&){return E_OUTOFMEMORY;}catch(...){return E_FAIL;}
}
void Device::SetRumbleState(const GameInputRumbleParams* p) noexcept {
    if(caps_.joystick||caps_.kbm)return; // 1.5: joysticks report no rumble motors (force feedback is separate); 1.8: nor keyboard/mouse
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

// 1.5: IGameInputForceFeedbackEffect played on an SDL3 haptic device (wheels
// and other joysticks). SDL calls run on the owner thread through dispatch().
template<class P> unified::ffb::Params toFfbParams(const P& in) noexcept {
    using unified::ffb::Kind;
    unified::ffb::Params p;p.kind=static_cast<Kind>(static_cast<uint32_t>(in.kind));
    const auto envelope=[&](const auto& e){p.envelope={e.attackDuration,e.sustainDuration,e.releaseDuration,
        e.attackGain,e.sustainGain,e.releaseGain,e.playCount,e.repeatDelay};};
    const auto magnitude=[](const auto& m){return unified::ffb::Magnitude{m.linearX,m.linearY,m.linearZ,m.angularX,m.angularY,m.angularZ,m.normal};};
    const auto periodic=[&](const auto& w){envelope(w.envelope);p.magnitude=magnitude(w.magnitude);p.frequency=w.frequency;p.phase=w.phase;p.bias=w.bias;};
    const auto condition=[&](const auto& c){p.magnitude=magnitude(c.magnitude);p.positiveCoefficient=c.positiveCoefficient;
        p.negativeCoefficient=c.negativeCoefficient;p.maxPositiveMagnitude=c.maxPositiveMagnitude;p.maxNegativeMagnitude=c.maxNegativeMagnitude;
        p.deadZone=c.deadZone;p.conditionBias=c.bias;};
    switch(p.kind){
    case Kind::constant:envelope(in.data.constant.envelope);p.magnitude=magnitude(in.data.constant.magnitude);break;
    case Kind::ramp:envelope(in.data.ramp.envelope);p.magnitude=magnitude(in.data.ramp.startMagnitude);p.end=magnitude(in.data.ramp.endMagnitude);break;
    case Kind::sine:periodic(in.data.sineWave);break;
    case Kind::square:periodic(in.data.squareWave);break;
    case Kind::triangle:periodic(in.data.triangleWave);break;
    case Kind::sawtoothUp:periodic(in.data.sawtoothUpWave);break;
    case Kind::sawtoothDown:periodic(in.data.sawtoothDownWave);break;
    case Kind::spring:condition(in.data.spring);break;
    case Kind::friction:condition(in.data.friction);break;
    case Kind::damper:condition(in.data.damper);break;
    case Kind::inertia:condition(in.data.inertia);break;
    default:break;
    }
    return p;
}
static_assert(sizeof(::GameInputForceFeedbackParams)==sizeof(gi1::GameInputForceFeedbackParams),"force feedback parameters layout");
constexpr HRESULT feedbackNotSupported=static_cast<HRESULT>(0x838a0007L);        // GAMEINPUT_E_FEEDBACK_NOT_SUPPORTED
constexpr HRESULT feedbackNoResources=static_cast<HRESULT>(0x838a0006L);         // GAMEINPUT_E_INSUFFICIENT_FORCE_FEEDBACK_RESOURCES
class EffectV1 final : public View<::IGameInputForceFeedbackEffect,gi1::IGameInputForceFeedbackEffect> {
public:
    explicit EffectV1(::IGameInputForceFeedbackEffect& owner):View(owner){}
    void STDMETHODCALLTYPE GetDevice(gi1::IGameInputDevice** x) noexcept override{
        if(!x)return;*x=nullptr;Ref<::IGameInputDevice> d;owner_.GetDevice(&d.p);if(d.p)as(d.p,x);
    }
    uint32_t STDMETHODCALLTYPE GetMotorIndex() noexcept override{return owner_.GetMotorIndex();}
    float STDMETHODCALLTYPE GetGain() noexcept override{return owner_.GetGain();}
    void STDMETHODCALLTYPE SetGain(float g) noexcept override{owner_.SetGain(g);}
    void STDMETHODCALLTYPE GetParams(gi1::GameInputForceFeedbackParams* p) noexcept override{owner_.GetParams(reinterpret_cast<::GameInputForceFeedbackParams*>(p));}
    bool STDMETHODCALLTYPE SetParams(const gi1::GameInputForceFeedbackParams* p) noexcept override{return owner_.SetParams(reinterpret_cast<const ::GameInputForceFeedbackParams*>(p));}
    gi1::GameInputFeedbackEffectState STDMETHODCALLTYPE GetState() noexcept override{return static_cast<gi1::GameInputFeedbackEffectState>(owner_.GetState());}
    void STDMETHODCALLTYPE SetState(gi1::GameInputFeedbackEffectState s) noexcept override{owner_.SetState(static_cast<::GameInputFeedbackEffectState>(s));}
};
class EffectV2 final : public View<::IGameInputForceFeedbackEffect,gi2::IGameInputForceFeedbackEffect> {
public:
    explicit EffectV2(::IGameInputForceFeedbackEffect& owner):View(owner){}
    void STDMETHODCALLTYPE GetDevice(gi2::IGameInputDevice** x) noexcept override{
        if(!x)return;*x=nullptr;Ref<::IGameInputDevice> d;owner_.GetDevice(&d.p);if(d.p)as(d.p,x);
    }
    uint32_t STDMETHODCALLTYPE GetMotorIndex() noexcept override{return owner_.GetMotorIndex();}
    float STDMETHODCALLTYPE GetGain() noexcept override{return owner_.GetGain();}
    void STDMETHODCALLTYPE SetGain(float g) noexcept override{owner_.SetGain(g);}
    void STDMETHODCALLTYPE GetParams(gi1::GameInputForceFeedbackParams* p) noexcept override{owner_.GetParams(reinterpret_cast<::GameInputForceFeedbackParams*>(p));}
    bool STDMETHODCALLTYPE SetParams(const gi1::GameInputForceFeedbackParams* p) noexcept override{return owner_.SetParams(reinterpret_cast<const ::GameInputForceFeedbackParams*>(p));}
    gi1::GameInputFeedbackEffectState STDMETHODCALLTYPE GetState() noexcept override{return static_cast<gi1::GameInputFeedbackEffectState>(owner_.GetState());}
    void STDMETHODCALLTYPE SetState(gi1::GameInputFeedbackEffectState s) noexcept override{owner_.SetState(static_cast<::GameInputFeedbackEffectState>(s));}
};
class Effect final : public Counted<::IGameInputForceFeedbackEffect,Effect> {
    Runtime& runtime_;Device& device_;
    const uint32_t motor_;const uint64_t epoch_;const uint32_t axes_,kinds_;const int id_;
    std::mutex lock_;
    ::GameInputForceFeedbackParams raw_;
    float gain_=1.0f;
    const std::shared_ptr<unified::ffb::EffectStatus> status_;
    EffectV1 v1_;EffectV2 v2_;
    template<class F> bool owner(F&& f) noexcept {
        return guarded([&]()->HRESULT{return runtime_.dispatch([&]()->HRESULT{return runtime_.joysticks&&f(*runtime_.joysticks)?S_OK:E_FAIL;},true);})==S_OK;
    }
public:
    Effect(Runtime& r,Device& d,uint32_t motor,uint64_t epoch,uint32_t axes,uint32_t kinds,int id,const ::GameInputForceFeedbackParams& raw,std::shared_ptr<unified::ffb::EffectStatus> published)
        :runtime_(r),device_(d),motor_(motor),epoch_(epoch),axes_(axes),kinds_(kinds),id_(id),raw_(raw),status_(std::move(published)),v1_(*this),v2_(*this){device_.AddRef();}
    ~Effect(){
        const int id=id_;const auto epoch=epoch_;
        owner([&](JoystickProvider& j){j.destroyEffect(epoch,id);return true;});
        device_.Release();
    }
    Effect(const Effect&)=delete;Effect& operator=(const Effect&)=delete;
    ::IGameInputForceFeedbackEffect* v0() noexcept{return this;}
    gi1::IGameInputForceFeedbackEffect* v1() noexcept{return &v1_;}
    gi2::IGameInputForceFeedbackEffect* v2() noexcept{return &v2_;}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out) noexcept override{
        return query<::IGameInputForceFeedbackEffect,gi1::IGameInputForceFeedbackEffect,gi2::IGameInputForceFeedbackEffect>(this,&v1_,&v2_,id,out);
    }
    void STDMETHODCALLTYPE GetDevice(IGameInputDevice** x) noexcept override{if(x){device_.AddRef();*x=&device_;}}
    uint32_t STDMETHODCALLTYPE GetMotorIndex() noexcept override{return motor_;}
    float STDMETHODCALLTYPE GetGain() noexcept override{std::lock_guard<std::mutex> g(lock_);return gain_;}
    void STDMETHODCALLTYPE SetGain(float gain) noexcept override{
        // Updates are serialized on owner. A validated deferred update is
        // accepted logically; native application occurs at an allowed start.
        // Never hold the effect mutex across dispatch.
        const float requestedGain=unified::ffb::clampf(gain,0.0f,1.0f);
        owner([&](JoystickProvider& j){
            unified::ffb::Spec proposed;
            {std::lock_guard<std::mutex> g(lock_);proposed=unified::ffb::toSpec(toFfbParams(raw_),requestedGain,axes_);}
            if(!j.updateEffect(epoch_,id_,proposed,axes_))return false;
            {std::lock_guard<std::mutex> g(lock_);gain_=requestedGain;}
            return true;
        });
    }
    void STDMETHODCALLTYPE GetParams(GameInputForceFeedbackParams* p) noexcept override{if(p){std::lock_guard<std::mutex> g(lock_);*p=raw_;}}
    bool STDMETHODCALLTYPE SetParams(const GameInputForceFeedbackParams* p) noexcept override{
        if(!p)return false;
        const auto requested=*p;
        const auto params=toFfbParams(requested);
        if(!unified::ffb::supported(kinds_,params.kind)||!unified::ffb::supportsTiming(params))return false;
        return owner([&](JoystickProvider& j){
            unified::ffb::Spec proposed;
            {
                std::lock_guard<std::mutex> g(lock_);
                if(static_cast<uint32_t>(requested.kind)!=static_cast<uint32_t>(raw_.kind))return false;
                proposed=unified::ffb::toSpec(params,gain_,axes_);
            }
            if(!j.updateEffect(epoch_,id_,proposed,axes_))return false;
            {std::lock_guard<std::mutex> g(lock_);raw_=requested;}
            return true;
        });
    }
    GameInputFeedbackEffectState STDMETHODCALLTYPE GetState() noexcept override{
        // Read a committed, generation-bound logical state without waiting for
        // the owner (which may be delivering a game callback).
        return static_cast<GameInputFeedbackEffectState>(status_->state.load(std::memory_order_acquire));
    }
    void STDMETHODCALLTYPE SetState(GameInputFeedbackEffectState requested) noexcept override{
        const auto wanted=static_cast<unified::ffb::State>(static_cast<int32_t>(requested));
        if(wanted==unified::ffb::State::running){
            owner([&](JoystickProvider& j){return j.runEffect(epoch_,id_);});
        }else if(wanted==unified::ffb::State::stopped||wanted==unified::ffb::State::paused){
            owner([&](JoystickProvider& j){return j.stopEffect(epoch_,id_,wanted);});
        }
    }

};
template<class Out> HRESULT createEffect(Runtime& runtime,Device& device,uint32_t motor,const ::GameInputForceFeedbackParams* params,Out** out) {
    if(!out)return E_POINTER;*out=nullptr;
    if(!device.hasMotor(motor)){gap(unified::ApiGap::device_force_feedback);return params?E_NOTIMPL:E_INVALIDARG;}
    if(!params)return E_INVALIDARG;
    const auto* profile=device.joystick();
    const auto p=toFfbParams(*params);
    if(!unified::ffb::supported(profile->ffbKinds,p.kind)||!unified::ffb::supportsTiming(p))return feedbackNotSupported;
    const auto spec=unified::ffb::toSpec(p,1.0f,profile->ffbAxes);
    const auto epoch=device.lease().connection.epoch;const auto axes=profile->ffbAxes;
    int id=-1;std::shared_ptr<unified::ffb::EffectStatus> published;
    const auto hr=runtime.dispatch([&]()->HRESULT{
        if(!runtime.joysticks)return E_FAIL;
        id=runtime.joysticks->createEffect(epoch,spec,axes,published);
        return id>=0?S_OK:feedbackNoResources;
    });
    static std::atomic<unsigned> reports{0};
    if(++reports<=16)trace("ffb effect created epoch=%llu kind=%u sdl_id=%d hr=%08lx",static_cast<unsigned long long>(epoch),
        static_cast<unsigned>(p.kind),id,static_cast<unsigned long>(hr));
    if(FAILED(hr))return hr;
    auto* effect=new(std::nothrow) Effect(runtime,device,motor,epoch,axes,profile->ffbKinds,id,*params,std::move(published));
    if(!effect){runtime.dispatch([&]()->HRESULT{if(runtime.joysticks)runtime.joysticks->destroyEffect(epoch,id);return S_OK;});return E_OUTOFMEMORY;}
    if constexpr(std::is_same_v<Out,::IGameInputForceFeedbackEffect>)*out=effect->v0();
    else if constexpr(std::is_same_v<Out,gi1::IGameInputForceFeedbackEffect>)*out=effect->v1();
    else *out=effect->v2();
    return S_OK; // the creation reference is handed to the caller
}
HRESULT STDMETHODCALLTYPE Device::CreateForceFeedbackEffect(uint32_t motor,const GameInputForceFeedbackParams* params,IGameInputForceFeedbackEffect** x) noexcept {
    return guarded([&]{return createEffect(runtime_,*this,motor,params,x);});
}
void STDMETHODCALLTYPE Device::SetForceFeedbackMotorGain(uint32_t motor,float gain) noexcept {
    if(!hasMotor(motor)){gap(unified::ApiGap::device_force_feedback);return;}
    const auto epoch=lease_.connection.epoch;
    guarded([&]{return runtime_.dispatch([&]()->HRESULT{return runtime_.joysticks&&runtime_.joysticks->setGain(epoch,gain)?S_OK:E_FAIL;});});
}
HRESULT STDMETHODCALLTYPE DeviceV1::CreateForceFeedbackEffect(uint32_t motor,const gi1::GameInputForceFeedbackParams* params,gi1::IGameInputForceFeedbackEffect** x) noexcept {
    auto& device=static_cast<Device&>(owner_);
    return guarded([&]{return createEffect(device.runtime(),device,motor,reinterpret_cast<const ::GameInputForceFeedbackParams*>(params),x);});
}
HRESULT STDMETHODCALLTYPE DeviceV2::CreateForceFeedbackEffect(uint32_t motor,const gi1::GameInputForceFeedbackParams* params,gi2::IGameInputForceFeedbackEffect** x) noexcept {
    auto& device=static_cast<Device&>(owner_);
    return guarded([&]{return createEffect(device.runtime(),device,motor,reinterpret_cast<const ::GameInputForceFeedbackParams*>(params),x);});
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
    HRESULT STDMETHODCALLTYPE RegisterSystemButtonCallback(gi1::IGameInputDevice* device,gi1::GameInputSystemButtons filter,void* context,gi1::GameInputSystemButtonCallback cb,gi1::GameInputCallbackToken* t) noexcept override{
        // 1.5: fires on Guide/Share edges matching the filter.
        if(t)*t=0;Ref<::IGameInputDevice> d;
        if(device&&FAILED(as(device,&d.p)))return GAMEINPUT_E_DEVICE_NOT_FOUND;
        return guarded([&]{if(runtime_.gameMode&&runtime_.callbacks.busy())return HRESULT_FROM_WIN32(ERROR_BUSY);return runtime_.dispatch([&]{return runtime_.addSystem<ModernV1>(scope_,d.p,static_cast<uint32_t>(filter),context,nullptr,cb,"system button",t);});});
    }
    HRESULT STDMETHODCALLTYPE RegisterKeyboardLayoutCallback(gi1::IGameInputDevice*,void*,gi1::GameInputKeyboardLayoutCallback,gi1::GameInputCallbackToken* t) noexcept override{gap(unified::ApiGap::v1_keyboard_layout_callback);return tokenUnsupported(t);}
    void STDMETHODCALLTYPE StopCallback(gi1::GameInputCallbackToken t) noexcept override{owner_.StopCallback(t);}
    bool STDMETHODCALLTYPE UnregisterCallback(gi1::GameInputCallbackToken t) noexcept override{return runtime_.callbacks.removeWait(scope_,t,{[](std::uint64_t token,std::uint64_t ms,void*) noexcept {
        trace("callback unregister waiting token=%llu elapsed_ms=%llu",static_cast<unsigned long long>(token),static_cast<unsigned long long>(ms));
    }});}
    HRESULT STDMETHODCALLTYPE CreateDispatcher(gi1::IGameInputDispatcher** x) noexcept override{return createDispatcher(x,unified::DispatcherApi::v1);}
    HRESULT STDMETHODCALLTYPE FindDeviceFromId(const APP_LOCAL_DEVICE_ID* id,gi1::IGameInputDevice** x) noexcept override{
        if(!x)return E_POINTER;*x=nullptr;Ref<::IGameInputDevice> result;
        const auto hr=owner_.FindDeviceFromId(id,&result.p);return FAILED(hr)?hr:as(result.p,x);
    }
    HRESULT STDMETHODCALLTYPE FindDeviceFromPlatformString(LPCWSTR,gi1::IGameInputDevice** x) noexcept override{gap(unified::ApiGap::v1_find_device_from_platform_string);return unsupported(x);}
    void STDMETHODCALLTYPE SetFocusPolicy(gi1::GameInputFocusPolicy policy) noexcept override{runtime_.requestFocus(static_cast<uint32_t>(policy),"v1");}
};
// 1.4: API v2 view. Same contract as v1 (the v2 IGameInput adds no method);
// readings and devices are handed out through their v2 views.
class InputV2 final : public View<::IGameInput,gi2::IGameInput> {
    Runtime& runtime_;
    const Callbacks::Scope& scope_;
public:
    InputV2(::IGameInput& owner,Runtime& runtime,const Callbacks::Scope& scope):View(owner),runtime_(runtime),scope_(scope){}
    uint64_t STDMETHODCALLTYPE GetCurrentTimestamp() noexcept override{return owner_.GetCurrentTimestamp();}
    // 1.5: gamepad readings also carry the motion sensors once requested, so
    // GameInputKindSensors selects the same readings and starts sampling.
    static gi1::GameInputKind sensorsAsGamepad(gi1::GameInputKind kind) noexcept {
        if(!(static_cast<uint32_t>(kind)&gi2::kindSensors))return kind;
        requestSensors("v2_kind");
        return static_cast<gi1::GameInputKind>(static_cast<uint32_t>(kind)|static_cast<uint32_t>(gi1::GameInputKindGamepad));
    }
    HRESULT STDMETHODCALLTYPE GetCurrentReading(gi1::GameInputKind kind,gi2::IGameInputDevice* device,gi2::IGameInputReading** x) noexcept override{
        kind=sensorsAsGamepad(kind);
        if(!x)return E_POINTER;*x=nullptr;Ref<::IGameInputDevice> d;Ref<::IGameInputReading> reading;
        if(device&&FAILED(as(device,&d.p)))return GAMEINPUT_E_DEVICE_NOT_FOUND;
        const auto hr=owner_.GetCurrentReading(static_cast<GameInputKind>(kind),d.p,&reading.p);
        return FAILED(hr)?hr:as(reading.p,x);
    }
    HRESULT adjacent(gi2::IGameInputReading* ref,gi1::GameInputKind kind,gi2::IGameInputDevice* device,gi2::IGameInputReading** x,bool next) noexcept {
        kind=sensorsAsGamepad(kind);
        if(!x)return E_POINTER;*x=nullptr;
        Ref<::IGameInputReading> r,result;Ref<::IGameInputDevice> d;
        if(!ref||FAILED(as(ref,&r.p)))return E_INVALIDARG;
        if(device&&FAILED(as(device,&d.p)))return GAMEINPUT_E_DEVICE_NOT_FOUND;
        const auto hr=next?owner_.GetNextReading(r.p,static_cast<GameInputKind>(kind),d.p,&result.p):owner_.GetPreviousReading(r.p,static_cast<GameInputKind>(kind),d.p,&result.p);
        return FAILED(hr)?hr:as(result.p,x);
    }
    HRESULT STDMETHODCALLTYPE GetNextReading(gi2::IGameInputReading* r,gi1::GameInputKind kind,gi2::IGameInputDevice* d,gi2::IGameInputReading** x) noexcept override{return adjacent(r,kind,d,x,true);}
    HRESULT STDMETHODCALLTYPE GetPreviousReading(gi2::IGameInputReading* r,gi1::GameInputKind kind,gi2::IGameInputDevice* d,gi2::IGameInputReading** x) noexcept override{return adjacent(r,kind,d,x,false);}
    HRESULT STDMETHODCALLTYPE RegisterReadingCallback(gi2::IGameInputDevice* device,gi1::GameInputKind kind,void* context,gi2::GameInputReadingCallback cb,gi1::GameInputCallbackToken* t) noexcept override{
        kind=sensorsAsGamepad(kind);
        if(t)*t=0;Ref<::IGameInputDevice> d;
        if(device&&FAILED(as(device,&d.p)))return GAMEINPUT_E_DEVICE_NOT_FOUND;
        return guarded([&]{if(runtime_.gameMode&&runtime_.callbacks.busy())return HRESULT_FROM_WIN32(ERROR_BUSY);return runtime_.dispatch([&]{return runtime_.addReading<ModernV2>(scope_,d.p,static_cast<GameInputKind>(kind),0.0f,context,nullptr,cb,t);});});
    }
    HRESULT STDMETHODCALLTYPE RegisterDeviceCallback(gi2::IGameInputDevice* device,gi1::GameInputKind kind,gi1::GameInputDeviceStatus filter,gi1::GameInputEnumerationKind enumeration,void* context,gi2::GameInputDeviceCallback cb,gi1::GameInputCallbackToken* t) noexcept override{
        if(t)*t=0;Ref<::IGameInputDevice> d;
        if(device&&FAILED(as(device,&d.p)))return GAMEINPUT_E_DEVICE_NOT_FOUND;
        return guarded([&]{if(runtime_.gameMode&&runtime_.callbacks.busy())return HRESULT_FROM_WIN32(ERROR_BUSY);return runtime_.dispatch([&]{return runtime_.addDevice<ModernV2>(scope_,d.p,static_cast<GameInputKind>(kind),static_cast<GameInputDeviceStatus>(filter),static_cast<GameInputEnumerationKind>(enumeration),context,nullptr,cb,t);});});
    }
    HRESULT STDMETHODCALLTYPE RegisterSystemButtonCallback(gi2::IGameInputDevice* device,gi1::GameInputSystemButtons filter,void* context,gi2::GameInputSystemButtonCallback cb,gi1::GameInputCallbackToken* t) noexcept override{
        // 1.5: fires on Guide/Share edges matching the filter.
        if(t)*t=0;Ref<::IGameInputDevice> d;
        if(device&&FAILED(as(device,&d.p)))return GAMEINPUT_E_DEVICE_NOT_FOUND;
        return guarded([&]{if(runtime_.gameMode&&runtime_.callbacks.busy())return HRESULT_FROM_WIN32(ERROR_BUSY);return runtime_.dispatch([&]{return runtime_.addSystem<ModernV2>(scope_,d.p,static_cast<uint32_t>(filter),context,nullptr,cb,"system button",t);});});
    }
    HRESULT STDMETHODCALLTYPE RegisterKeyboardLayoutCallback(gi2::IGameInputDevice*,void*,gi2::GameInputKeyboardLayoutCallback,gi1::GameInputCallbackToken* t) noexcept override{gap(unified::ApiGap::v1_keyboard_layout_callback);return tokenUnsupported(t);}
    void STDMETHODCALLTYPE StopCallback(gi1::GameInputCallbackToken t) noexcept override{owner_.StopCallback(t);}
    bool STDMETHODCALLTYPE UnregisterCallback(gi1::GameInputCallbackToken t) noexcept override{return runtime_.callbacks.removeWait(scope_,t,{[](std::uint64_t token,std::uint64_t ms,void*) noexcept {
        trace("callback unregister waiting token=%llu elapsed_ms=%llu",static_cast<unsigned long long>(token),static_cast<unsigned long long>(ms));
    }});}
    // The dispatcher interface is unchanged in v2 (same method table).
    HRESULT STDMETHODCALLTYPE CreateDispatcher(gi1::IGameInputDispatcher** x) noexcept override{return createDispatcher(x,unified::DispatcherApi::v1);}
    HRESULT STDMETHODCALLTYPE FindDeviceFromId(const APP_LOCAL_DEVICE_ID* id,gi2::IGameInputDevice** x) noexcept override{
        if(!x)return E_POINTER;*x=nullptr;Ref<::IGameInputDevice> result;
        const auto hr=owner_.FindDeviceFromId(id,&result.p);return FAILED(hr)?hr:as(result.p,x);
    }
    HRESULT STDMETHODCALLTYPE FindDeviceFromPlatformString(LPCWSTR,gi2::IGameInputDevice** x) noexcept override{gap(unified::ApiGap::v1_find_device_from_platform_string);return unsupported(x);}
    void STDMETHODCALLTYPE SetFocusPolicy(gi1::GameInputFocusPolicy policy) noexcept override{runtime_.requestFocus(static_cast<uint32_t>(policy),"v2");}
};
class Input final : public Counted<::IGameInput,Input> {
    Runtime& runtime_;const Callbacks::Scope scope_=std::make_shared<int>(0);InputV1 v1_;InputV2 v2_;
public:
    explicit Input(Runtime& r):runtime_(r),v1_(*this,r,scope_),v2_(*this,r,scope_){}
    ~Input(){
        // Scope cancellation prevents new invocations but cannot revoke a
        // callback already executing. The caller must unregister successfully
        // before freeing its own callback context.
        if(runtime_.callbacks.removeScope(scope_))trace("callback scope released with invocation in flight; unregister before freeing context");
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out) noexcept override{
        const auto hr=query<::IGameInput,gi1::IGameInput,gi2::IGameInput>(this,&v1_,&v2_,id,out);
        static std::atomic<bool> v2Seen{false};
        if(hr==S_OK&&id==__uuidof(gi2::IGameInput)&&!v2Seen.exchange(true))trace("api v2 interface acquired");
        return hr;
    }
    uint64_t STDMETHODCALLTYPE GetCurrentTimestamp() noexcept override{return micros();}
    HRESULT STDMETHODCALLTYPE GetCurrentReading(GameInputKind kind,IGameInputDevice* device,IGameInputReading** x) noexcept override{
        if(gameTrace.load()){++runtime_.coreCurrent;if(!device)++runtime_.coreCurrentGlobal;}
        if(!x)return E_POINTER;*x=nullptr;
        const uint32_t wanted=static_cast<uint32_t>(kind)&runtime_.inputKinds;
        if(!wanted){gap(unified::ApiGap::v0_non_gamepad_reading);return GAMEINPUT_E_READING_NOT_FOUND;}
        return guarded([&]{return runtime_.readDispatch([&](Runtime::Data& d){return runtime_.getCurrent(d,device,x,wanted);});});
    }
    HRESULT adjacent(IGameInputReading* reference,GameInputKind kind,IGameInputDevice* device,IGameInputReading** x,bool next) noexcept {
        if(gameTrace.load())++(next?runtime_.coreNext:runtime_.corePrevious);
        if(!x)return E_POINTER;*x=nullptr;
        const uint32_t wanted=static_cast<uint32_t>(kind)&runtime_.inputKinds;
        if(!wanted){gap(unified::ApiGap::v0_non_gamepad_reading);return GAMEINPUT_E_READING_NOT_FOUND;}
        return guarded([&]{return runtime_.readDispatch([&](Runtime::Data& d){return runtime_.adjacent(d,reference,device,next,x,wanted);});});
    }
    HRESULT STDMETHODCALLTYPE GetNextReading(IGameInputReading* r,GameInputKind k,IGameInputDevice* d,IGameInputReading** x) noexcept override{return adjacent(r,k,d,x,true);}
    HRESULT STDMETHODCALLTYPE GetPreviousReading(IGameInputReading* r,GameInputKind k,IGameInputDevice* d,IGameInputReading** x) noexcept override{return adjacent(r,k,d,x,false);}
    HRESULT STDMETHODCALLTYPE GetTemporalReading(uint64_t t,IGameInputDevice* d,IGameInputReading** x) noexcept override{
        if(gameTrace.load())++runtime_.coreTemporal;
        if(!x)return E_POINTER;*x=nullptr;return guarded([&]{return runtime_.readDispatch([&](Runtime::Data& data){return runtime_.temporal(data,t,d,x);});});
    }
    HRESULT STDMETHODCALLTYPE RegisterReadingCallback(IGameInputDevice* d,GameInputKind k,float threshold,void* context,GameInputReadingCallback cb,GameInputCallbackToken* t) noexcept override{
        if(t)*t=0;return guarded([&]{if(runtime_.gameMode&&runtime_.callbacks.busy())return HRESULT_FROM_WIN32(ERROR_BUSY);return runtime_.dispatch([&]{return runtime_.addReading(scope_,d,k,threshold,context,cb,nullptr,t);});});
    }
    HRESULT STDMETHODCALLTYPE RegisterDeviceCallback(IGameInputDevice* d,GameInputKind k,GameInputDeviceStatus status,GameInputEnumerationKind enumeration,void* context,GameInputDeviceCallback cb,GameInputCallbackToken* t) noexcept override{
        if(t)*t=0;return guarded([&]{if(runtime_.gameMode&&runtime_.callbacks.busy())return HRESULT_FROM_WIN32(ERROR_BUSY);return runtime_.dispatch([&]{return runtime_.addDevice(scope_,d,k,status,enumeration,context,cb,nullptr,t);});});
    }
    HRESULT STDMETHODCALLTYPE RegisterGuideButtonCallback(IGameInputDevice* d,void* context,GameInputGuideButtonCallback cb,GameInputCallbackToken* t) noexcept override{
        // 1.5: fires on Guide press/release when the source reports it.
        if(t)*t=0;return guarded([&]{if(runtime_.gameMode&&runtime_.callbacks.busy())return HRESULT_FROM_WIN32(ERROR_BUSY);return runtime_.dispatch([&]{return runtime_.addSystem(scope_,d,unified::system_button::guide,context,cb,nullptr,"guide button",t);});});
    }
    HRESULT STDMETHODCALLTYPE RegisterKeyboardLayoutCallback(IGameInputDevice*,void*,GameInputKeyboardLayoutCallback,GameInputCallbackToken* t) noexcept override{gap(unified::ApiGap::v0_keyboard_layout_callback);return tokenUnsupported(t);}
    void STDMETHODCALLTYPE StopCallback(GameInputCallbackToken t) noexcept override{
        if(runtime_.gameMode)runtime_.callbacks.stop(scope_,t);
        else guarded([&]{return runtime_.dispatch([&]{runtime_.callbacks.stop(scope_,t);return S_OK;},true);});
    }
    bool STDMETHODCALLTYPE UnregisterCallback(GameInputCallbackToken t,uint64_t timeout) noexcept override{
        return runtime_.callbacks.remove(scope_,t,timeout);
    }
    HRESULT STDMETHODCALLTYPE CreateDispatcher(IGameInputDispatcher** x) noexcept override{return createDispatcher(x,unified::DispatcherApi::v0);}
    HRESULT STDMETHODCALLTYPE CreateAggregateDevice(GameInputKind,IGameInputDevice** x) noexcept override{gap(unified::ApiGap::v0_create_aggregate_device);return unsupported(x);}
    HRESULT STDMETHODCALLTYPE FindDeviceFromId(const APP_LOCAL_DEVICE_ID* id,IGameInputDevice** x) noexcept override{
        if(!x)return E_POINTER;*x=nullptr;if(!id)return E_POINTER;
        return guarded([&]{return runtime_.readDispatch([&](Runtime::Data& d){return runtime_.findDevice(d,id,x);});});
    }
    HRESULT STDMETHODCALLTYPE FindDeviceFromObject(IUnknown*,IGameInputDevice** x) noexcept override{gap(unified::ApiGap::v0_find_device_from_object);return unsupported(x);}
    HRESULT STDMETHODCALLTYPE FindDeviceFromPlatformHandle(HANDLE,IGameInputDevice** x) noexcept override{gap(unified::ApiGap::v0_find_device_from_platform_handle);return unsupported(x);}
    HRESULT STDMETHODCALLTYPE FindDeviceFromPlatformString(LPCWSTR,IGameInputDevice** x) noexcept override{gap(unified::ApiGap::v0_find_device_from_platform_string);return unsupported(x);}
    HRESULT STDMETHODCALLTYPE EnableOemDeviceSupport(uint16_t,uint16_t,uint8_t,uint8_t) noexcept override{gap(unified::ApiGap::v0_enable_oem_device_support);return E_NOTIMPL;}
    void STDMETHODCALLTYPE SetFocusPolicy(GameInputFocusPolicy policy) noexcept override{runtime_.requestFocus(static_cast<uint32_t>(policy),"v0");}
};
Runtime* runtime=nullptr; // pinned; backend disposed only by explicit shutdown
Worker* ownerWorker=nullptr; // intentionally no static thread destructor under loader lock
std::mutex factoryLock;
bool sdlHapticInit=false; // 1.5: SDL_INIT_HAPTIC taken by this facade (init thread)
std::thread::id initThread;
bool starting=false,stopping=false;
HRESULT workerClose=E_FAIL;
int moduleAnchor=0;
void applyHidPreferences(const unified::Config& cfg,bool shared) {
    namespace hp=unified::hid_preferences;
    const auto& prefs=cfg.hidPreferences;
    sdlIniPath=cfg.ini;
    sdlRegisterDevices=cfg.registerDevices&&!shared;
    sdlKnownDevices=prefs.known;
    trace("sdl devices register=%u entries=%u directinput=%u invalid=%u truncated=%u shared=%u",
        static_cast<unsigned>(sdlRegisterDevices),prefs.entries,static_cast<unsigned>(prefs.directinput.size()),prefs.invalid,
        static_cast<unsigned>(cfg.hidSectionTruncated),static_cast<unsigned>(shared));
    if(prefs.directinput.empty()||shared)return;
    auto list=hp::ignoreList(prefs.directinput);
    // Keep a value the player set through the environment (Proton launch options).
    if(const char* previous=SDL_GetHint(SDL_HINT_HIDAPI_IGNORE_DEVICES))
        if(*previous)list=std::string(previous)+","+list;
    for(const auto& id:prefs.directinput)
        if(id.vendor==0x045e)trace("sdl hidapi ignore warning key=%s (Xbox controllers are refused by SDL's DirectInput driver)",hp::key(id).c_str());
    if(!SDL_SetHintWithPriority(SDL_HINT_HIDAPI_IGNORE_DEVICES,list.c_str(),SDL_HINT_OVERRIDE)){
        trace("sdl hidapi ignore failed: %s",unified::sdl_mappings::logSafe(safeText(SDL_GetError()),160).c_str());
        return;
    }
    trace("sdl hidapi ignore count=%u devices=%s",static_cast<unsigned>(prefs.directinput.size()),
        unified::sdl_mappings::logSafe(list,480).c_str());
}
// 1.6: [SDL3] MappingsFile. Called on the init thread after SDL_INIT_GAMEPAD
// (SDL re-evaluates connected joysticks when mappings change). The file is
// read here, summarised, and its BOM-less text handed to SDL.
void loadMappings(const unified::Config& cfg,bool shared) {
    namespace sm=unified::sdl_mappings;
    sdlFileMappings.clear();
    if(cfg.mappingsPathTooLong){trace("sdl mappings status=path_too_long");return;}
    if(cfg.mappingsFile.empty())return;
    std::string file;
    {
        const auto base=sm::basename(cfg.mappingsFile);
        const int n=WideCharToMultiByte(CP_UTF8,0,base.data(),static_cast<int>(base.size()),nullptr,0,nullptr,nullptr);
        if(n>0){file.resize(static_cast<std::size_t>(n));WideCharToMultiByte(CP_UTF8,0,base.data(),static_cast<int>(base.size()),file.data(),n,nullptr,nullptr);}
        file=sm::logSafe(file,64);
    }
    if(shared){trace("sdl mappings file=\"%s\" status=skipped_shared",file.c_str());return;}
    HANDLE h=CreateFileW(cfg.mappingsFile.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE){
        const auto error=GetLastError();
        trace("sdl mappings file=\"%s\" status=%s win32=%lu",file.c_str(),
            error==ERROR_FILE_NOT_FOUND||error==ERROR_PATH_NOT_FOUND?"missing":"open_failed",static_cast<unsigned long>(error));
        return;
    }
    LARGE_INTEGER size{};
    std::string text;
    bool ok=GetFileSizeEx(h,&size)!=0;
    if(ok&&(size.QuadPart<0||static_cast<unsigned long long>(size.QuadPart)>sm::maxFileBytes)){
        CloseHandle(h);
        trace("sdl mappings file=\"%s\" status=too_large bytes=%llu max=%llu",file.c_str(),
            static_cast<unsigned long long>(size.QuadPart),static_cast<unsigned long long>(sm::maxFileBytes));
        return;
    }
    if(ok){
        text.resize(static_cast<std::size_t>(size.QuadPart));
        DWORD read=0;
        ok=text.empty()||(ReadFile(h,text.data(),static_cast<DWORD>(text.size()),&read,nullptr)&&read==text.size());
    }
    CloseHandle(h);
    if(!ok){trace("sdl mappings file=\"%s\" status=read_failed",file.c_str());return;}
    if(sm::utf16(text)){trace("sdl mappings file=\"%s\" status=utf16_unsupported (save as UTF-8)",file.c_str());return;}
    auto summary=sm::summarize(text);
    const auto body=sm::payload(text);
    int added=0;
    const char* status="ok";
    if(!body.empty()){
        SDL_IOStream* io=SDL_IOFromConstMem(body.data(),body.size());
        added=io?SDL_AddGamepadMappingsFromIO(io,true):-1;
        if(added<0)status="sdl_failed";
    }
    trace("sdl mappings file=\"%s\" status=%s bytes=%llu lines=%u comments=%u windows=%u other_platform=%u no_platform=%u malformed=%u sdl_new=%d bom=%u",
        file.c_str(),status,static_cast<unsigned long long>(text.size()),summary.lines,summary.comments,summary.windows,
        summary.otherPlatform,summary.noPlatform,summary.malformed,added<0?0:added,static_cast<unsigned>(summary.bom));
    if(added<0)trace("sdl mappings error: %s",sm::logSafe(safeText(SDL_GetError()),160).c_str());
    else sdlFileMappings=std::move(summary.guids);
}
// Only startup failures are eligible for Auto fallback. Both candidate
// resources are released on a failed attempt except an admitted SDL module
// with resolved delay-import addresses, retained for pinned module lifetime.
HRESULT startBackend(const unified::Config& cfg,unified::Mode selected) {
        unified::XInputBinding binding{};
        struct InitGuard {
            bool sdl=false,haptic=false;HMODULE xinput=nullptr;bool keep=false;
            ~InitGuard(){if(!keep){if(haptic)SDL_QuitSubSystem(SDL_INIT_HAPTIC);if(sdl)SDL_QuitSubSystem(SDL_INIT_GAMEPAD);if(xinput)FreeLibrary(xinput);}}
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
            // 1.7: [SDL3Devices] preferences. "directinput" entries are kept
            // away from SDL's HIDAPI driver so SDL's DirectInput driver opens
            // them. Not applied to a shared host SDL (its hints are the host's).
            applyHidPreferences(cfg,existing!=0);
            if(!SDL_InitSubSystem(SDL_INIT_GAMEPAD)){trace("SDL init failed: %s",SDL_GetError());return E_FAIL;}
            guard.sdl=true;
            // 1.6: game-local mapping database, never fatal. Not applied to a
            // shared host SDL (its gamepad mappings belong to the host).
            loadMappings(cfg,existing!=0);
            // 1.5: force feedback needs the haptic subsystem; optional, never fatal.
            if(cfg.joysticks){
                guard.haptic=SDL_InitSubSystem(SDL_INIT_HAPTIC);
                if(!guard.haptic)trace("SDL haptic init failed: %s",SDL_GetError());
            }
        }
        if(selected==unified::Mode::xinput||selected==unified::Mode::hybrid){
            binding=unified::loadXInput();
            if(!binding.get)return HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND);
            guard.xinput=binding.module;
        }
        auto w=std::make_unique<Worker>();
        auto slot=std::make_shared<Runtime*>(nullptr);
        Worker* raw=w.get();
        if(!w->start(std::chrono::milliseconds(8),[raw,slot,selected,binding,hybrid=cfg.hybrid,pulseMs=cfg.rumblePulseMs,held=cfg.held,reportMs=cfg.logHeartbeat,focusHonor=cfg.focusHonor,
            joysticksOn=cfg.joysticks,invertPedals=cfg.invertPedals,keyboard=cfg.keyboard,mouse=cfg.mouse]{
            trace("input keyboard=%u mouse=%u",static_cast<unsigned>(keyboard),static_cast<unsigned>(mouse));
            auto candidate=std::make_unique<Runtime>(raw,selected,binding,hybrid,pulseMs,held,reportMs,focusHonor,joysticksOn,invertPedals,keyboard,mouse);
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
            sdlHapticInit=guard.haptic;
        }
        return S_OK;
}

}
#ifdef _M_IX86
#pragma comment(linker,"/EXPORT:GameInputCreate=_GameInputCreate@4")
#pragma comment(linker,"/EXPORT:GameInputInitialize=_GameInputInitialize@8")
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
                if(runtime->state.closed())return GAMEINPUT_E_DEVICE_DISCONNECTED;
                *output=new Input(*runtime);return S_OK;
            }
            starting=true;
        }
        struct StartingGuard {
            ~StartingGuard(){std::lock_guard<std::mutex> lock(factoryLock);starting=false;}
        } startingGuard;
        const auto cfg=unified::loadConfig(&moduleAnchor);
        if(cfg.logging&&!gameTrace.load()){
            const auto cap=static_cast<std::size_t>(cfg.logCap)*1024u*1024u;
            auto log=std::make_unique<GameTrace>(cfg.directory,cap);
            if(log->valid()){
                gameTrace.store(log.release());
                trace("logging format=rc5 cap_bytes=%llu heartbeat_ms=%u history=1",unified::traceU64(cap),cfg.logHeartbeat);
                const auto ntdll=GetModuleHandleW(L"ntdll.dll");
                trace("runtime_info schema=1 arch=%s wine=%u build=" GAMEINPUT_UNIFIED_BUILD_SHA " worker_poll_ms=8",
                    sizeof(void*)==8?"x64":"x86",static_cast<unsigned>(ntdll&&GetProcAddress(ntdll,"wine_get_version")));
            }
        }
        if(cfg.mode==unified::Mode::invalid){trace("invalid Backend/Hybrid configuration");return E_INVALIDARG;}
        trace("configuration environment backend_override=%u logging_override=%u",static_cast<unsigned>(cfg.envMode),static_cast<unsigned>(cfg.envLogging));
        trace("GameInput unified " GAMEINPUT_UNIFIED_VERSION " requested=%s priority=%s,%s fallback=%u",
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
// 1.4: GameInputInitialize, the entry point of GameInput.lib from the v3+ SDK.
// The IID selects the API version. v0, v1 and v2 return what GameInputCreate
// returns (a new object on the shared per-process runtime), queried for that IID; any other IID (v3, v4 or unknown) returns
// E_NOINTERFACE, which Microsoft documents as "runtime older than the requested
// API version". The runtime is still started so that the request is logged.
extern "C" __declspec(dllexport) HRESULT WINAPI GameInputInitialize(REFIID riid,void** out) noexcept {
    if(!out)return E_POINTER;*out=nullptr;
    const char* api=riid==__uuidof(::IGameInput)?"v0":riid==__uuidof(gi1::IGameInput)?"v1":riid==__uuidof(gi2::IGameInput)?"v2":nullptr;
    IGameInput* base=nullptr;
    HRESULT hr=GameInputCreate(&base);
    if(SUCCEEDED(hr)){
        hr=api?base->QueryInterface(riid,out):E_NOINTERFACE;
        base->Release();
    }else if(!api)hr=E_NOINTERFACE;
    static std::atomic<unsigned> calls{0};
    if(++calls<=16)trace("GameInputInitialize iid=%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x api=%s hr=%08lx",
        static_cast<unsigned long>(riid.Data1),static_cast<unsigned>(riid.Data2),static_cast<unsigned>(riid.Data3),
        riid.Data4[0],riid.Data4[1],riid.Data4[2],riid.Data4[3],riid.Data4[4],riid.Data4[5],riid.Data4[6],riid.Data4[7],
        api?api:"unsupported",static_cast<unsigned long>(hr));
    return hr;
}
extern "C" __declspec(dllexport) HRESULT WINAPI GameInputUnifiedShutdown() noexcept {
    return guarded([]()->HRESULT{
        Runtime* r=nullptr;Worker* w=nullptr;
        {
            std::lock_guard<std::mutex> lock(factoryLock);
            if(starting||stopping)return HRESULT_FROM_WIN32(ERROR_BUSY);
            if(!runtime)return S_FALSE;
            if(runtime->state.closed())return S_FALSE;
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
        if(r->state.closed()&&(r->mode==unified::Mode::sdl3||r->mode==unified::Mode::hybrid)){
            if(sdlHapticInit){SDL_QuitSubSystem(SDL_INIT_HAPTIC);sdlHapticInit=false;}
            SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
        }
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
        if(!runtime||runtime->state.closed())return S_FALSE;
        *selected=runtime->mode==unified::Mode::xinput?1u:runtime->mode==unified::Mode::sdl3?2u:3u;
        return S_OK;
    });
}

