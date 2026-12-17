// Native Win32 test center; reuse the CLI's actual ABI and reading helpers.
#define wmain diagnostic_wmain
#include "gameinput_test.cpp"
#undef wmain
#include "../../backends/xinput/integration/gamepad_conversion.h"
#include <commdlg.h>
#include <shellapi.h>
#include <string>
#include <vector>
#include "controller_visual.h"
#include "topology_view.h"
#include "config_dialog.h"
#include "performance_dialog.h"
#include "log_dialog.h"
#include "compatibility_view.h"
#include "compatibility_details.h"
#include "center_navigation.h"
#include "center_report.h"
#include "center_layout.h"

namespace {
constexpr int Sidebar=center_navigation::Sidebar, W=1000+Sidebar, H=900;
using center_navigation::Page;
Page page=Page::Controllers;
constexpr int NavFirst=200;
constexpr DWORD PathCapacity=32768;
using PathBuffer=std::vector<wchar_t>;
bool closing=false;
int viewX=0,viewY=0;
bool updatingViewport=false;
bool liveSmoke=false;
unsigned liveTicks=0,livePaints=0,liveClicks=0;
int exitStatus=0;
HDC frameDC=nullptr;
HBITMAP frameBitmap=nullptr;
HGDIOBJ framePrevious=nullptr;

void ReleaseFrame(){
    if(frameDC&&framePrevious)SelectObject(frameDC,framePrevious);
    if(frameBitmap)DeleteObject(frameBitmap);
    if(frameDC)DeleteDC(frameDC);
    frameDC=nullptr;frameBitmap=nullptr;framePrevious=nullptr;
}
bool EnsureFrame(HDC target){
    if(frameDC&&frameBitmap&&framePrevious)return true;
    ReleaseFrame();
    frameDC=CreateCompatibleDC(target);
    if(!frameDC)return false;
    frameBitmap=CreateCompatibleBitmap(target,W,H);
    if(!frameBitmap){ReleaseFrame();return false;}
    auto old=SelectObject(frameDC,frameBitmap);
    if(!old||old==HGDI_ERROR){ReleaseFrame();return false;}
    framePrevious=old;return true;
}
HWND nav[center_navigation::Count]{};
enum { Browse=101, Load, Multi, Source, Refresh, Low, High, Left, Right, Stop, Latency, Report, Hotplug, ClearEvents, OlderEvents, NewerEvents, EditConfig, Performance, Logs, Compatibility };
HWND window, pathBox, multiBox, hotplugBox, sourceBox, statusBox, latencyBox, loadButton, browseButton, refreshButton, clearButton;
HFONT font, headingFont;
HBRUSH panelBrush;
HMODULE module=nullptr;
IGameInput* api=nullptr;
using topology_view::State;
using topology_view::Kind;
struct GuiInventory
{
    std::mutex mutex;
    Entry entries[MaxDevices]{};
    unsigned count=0;
    bool overflow=false;
    topology_view::Journal journal;
    bool enumerating=false;
    std::array<bool,MaxDevices> seen{};
};
// Process-lifetime context: older project DLLs cannot guarantee unregister.
// Callback threads never access HWNDs or objects destroyed on window close.
GuiInventory* inventory=nullptr;
topology_view::Journal displayed;
std::vector<IGameInputDevice*> devices;
GameInputCallbackToken subscription=0;
bool persistent=false, multiRequested=true, autonomousRequested=false;
ULONGLONG sessionStart=0, nextTopology=0;
uint64_t sourceRevision=UINT64_MAX;
unsigned displayedCount=0, logOffset=0;
GameInputGamepadState state{};
bool valid=false, demo=false, smoke=false;
uint64_t sequence=0, stamp=0, lastSequence=0;
unsigned changes=0, observed=0;
ULONGLONG rateStart=0, stopAt=0;
int selected=0, rumbleSlot=-1;
IGameInputDevice* rumbleDevice=nullptr;
std::wstring exeDir;

std::wstring ModuleDir()
{
    PathBuffer p(PathCapacity);
    DWORD n=GetModuleFileNameW(nullptr,p.data(),PathCapacity);
    if (!n || n>=PathCapacity) return L".";
    std::wstring s(p.data(),n); auto pos=s.find_last_of(L"\\/");
    return pos==std::wstring::npos?L".":s.substr(0,pos);
}
bool Exists(const std::wstring& p)
{
    DWORD a=GetFileAttributesW(p.c_str()); return a!=INVALID_FILE_ATTRIBUTES && !(a&FILE_ATTRIBUTE_DIRECTORY);
}
void Label(HWND h,const wchar_t* s){SetWindowTextW(h,s);}
HWND Control(const wchar_t* cls,const wchar_t* name,DWORD style,int x,int y,int w,int h,int id=0)
{
    HWND c=CreateWindowExW(0,cls,name,WS_CHILD|WS_VISIBLE|style,x+Sidebar-viewX,y-viewY,w,h,window,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
    SendMessageW(c,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE); return c;
}
void StopRumble()
{
    if(rumbleDevice){const GameInputRumbleParams zero{}; rumbleDevice->SetRumbleState(&zero); rumbleDevice->SetRumbleState(nullptr);}
    if(rumbleSlot>=0){XINPUT_VIBRATION zero{};XInputSetState(static_cast<DWORD>(rumbleSlot),&zero);}
    rumbleDevice=nullptr;rumbleSlot=-1;stopAt=0;
}
struct ViewDelta { HWND parent;int x,y; };
BOOL CALLBACK MoveViewportChild(HWND child,LPARAM data){
    const auto& d=*reinterpret_cast<const ViewDelta*>(data);
    if(GetParent(child)!=d.parent)return TRUE;
    RECT rect{};
    if(GetWindowRect(child,&rect)){
        POINT point{rect.left,rect.top};ScreenToClient(d.parent,&point);
        SetWindowPos(child,nullptr,point.x+d.x,point.y+d.y,0,0,
            SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
    }
    return TRUE;
}
void SetViewport(HWND h,int x,int y){
    // SetScrollInfo may synchronously trigger non-client size messages.
    // Avoid re-entering the layout routine and moving controls twice.
    if(closing||updatingViewport||window!=h||!inventory)return;
    updatingViewport=true;
    struct Reset { ~Reset(){updatingViewport=false;} } reset;
    RECT r{};GetClientRect(h,&r);
    const int width=r.right-r.left,height=r.bottom-r.top;
    x=center_layout::Clamp(x,W,width);y=center_layout::Clamp(y,H,height);
    ViewDelta delta{h,viewX-x,viewY-y};
    viewX=x;viewY=y;
    if(delta.x||delta.y)EnumChildWindows(h,MoveViewportChild,reinterpret_cast<LPARAM>(&delta));
    SCROLLINFO info{};info.cbSize=sizeof(info);info.fMask=SIF_RANGE|SIF_PAGE|SIF_POS|SIF_DISABLENOSCROLL;
    info.nMin=0;info.nMax=W-1;info.nPage=static_cast<UINT>(width>0?width:0);info.nPos=viewX;
    SetScrollInfo(h,SB_HORZ,&info,TRUE);
    info.nMax=H-1;info.nPage=static_cast<UINT>(height>0?height:0);info.nPos=viewY;
    SetScrollInfo(h,SB_VERT,&info,TRUE);
    InvalidateRect(h,nullptr,FALSE);
}
void ScrollViewport(HWND h,bool vertical,int command){
    RECT r{};GetClientRect(h,&r);
    SCROLLINFO info{};info.cbSize=sizeof(info);info.fMask=SIF_TRACKPOS;
    GetScrollInfo(h,vertical?SB_VERT:SB_HORZ,&info);
    const int next=center_layout::ScrollTarget(command,vertical?viewY:viewX,vertical?H:W,
        vertical?r.bottom-r.top:r.right-r.left,info.nTrackPos);
    SetViewport(h,vertical?viewX:next,vertical?next:viewY);
}
void SelectPage(Page next)
{
    StopRumble();
    page=next;
    const bool controllers=page==Page::Controllers;
    const bool hotplug=page==Page::Hotplug;
    auto place=[&](int id,bool visible,int x,int y,int width,int height){
        HWND child=GetDlgItem(window,id);
        if(!child)return;
        if(visible)SetWindowPos(child,nullptr,x+Sidebar-viewX,y-viewY,width,height,SWP_NOZORDER|SWP_NOACTIVATE);
        ShowWindow(child,visible?SW_SHOW:SW_HIDE);
    };
    place(Multi,controllers||hotplug,24,86,125,30);
    place(Hotplug,controllers||hotplug,155,86,145,30);
    place(Source,controllers||hotplug||page==Page::Performance,310,86,470,220);
    place(Refresh,controllers||hotplug||page==Page::Performance,794,86,180,30);
    place(Low,controllers,24,692,112,28);
    place(High,controllers,143,692,112,28);
    place(Left,controllers,262,692,112,28);
    place(Right,controllers,381,692,112,28);
    place(Stop,controllers,500,692,80,28);
    place(Latency,controllers||page==Page::Performance,controllers?590:24,controllers?692:300,150,32);
    place(Performance,page==Page::Performance,24,240,240,38);
    place(Report,page==Page::Performance,280,240,220,38);
    place(EditConfig,page==Page::Configuration,24,240,240,38);
    place(Logs,page==Page::Logs,24,240,240,38);
    place(Compatibility,page==Page::Compatibility,24,240,240,38);
    place(NewerEvents,controllers||hotplug,630,hotplug?465:765,82,24);
    place(OlderEvents,controllers||hotplug,720,hotplug?465:765,82,24);
    place(ClearEvents,controllers||hotplug,810,hotplug?465:765,154,24);
    if(latencyBox){
        SetWindowPos(latencyBox,nullptr,Sidebar+24-viewX,(controllers?726:350)-viewY,940,24,SWP_NOZORDER|SWP_NOACTIVATE);
        ShowWindow(latencyBox,(controllers||page==Page::Performance)?SW_SHOW:SW_HIDE);
    }
    for(auto button:nav)if(button)InvalidateRect(button,nullptr,TRUE);
    InvalidateRect(window,nullptr,FALSE);
}
IGameInputDevice* SelectedDevice()
{
    return selected>=4 && static_cast<size_t>(selected-4)<devices.size()?devices[selected-4]:nullptr;
}
void PollSelected()
{
    state={};valid=false;sequence=stamp=0;
    if(demo)
    {
        const double a=GetTickCount64()/500.0;
        state.leftThumbstickX=static_cast<float>(std::sin(a));state.leftThumbstickY=static_cast<float>(std::cos(a));
        state.rightThumbstickX=-state.leftThumbstickY;state.rightThumbstickY=state.leftThumbstickX;
        state.leftTrigger=(state.leftThumbstickX+1)/2;state.rightTrigger=(state.leftThumbstickY+1)/2;
        const GameInputGamepadButtons buttons[]={GameInputGamepadA,GameInputGamepadB,GameInputGamepadX,GameInputGamepadY,
            GameInputGamepadDPadUp,GameInputGamepadDPadRight,GameInputGamepadDPadDown,GameInputGamepadDPadLeft,
            GameInputGamepadLeftShoulder,GameInputGamepadRightShoulder,GameInputGamepadLeftThumbstick,
            GameInputGamepadRightThumbstick,GameInputGamepadMenu,GameInputGamepadView};
        state.buttons=buttons[(GetTickCount64()/500)%_countof(buttons)];
        sequence=GetTickCount64()/16;valid=true;
    }
    else if(selected<4)
    {
        XINPUT_STATE raw{};
        if(XInputGetState(static_cast<DWORD>(selected),&raw)==ERROR_SUCCESS)
        {
            // Conversion is exactly the same as the project's DLL.
            ConvertXInputToGameInput(raw,&state); sequence=raw.dwPacketNumber;valid=true;
        }
    }
    else if(api && SelectedDevice())
        valid=ReadGamepad(api,SelectedDevice(),state,sequence,stamp);
    if(valid && sequence!=lastSequence){++changes;lastSequence=sequence;}
    const auto now=GetTickCount64();
    if(now-rateStart>=1000){observed=static_cast<unsigned>(changes*1000ULL/(now-rateStart));changes=0;rateStart=now;}
}
const wchar_t* StateText(State s)
{
    switch(s){case State::Present:return L"connected";case State::Absent:return L"disconnected";
        case State::Error:return L"read error";default:return L"unknown";}
}
const wchar_t* EventText(Kind k)
{
    switch(k){case Kind::Connected:return L"connected";case Kind::Disconnected:return L"disconnected";
        case Kind::Reconnected:return L"reconnected";case Kind::Error:return L"read error";
        default:return L"read recovered";}
}
void CALLBACK GuiDevice(GameInputCallbackToken,void* context,IGameInputDevice* device,
    uint64_t,GameInputDeviceStatus current,GameInputDeviceStatus)
{
    if(!context || !device)return;
    auto& inv=*static_cast<GuiInventory*>(context);
    const bool present=(current&GameInputDeviceConnected)!=0;
    std::lock_guard<std::mutex> lock(inv.mutex);
    unsigned i=0;
    for(;i<inv.count;++i)if(inv.entries[i].device==device)break;
    if(i==inv.count)
    {
        if(!present)return;
        if(i==MaxDevices){inv.overflow=true;return;}
        device->AddRef();
        inv.entries[i].device=device;
        ++inv.count;
    }
    inv.entries[i].connected=present;
    if(inv.enumerating)inv.seen[i]=true;
    inv.journal.Observe(4+i,present?State::Present:State::Absent,GetTickCount64());
}
void ResetRate()
{
    lastSequence=0;changes=observed=0;rateStart=GetTickCount64();
}
// Rebuild only when topology changes, retaining the chosen logical source.
// Disconnected GameInput entries stay visible and keep their stable UI number.
void SyncSources(bool chooseGameInput=false)
{
    if(SendMessageW(sourceBox,CB_GETDROPPEDSTATE,0,0))return;
    std::array<IGameInputDevice*,MaxDevices> known{};
    {
        std::lock_guard<std::mutex> lock(inventory->mutex);
        displayed=inventory->journal;
        displayedCount=inventory->count;
        for(unsigned i=0;i<displayedCount;++i)known[i]=inventory->entries[i].device;
    }
    if(!chooseGameInput && sourceRevision==displayed.Revision())return;
    sourceRevision=displayed.Revision();
    const unsigned lastPage=displayed.Count()?((displayed.Count()-1)/4)*4:0;
    if(logOffset>lastPage)logOffset=lastPage;
    const int old=selected;
    devices.assign(known.begin(),known.begin()+displayedCount);
    SendMessageW(sourceBox,CB_RESETCONTENT,0,0);
    for(unsigned i=0;i<4+displayedCount;++i)
    {
        wchar_t text[110];
        if(i<4)swprintf_s(text,L"XInput %u - %ls",i,StateText(displayed.Get(i).shown));
        else swprintf_s(text,L"GameInput #%u - %ls",i-3,StateText(displayed.Get(i).shown));
        SendMessageW(sourceBox,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(text));
    }
    if(chooseGameInput && !devices.empty())
    {
        selected=4;
        for(unsigned i=0;i<displayedCount;++i)
            if(displayed.Get(4+i).shown==State::Present){selected=4+static_cast<int>(i);break;}
    }
    if(selected<0 || selected>=static_cast<int>(4+displayedCount))selected=0;
    SendMessageW(sourceBox,CB_SETCURSEL,selected,0);
    if(selected!=old){StopRumble();ResetRate();}
}
void PumpGameInput()
{
    if(!api || !multiRequested)return;
    IGameInputReading* reading=nullptr;
    api->GetCurrentReading(GameInputKindGamepad,nullptr,&reading);
    if(reading)reading->Release();
}
// Old project DLLs only implement one-shot enumeration. Retain the context
// even if unregister is unsupported. Successful unregister is our capability
// probe for a cancellable subscription; no timer-driven re-registration.
bool EnumerateOnce(bool& removed)
{
    removed=false;
    {
        std::lock_guard<std::mutex> lock(inventory->mutex);
        inventory->enumerating=true;inventory->seen.fill(false);
    }
    GameInputCallbackToken token=0;
    const HRESULT hr=api->RegisterDeviceCallback(nullptr,GameInputKindGamepad,GameInputDeviceConnected,
        GameInputBlockingEnumeration,inventory,GuiDevice,&token);
    if(token){api->StopCallback(token);removed=api->UnregisterCallback(token,1000000);}
    {
        std::lock_guard<std::mutex> lock(inventory->mutex);
        inventory->enumerating=false;
        if(SUCCEEDED(hr))
            for(unsigned i=0;i<inventory->count;++i)
                if(!inventory->seen[i])
                {
                    inventory->entries[i].connected=false;
                    inventory->journal.Observe(4+i,State::Absent,GetTickCount64());
                }
    }
    return SUCCEEDED(hr);
}
void StartSubscription()
{
    bool removed=false;
    if(!EnumerateOnce(removed))
    {Label(statusBox,L"Enumeration failed. Direct XInput remains available.");return;}
    if(multiRequested && removed)
    {
        const HRESULT hr=api->RegisterDeviceCallback(nullptr,GameInputKindGamepad,GameInputDeviceConnected,
            GameInputBlockingEnumeration,inventory,GuiDevice,&subscription);
        persistent=SUCCEEDED(hr) && subscription!=0;
    }
    if(persistent)
        Label(statusBox,autonomousRequested
            ?L"Live callbacks | autonomous requested; DLL may stay loaded until exit."
            :L"Live callbacks | UI scans all ports every 250 ms.");
    else
        Label(statusBox,L"Legacy / one-shot enumeration. Refresh devices manually for GameInput.");
    SyncSources(true);
}
void StopSubscription()
{
    if(api && subscription)
    {
        api->StopCallback(subscription);
        api->UnregisterCallback(subscription,1000000);
        subscription=0;
    }
    persistent=false;
}
void UpdateTopology(bool force=false)
{
    const auto now=GetTickCount64();
    if(!force && now<nextTopology)return;
    nextTopology=now+250;
    if(demo)
    {
        // Deterministic simulated connection timeline, independent of hardware.
        const auto phase=((now-sessionStart)/1000)%8;
        std::lock_guard<std::mutex> lock(inventory->mutex);
        inventory->journal.Observe(0,State::Present,now);
        inventory->journal.Observe(1,phase>=2 && phase!=4?State::Present:State::Absent,now);
        inventory->journal.Observe(2,phase==6?State::Error:State::Absent,now);
        inventory->journal.Observe(3,State::Absent,now);
        inventory->journal.Observe(4,State::Present,now);
        inventory->journal.Observe(5,phase>=3 && phase!=5?State::Present:State::Absent,now);
    }
    else
    {
        std::array<DWORD,4> results{};
        for(unsigned i=0;i<4;++i){XINPUT_STATE raw{};results[i]=XInputGetState(i,&raw);}
        {
            std::lock_guard<std::mutex> lock(inventory->mutex);
            for(unsigned i=0;i<4;++i)
                inventory->journal.Observe(i,results[i]==ERROR_SUCCESS?State::Present:
                    results[i]==ERROR_DEVICE_NOT_CONNECTED?State::Absent:State::Error,now);
        }
        // In autonomous mode, selecting direct XInput leaves GameInput idle:
        // its notifications then come from the DLL's own monitor, if supported.
        if(persistent && (!autonomousRequested || force))PumpGameInput();
    }
    SyncSources();
    // Stop any outstanding pulse if its source was lost.
    if(rumbleSlot>=0 && displayed.Get(static_cast<unsigned>(rumbleSlot)).shown!=State::Present)StopRumble();
    if(rumbleDevice && selected>=4 && displayed.Get(static_cast<unsigned>(selected)).shown!=State::Present)StopRumble();
}
void RefreshSources()
{
    StopRumble();
    if(api && !persistent)
    {
        bool removed=false;
        if(!EnumerateOnce(removed))Label(statusBox,L"Enumeration failed.");
    }
    UpdateTopology(true);
}
void BrowseDll()
{
    StopRumble();
    PathBuffer file(PathCapacity);
    OPENFILENAMEW of{};of.lStructSize=sizeof(of);of.hwndOwner=window;of.lpstrFile=file.data();of.nMaxFile=PathCapacity;
    of.lpstrFilter=L"GameInput DLL (*.dll)\0*.dll\0All files\0*.*\0";of.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR;
    if(GetOpenFileNameW(&of))Label(pathBox,file.data());
}
void LoadDll()
{
    if(module || demo)return;
    StopRumble();
    PathBuffer raw(PathCapacity),absolute(PathCapacity);
    GetWindowTextW(pathBox,raw.data(),PathCapacity);
    if(!raw[0]){BrowseDll();GetWindowTextW(pathBox,raw.data(),PathCapacity);}
    if(!raw[0])return;
    DWORD n=GetFullPathNameW(raw.data(),PathCapacity,absolute.data(),nullptr);
    if(!n || n>=PathCapacity){Label(statusBox,L"Invalid DLL path.");return;}
    SetEnvironmentVariableW(L"GAMEINPUT2XINPUT_LOG",L"0");
    multiRequested=SendMessageW(multiBox,BM_GETCHECK,0,0)==BST_CHECKED;
    autonomousRequested=multiRequested && SendMessageW(hotplugBox,BM_GETCHECK,0,0)==BST_CHECKED;
    SetEnvironmentVariableW(L"GAMEINPUT2XINPUT_MULTIPAD",multiRequested?L"1":L"0");
    SetEnvironmentVariableW(L"GAMEINPUT2XINPUT_HOTPLUG",autonomousRequested?L"1":L"0");
    module=LoadLibraryExW(absolute.data(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!module){Label(statusBox,L"Cannot load DLL. Check architecture and file.");return;}
    auto create=reinterpret_cast<CreateFn>(GetProcAddress(module,"GameInputCreate"));
    if(!create || FAILED(create(&api)) || !api)
    {
        Label(statusBox,L"GameInputCreate failed. Restart to select another DLL.");
        api=nullptr;
    }
    EnableWindow(loadButton,FALSE);EnableWindow(browseButton,FALSE);EnableWindow(pathBox,FALSE);EnableWindow(multiBox,FALSE);
    EnableWindow(hotplugBox,FALSE);
    if(api){StartSubscription();UpdateTopology(true);}
}
void Pulse(int id)
{
    StopRumble();
    PollSelected();
    if(!valid || demo)return;
    GameInputRumbleParams p{};
    if(id==Low)p.lowFrequency=.5f;
    if(id==High)p.highFrequency=.5f;
    if(id==Left)p.leftTrigger=.5f;
    if(id==Right)p.rightTrigger=.5f;
    if(selected<4)
    {
        if(id==Left || id==Right){Label(statusBox,L"XInput has only two motor channels. Select GameInput for trigger requests.");return;}
        XINPUT_VIBRATION v{static_cast<WORD>(id==Low?32768:0),static_cast<WORD>(id==High?32768:0)};
        if(XInputSetState(static_cast<DWORD>(selected),&v)!=ERROR_SUCCESS)return;
        rumbleSlot=selected;
    }else if(auto* d=SelectedDevice()){d->SetRumbleState(&p);rumbleDevice=d;}
    stopAt=GetTickCount64()+500;
    Label(statusBox,L"500 ms vibration requested (50%). Observe actual motor.");
}
void MeasureSelected()
{
    if(demo)return;
    StopRumble();
    latency::Measurements measured;
    auto op=[](){
        if(selected<4){XINPUT_STATE x{};return XInputGetState(static_cast<DWORD>(selected),&x)==ERROR_SUCCESS;}
        GameInputGamepadState s{};uint64_t seq=0,t=0;
        return api && SelectedDevice() && ReadGamepad(api,SelectedDevice(),s,seq,t);
    };
    Label(latencyBox,L"Measuring 1000 API calls...");
    UpdateWindow(latencyBox);
    if(!latency::Measure(1000,op,[]{return false;},measured)){Label(latencyBox,L"Performance counter failed.");return;}
    if(measured.success.empty()){Label(latencyBox,L"No successful readings; no latency result.");return;}
    auto d=latency::Summarize(measured.success);wchar_t text[300];
    swprintf_s(text,L"API time (us): mean %.3f | P50 %.3f | P95 %.3f | P99 %.3f | max %.3f | n=%u / 1000",
        d.mean,d.p50,d.p95,d.p99,d.maximum,static_cast<unsigned>(measured.success.size()));
    Label(latencyBox,text);
}
// Modal read-only dashboard. Collect a bounded batch for each direct slot
// and each enumerated GameInput device, with no identity assumptions.
void ShowPerformance()
{
    if(demo)return;
    StopRumble();
    Label(latencyBox,L"Measuring API performance...");
    UpdateWindow(latencyBox);
    std::vector<performance_view::Result> results;
    for(unsigned i=0;i<4;++i){
        results.push_back(performance_view::Run(L"XInput slot "+std::to_wstring(i+1),1000,[i]{
            XINPUT_STATE x{};return XInputGetState(i,&x)==ERROR_SUCCESS;
        }));
    }
    if(api){
        for(size_t i=0;i<devices.size();++i){
            auto* device=devices[i];
            if(!device)continue;
            results.push_back(performance_view::Run(L"GameInput logical device "+std::to_wstring(i+1),1000,[device]{
                GameInputGamepadState s{};uint64_t seq=0,t=0;
                return ReadGamepad(api,device,s,seq,t);
            }));
        }
    }
    auto report=performance_view::Report(results);
    if(!api)report+=L"\r\nLoad a trusted project DLL to include GameInput measurements.";
    report+=L"\r\nSelected source observed changes/s (last UI window): "+std::to_wstring(observed);
    if(!performance_view::Show(window,results,report)){
        Label(latencyBox,L"Unable to open performance dashboard.");return;
    }
    Label(latencyBox,L"Performance measurement complete. Results are API service times.");
}
void Text(HDC dc,int x,int y,const wchar_t* s,COLORREF color=RGB(224,233,245))
{
    SetTextColor(dc,color);SetBkMode(dc,TRANSPARENT);TextOutW(dc,x,y,s,static_cast<int>(wcslen(s)));
}
void DrawTopology(Gdiplus::Graphics& g,const topology_view::Journal& j,unsigned count,
                  int selectedSource,ULONGLONG start,bool simulated,unsigned offset=0)
{
    using namespace controller_visual;
    using Gdiplus::RectF;
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
    const auto statusColor=[](State s){
        return s==State::Present?Green():s==State::Error?C(251,187,86):C(145,160,177);
    };
    wchar_t text[160];
    for(unsigned i=0;i<4;++i)
    {
        const auto& p=j.Get(i);
        const float x=24.f+240.f*i;
        const auto color=statusColor(p.shown);
        Round(g,RectF(x,559,230,62),10,C(32,44,58),C(24,34,47),
            selectedSource==static_cast<int>(i)?color:C(54,69,85));
        Ell(g,x+11,570,10,10,color);
        swprintf_s(text,L"XINPUT %u  |  %ls",i,StateText(p.shown));
        controller_visual::Text(g,text,RectF(x+27,564,194,24),14,color,false,true);
        swprintf_s(text,L"Reconnects: %u",p.reconnects);
        controller_visual::Text(g,text,RectF(x+12,590,206,23),14,Dim());
    }
    unsigned active=0, totalReconnects=0;
    const unsigned visible=simulated?2:count;
    for(unsigned i=0;i<visible;++i)
    {
        if(j.Get(4+i).shown==State::Present)++active;
        totalReconnects+=j.Get(4+i).reconnects;
    }
    swprintf_s(text,L"GAMEINPUT  |  %u connected / %u known  |  Reconnects: %u   (independent logical inventory)",active,visible,totalReconnects);
    controller_visual::Text(g,text,RectF(24,623,952,26),15,C(191,213,233),false,true);
    if(selectedSource>=4 && selectedSource<static_cast<int>(4+visible))
    {
        swprintf_s(text,L"Selected GameInput #%u: %ls  |  Reconnects: %u",selectedSource-3,
            StateText(j.Get(static_cast<unsigned>(selectedSource)).shown),j.Get(static_cast<unsigned>(selectedSource)).reconnects);
        controller_visual::Text(g,text,RectF(24,649,952,21),13,statusColor(j.Get(static_cast<unsigned>(selectedSource)).shown));
    }
    Round(g,RectF(24,760,952,128),10,C(27,39,53),C(20,29,41),C(53,70,88));
    const unsigned end=(std::min)(offset+4,j.Count());
    swprintf_s(text,L"CONNECTION JOURNAL  |  %u-%u / %u  |  %llu total",j.Count()?offset+1:0,end,j.Count(),static_cast<unsigned long long>(j.Total()));
    controller_visual::Text(g,text,RectF(36,765,580,23),14,C(210,226,240),false,true);
    if(!j.Count())
        controller_visual::Text(g,L"No connection transitions observed yet.",RectF(36,792,850,20),14,Dim());
    for(unsigned i=0;offset+i<j.Count() && i<4;++i)
    {
        const auto e=j.Newest(offset+i);
        const auto elapsed=e.time>=start?e.time-start:0;
        const auto color=(e.kind==Kind::Connected || e.kind==Kind::Reconnected)?Green():
            e.kind==Kind::Error?C(251,187,86):Dim();
        swprintf_s(text,L"%6.2f s    %ls %u    %ls",double(elapsed)/1000.0,
            e.index<4?L"XInput":L"GameInput #",e.index<4?e.index:e.index-3,EventText(e.kind));
        controller_visual::Text(g,text,RectF(38,791.f+22.f*i,915,21),14,color);
    }
}
void Draw(HDC dc)
{
    RECT r{0,0,W,H};HBRUSH bg=CreateSolidBrush(RGB(16,24,36));FillRect(dc,&r,bg);DeleteObject(bg);
    RECT side{0,0,Sidebar,H};HBRUSH sideBrush=CreateSolidBrush(RGB(10,17,26));FillRect(dc,&side,sideBrush);DeleteObject(sideBrush);
    auto old=SelectObject(dc,headingFont?headingFont:font);
    Text(dc,16,16,L"GAMEINPUT",RGB(89,218,132));
    Text(dc,Sidebar+24,9,L"GameInput Test Center",RGB(235,241,247));
    SelectObject(dc,font);
    Text(dc,16,48,L"TEST CENTER",RGB(143,166,185));
    Text(dc,16,850,L"1.5.0-dev",RGB(143,166,185));
    Text(dc,Sidebar+750,14,L"XINPUT / GAMEINPUT",RGB(143,166,185));
    if(page==Page::Controllers){
        Text(dc,Sidebar+24,150,demo?L"DEMO  /  SIMULATED INPUT":(valid?L"INPUT LIVE":L"NO ACTIVE READING"),valid?RGB(87,218,132):RGB(255,178,92));
        {
            Gdiplus::Graphics graphics(dc);
            graphics.TranslateTransform(static_cast<float>(Sidebar),0);
            controller_visual::Draw(graphics,state,valid);
            DrawTopology(graphics,displayed,displayedCount,selected,sessionStart,demo,logOffset);
        }
        wchar_t raw[250];swprintf_s(raw,L"Mask 0x%04X   |   Sequence / packet %llu   |   Timestamp %llu us   |   Observed changes/s %u",
            static_cast<unsigned>(state.buttons),static_cast<unsigned long long>(sequence),static_cast<unsigned long long>(stamp),observed);
        Text(dc,Sidebar+24,670,raw);
        if(selected<4)Text(dc,Sidebar+24,649,L"Guide / Share visual only. API timing is not physical input lag.",RGB(154,174,191));
    }else{
        SelectObject(dc,headingFont?headingFont:font);
        Text(dc,Sidebar+24,160,center_navigation::Name(page),RGB(235,241,247));
        SelectObject(dc,font);
        Text(dc,Sidebar+24,200,center_navigation::Description(page),RGB(154,174,191));
        if(page==Page::Hotplug){
            Gdiplus::Graphics graphics(dc);
            graphics.TranslateTransform(static_cast<float>(Sidebar),-300);
            DrawTopology(graphics,displayed,displayedCount,selected,sessionStart,demo,logOffset);
        }else if(page==Page::Configuration){
            Text(dc,Sidebar+24,304,L"One game / one DLL / one local INI. No DLL load required.");
            Text(dc,Sidebar+24,334,L"Environment overrides take priority. Restart the game after saving.");
        }else if(page==Page::Performance){
            Text(dc,Sidebar+24,400,L"Measures API service time, not physical controller latency.");
        }else if(page==Page::Logs){
            Text(dc,Sidebar+24,304,L"Read-only inspection of gameinput.log and numbered archives.");
            Text(dc,Sidebar+24,334,L"Filter by severity or search text; no DLL load required.");
        }else if(page==Page::Compatibility){
            Text(dc,Sidebar+24,304,L"Compare architectures, exports, direct imports and local checksums.");
            Text(dc,Sidebar+24,334,L"Static inspection only; no game code is executed.");
        }else{
            Text(dc,Sidebar+24,248,L"GameInput2XInput 1.5.0-dev | GPL-3.0");
#if defined(_WIN64)
            Text(dc,Sidebar+24,282,L"Test Center architecture: x64");
#else
            Text(dc,Sidebar+24,282,L"Test Center architecture: x86");
#endif
            Text(dc,Sidebar+24,316,L"Partial GameInput compatibility library backed by XInput.");
            Text(dc,Sidebar+24,350,L"Stable release. See documented compatibility scope.");
        }
    }
    SelectObject(dc,old);
}
// Render deterministic sample artwork in CI without a controller or window.
// This is the visual panel only, not a screenshot of the native controls.
int RenderPreview()
{
    Gdiplus::Bitmap bitmap(1000,730,PixelFormat32bppARGB);
    {
        Gdiplus::Graphics graphics(&bitmap);
        graphics.Clear(Gdiplus::Color(255,16,24,36));
        graphics.TranslateTransform(0,-170);
        GameInputGamepadState example{};
        example.buttons=GameInputGamepadA|GameInputGamepadDPadUp|GameInputGamepadDPadRight|GameInputGamepadLeftShoulder|GameInputGamepadRightThumbstick;
        example.leftThumbstickX=-.65f;example.leftThumbstickY=.43f;
        example.rightThumbstickX=.27f;example.rightThumbstickY=-.33f;
        example.leftTrigger=.72f;example.rightTrigger=.23f;
        controller_visual::Draw(graphics,example,true);
        topology_view::Journal sample;
        sample.Observe(0,State::Present,1000);sample.Observe(1,State::Present,2000);
        sample.Observe(2,State::Absent,1000);sample.Observe(3,State::Error,3000);
        sample.Observe(4,State::Present,1100);sample.Observe(5,State::Present,2100);
        sample.Observe(1,State::Absent,4000);sample.Observe(1,State::Present,5200);
        sample.Observe(5,State::Absent,4200);sample.Observe(5,State::Present,5400);
        DrawTopology(graphics,sample,2,0,1000,true);
    }
    const CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
    return bitmap.Save(L"controller-preview.png",&png,nullptr)==Gdiplus::Ok?0:1;
}
// Win32 sends messages synchronously while processing focus changes and clicks.
 // Keep command handlers out of the Wnd stack frame, even in optimized builds.
__declspec(noinline) LRESULT HandleCommand(HWND h,WPARAM wp)
{
    if(closing||h!=window||!inventory)return 0;
        if(LOWORD(wp)>=NavFirst && LOWORD(wp)<NavFirst+center_navigation::Count && HIWORD(wp)==BN_CLICKED){
            SelectPage(static_cast<Page>(LOWORD(wp)-NavFirst));return 0;
        }
        if(LOWORD(wp)==Source && HIWORD(wp)==CBN_SELCHANGE)
        {StopRumble();selected=static_cast<int>(SendMessageW(sourceBox,CB_GETCURSEL,0,0));if(selected<0)selected=0;lastSequence=0;changes=observed=0;rateStart=GetTickCount64();}
        else if(HIWORD(wp)==BN_CLICKED)
        {
            switch(LOWORD(wp)){
            case Browse:BrowseDll();break;
            case Load:LoadDll();break;
            case EditConfig:{
                StopRumble();
                PathBuffer raw(PathCapacity);
                GetWindowTextW(pathBox,raw.data(),PathCapacity);
                if(!raw[0]){BrowseDll();GetWindowTextW(pathBox,raw.data(),PathCapacity);}
                auto ini=config_editor::IniPath(raw.data());
                if(ini.empty()){Label(statusBox,L"Select an existing DLL before editing its configuration.");break;}
                if(!config_editor::Show(h,ini))Label(statusBox,L"Unable to open configuration editor.");
                else Label(statusBox,L"Configuration closed. Restart the game to apply saved changes.");
                break;
            }
            case Refresh:RefreshSources();break;
            case Multi:EnableWindow(hotplugBox,SendMessageW(multiBox,BM_GETCHECK,0,0)==BST_CHECKED);break;
            case ClearEvents:{std::lock_guard<std::mutex> lock(inventory->mutex);inventory->journal.ClearEvents();displayed=inventory->journal;logOffset=0;break;}
            case OlderEvents:if(logOffset+4<displayed.Count())logOffset+=4;break;
            case NewerEvents:logOffset=logOffset>=4?logOffset-4:0;break;
            case Low:case High:case Left:case Right:Pulse(LOWORD(wp));break;
            case Stop:StopRumble();break;
            case Latency:MeasureSelected();break;
            case Performance:ShowPerformance();break;
            case Compatibility:{
                StopRumble();
                PathBuffer raw(PathCapacity);
                GetWindowTextW(pathBox,raw.data(),PathCapacity);
                if(!raw[0]){BrowseDll();GetWindowTextW(pathBox,raw.data(),PathCapacity);}
                auto ini=config_editor::IniPath(raw.data());
                if(ini.empty()){Label(statusBox,L"Select an existing DLL for compatibility diagnostics.");break;}
                PathBuffer full(PathCapacity);
                const DWORD fullLength=GetFullPathNameW(raw.data(),PathCapacity,full.data(),nullptr);
                if(!fullLength||fullLength>=PathCapacity){Label(statusBox,L"Invalid DLL path.");break;}
                auto dll=compatibility_view::Read(full.data());
                PathBuffer exe(PathCapacity);
                OPENFILENAMEW of{};of.lStructSize=sizeof(of);of.hwndOwner=h;
                of.lpstrFile=exe.data();of.nMaxFile=PathCapacity;
                of.lpstrFilter=L"Game executable (*.exe)\0*.exe\0All files\0*.*\0";
                of.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR;
                of.lpstrTitle=L"Optional: select the executable that loads GameInput (Cancel to skip)";
                compatibility_view::Image game{};
                const bool hasGame=GetOpenFileNameW(&of)!=FALSE;
                if(hasGame)game=compatibility_view::Read(exe.data());
                auto report=compatibility_view::Report(dll,hasGame?&game:nullptr);
                report+=compatibility_view::Details(full.data());
                report+=L"\r\n\r\n"+config_editor::Report(ini);
                const bool bad=!dll.valid||!dll.dll||
                    (dll.exportReadable&&!dll.create)||(hasGame&&game.valid&&(game.dll||game.machine!=dll.machine));
                const bool incomplete=!dll.exportReadable||!dll.importsReadable||!hasGame||!game.valid;
                const wchar_t* summary=bad?L"PE check: incompatibility or invalid file":
                    incomplete?L"PE check: incomplete - review details":L"PE check: architecture and export match";
                const COLORREF color=bad?center_theme::Red:incomplete?center_theme::Amber:center_theme::Green;
                if(center_report::Show(h,report,summary,color)){
                    PathBuffer output(PathCapacity);
                    wcscpy_s(output.data(),output.size(),L"gameinput-diagnostic.txt");
                    OPENFILENAMEW save{};save.lStructSize=sizeof(save);save.hwndOwner=h;
                    save.lpstrFile=output.data();save.nMaxFile=PathCapacity;
                    save.lpstrFilter=L"Text report (*.txt)\0*.txt\0";save.lpstrDefExt=L"txt";
                    save.Flags=OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST;
                    if(GetSaveFileNameW(&save)){
                        HANDLE file=CreateFileW(output.data(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
                        bool ok=false;
                        if(file!=INVALID_HANDLE_VALUE){
                            const wchar_t bom=0xfeff;DWORD written=0;
                            const DWORD bytes=static_cast<DWORD>(report.size()*sizeof(wchar_t));
                            ok=WriteFile(file,&bom,sizeof(bom),&written,nullptr)&&written==sizeof(bom)
                                &&WriteFile(file,report.data(),bytes,&written,nullptr)&&written==bytes;
                            CloseHandle(file);
                            if(!ok)DeleteFileW(output.data());
                        }
                        Label(statusBox,ok?L"Diagnostic report saved.":L"Unable to save report (choose a new filename).");
                    }
                }
                break;
            }
            case Logs:{
                StopRumble();
                PathBuffer raw(PathCapacity);
                GetWindowTextW(pathBox,raw.data(),PathCapacity);
                if(!raw[0]){BrowseDll();GetWindowTextW(pathBox,raw.data(),PathCapacity);}
                auto ini=config_editor::IniPath(raw.data());
                if(ini.empty()){Label(statusBox,L"Select an existing DLL to view its logs.");break;}
                auto directory=ini.substr(0,ini.find_last_of(L"\\/")+1);
                if(!log_view::Show(h,directory))Label(statusBox,L"Unable to open log viewer.");
                break;
            }
            case Report:{auto p=exeDir+L"\\input-latency.txt";if(!Exists(p))p=exeDir+L"\\..\\input-latency.txt";
                if(Exists(p))ShellExecuteW(h,L"open",p.c_str(),nullptr,nullptr,SW_SHOWNORMAL);
                else Label(statusBox,L"No packaged CI benchmark report found.");break;}
            }
        }return 0;
}
LRESULT CALLBACK Wnd(HWND h,UINT msg,WPARAM wp,LPARAM lp)
{
    switch(msg)
    {
    case WM_CREATE:
        window=h;
        font=CreateFontW(-17,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
        headingFont=CreateFontW(-24,0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
        panelBrush=CreateSolidBrush(RGB(16,24,36));
        for(int i=0;i<center_navigation::Count;++i){
            nav[i]=CreateWindowW(L"BUTTON",center_navigation::Name(static_cast<Page>(i)),
                WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,10-viewX,90+i*46-viewY,Sidebar-20,40,h,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(NavFirst+i)),GetModuleHandleW(nullptr),nullptr);
            if(!nav[i])return -1;
            SendMessageW(nav[i],WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);
        }
        pathBox=Control(L"EDIT",L"",WS_BORDER|ES_AUTOHSCROLL,24,46,565,30);
        browseButton=Control(L"BUTTON",L"Browse...",BS_PUSHBUTTON,600,46,110,30,Browse);
        loadButton=Control(L"BUTTON",L"Load DLL",BS_PUSHBUTTON,720,46,115,30,Load);
        Control(L"BUTTON",L"Configuration",BS_PUSHBUTTON,845,46,129,30,EditConfig);
        multiBox=Control(L"BUTTON",L"Multi mode",BS_AUTOCHECKBOX,24,86,125,30,Multi);
        SendMessageW(multiBox,BM_SETCHECK,BST_CHECKED,0);
        hotplugBox=Control(L"BUTTON",L"Autonomous",BS_AUTOCHECKBOX,155,86,145,30,Hotplug);
        sourceBox=Control(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL,310,86,470,220,Source);
        refreshButton=Control(L"BUTTON",L"Refresh devices",BS_PUSHBUTTON,794,86,180,30,Refresh);
        Control(L"BUTTON",L"Newer",BS_PUSHBUTTON,630,765,82,24,NewerEvents);
        Control(L"BUTTON",L"Older",BS_PUSHBUTTON,720,765,82,24,OlderEvents);
        clearButton=Control(L"BUTTON",L"Clear journal",BS_PUSHBUTTON,810,765,154,24,ClearEvents);
        statusBox=Control(L"STATIC",L"Direct XInput available. Choose a trusted project DLL to test GameInput.",SS_LEFT,24,122,950,25);
        Control(L"BUTTON",L"Low motor",BS_PUSHBUTTON,24,692,112,28,Low);
        Control(L"BUTTON",L"High motor",BS_PUSHBUTTON,143,692,112,28,High);
        Control(L"BUTTON",L"LT rumble",BS_PUSHBUTTON,262,692,112,28,Left);
        Control(L"BUTTON",L"RT rumble",BS_PUSHBUTTON,381,692,112,28,Right);
        Control(L"BUTTON",L"Stop",BS_PUSHBUTTON,500,692,80,28,Stop);
        Control(L"BUTTON",L"API latency",BS_PUSHBUTTON,590,692,150,28,Latency);
        Control(L"BUTTON",L"Performance",BS_PUSHBUTTON,750,692,110,28,Performance);
        Control(L"BUTTON",L"CI report",BS_PUSHBUTTON,866,692,108,28,Report);
        Control(L"BUTTON",L"Logs",BS_PUSHBUTTON,866,726,108,24,Logs);
        Control(L"BUTTON",L"Compatibility",BS_PUSHBUTTON,710,726,146,24,Compatibility);
        latencyBox=Control(L"STATIC",L"Select a device and click API latency.",SS_LEFT,24,726,680,24);
        {auto p=exeDir+L"\\..\\gameinput.dll";if(!Exists(p))p=exeDir+L"\\gameinput.dll";if(Exists(p))Label(pathBox,p.c_str());}
        if(!font || !pathBox || !browseButton || !loadButton || !multiBox || !hotplugBox || !sourceBox || !refreshButton || !statusBox || !latencyBox || !clearButton)
            return -1;
        inventory=new (std::nothrow) GuiInventory{};
        if(!inventory)return -1;
        sessionStart=GetTickCount64();
        UpdateTopology(true);
        SelectPage(Page::Controllers);
        SetViewport(h,0,0);
        if(smoke){
            auto visible=[&](int id){
                HWND child=GetDlgItem(h,id);
                return child && (GetWindowLongPtrW(child,GWL_STYLE)&WS_VISIBLE)!=0;
            };
            for(int i=0;i<center_navigation::Count;++i){
                SendMessageW(h,WM_COMMAND,MAKEWPARAM(NavFirst+i,BN_CLICKED),reinterpret_cast<LPARAM>(nav[i]));
                if(page!=static_cast<Page>(i) || visible(Low)!=(page==Page::Controllers) ||
                    visible(EditConfig)!=(page==Page::Configuration) ||
                    visible(Performance)!=(page==Page::Performance) ||
                    visible(Logs)!=(page==Page::Logs) ||
                    visible(Compatibility)!=(page==Page::Compatibility) ||
                    visible(ClearEvents)!=(page==Page::Controllers||page==Page::Hotplug))return -1;
            }
            SelectPage(Page::Controllers);
        }
        if(!SetTimer(h,1,16,nullptr))return -1;
        if(smoke && !config_editor::Show(h,exeDir+L"\\gameinput-smoke-unused.ini",true))return -1;
        if(smoke && !log_view::Show(h,exeDir+L"\\",true))return -1;
        if(smoke){
            performance_view::Result example;
            example.name=L"Synthetic smoke data";example.complete=true;
            example.samples.success={1,2,3,4,5};example.samples.unsuccessful={8,9};
            const std::vector<performance_view::Result> results{example};
            if(!performance_view::Show(h,results,performance_view::Report(results),true))return -1;
            if(!center_report::Show(h,L"Synthetic report",L"Smoke preview",center_theme::Green,true))return -1;
        }
        if(smoke && !SetTimer(h,2,400,nullptr))return -1;
        if(liveSmoke && !SetTimer(h,2,5000,nullptr))return -1;
        return 0;
    case WM_DRAWITEM:{
        auto* item=reinterpret_cast<DRAWITEMSTRUCT*>(lp);
        if(item && item->CtlID>=NavFirst && item->CtlID<NavFirst+center_navigation::Count){
            const auto target=static_cast<Page>(item->CtlID-NavFirst);
            const bool active=target==page;
            HBRUSH b=CreateSolidBrush(active?RGB(24,73,46):RGB(22,33,45));
            FillRect(item->hDC,&item->rcItem,b);DeleteObject(b);
            SetBkMode(item->hDC,TRANSPARENT);
            SetTextColor(item->hDC,active?RGB(117,239,159):RGB(221,231,242));
            auto old=SelectObject(item->hDC,font);
            RECT label=item->rcItem;label.left+=12;
            DrawTextW(item->hDC,center_navigation::Name(target),-1,&label,DT_SINGLELINE|DT_VCENTER|DT_LEFT);
            SelectObject(item->hDC,old);
            if(item->itemState&ODS_FOCUS)DrawFocusRect(item->hDC,&item->rcItem);
            return TRUE;
        }
        break;
    }
    case WM_COMMAND:return HandleCommand(h,wp);
    case WM_CTLCOLORSTATIC:
        if(panelBrush){HDC dc=reinterpret_cast<HDC>(wp);SetTextColor(dc,RGB(221,231,242));SetBkColor(dc,RGB(16,24,36));return reinterpret_cast<LRESULT>(panelBrush);}
        break;
    case WM_SIZE:
        if(wp!=SIZE_MINIMIZED)SetViewport(h,viewX,viewY);return 0;
    case WM_HSCROLL:
        if(!lp)ScrollViewport(h,false,LOWORD(wp));return 0;
    case WM_VSCROLL:
        if(!lp)ScrollViewport(h,true,LOWORD(wp));return 0;
    case WM_MOUSEWHEEL:{
        const int steps=GET_WHEEL_DELTA_WPARAM(wp)/WHEEL_DELTA;
        if(GET_KEYSTATE_WPARAM(wp)&MK_SHIFT)SetViewport(h,viewX-steps*72,viewY);
        else SetViewport(h,viewX,viewY-steps*72);
        return 0;
    }
    case WM_ERASEBKGND:
        // WM_PAINT owns the entire client background; avoid an intermediate erase.
        return 1;
    case WM_TIMER:
        if(wp==2){
            if(liveSmoke && (liveTicks<25||livePaints<2||liveClicks!=center_navigation::Count))exitStatus=1;
            DestroyWindow(h);return 0;
        }
        if(closing||wp!=1||!inventory)return 0;
        if(liveSmoke){
            ++liveTicks;
            if(liveTicks==5)SetWindowPos(h,nullptr,0,0,900,650,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
            if(liveTicks==10)SetViewport(h,100,100);
            if(liveTicks==15)SetViewport(h,0,0);
            if(liveTicks==16){
                // Client-background mouse messages and native focus changes.
                SendMessageW(h,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(Sidebar+10,140));
                SendMessageW(h,WM_LBUTTONUP,0,MAKELPARAM(Sidebar+10,140));
            }
            if(liveTicks>=18&&liveTicks<18+center_navigation::Count){
                const unsigned i=liveTicks-18;
                SetFocus(nav[i]);
                SendMessageW(nav[i],BM_CLICK,0,0);
                if(page==static_cast<Page>(i))++liveClicks;
                else exitStatus=1;
                UpdateWindow(h);
            }
            if(liveTicks==25){
                SetFocus(nav[0]);SendMessageW(nav[0],BM_CLICK,0,0);
                if(page!=Page::Controllers)exitStatus=1;
            }
        }
        if(stopAt && GetTickCount64()>=stopAt)StopRumble();
        UpdateTopology();PollSelected();
        if(!valid && (rumbleSlot>=0 || rumbleDevice))StopRumble();
        if(!IsIconic(h)&&(page==Page::Controllers||page==Page::Hotplug))InvalidateRect(h,nullptr,FALSE);
        return 0;
    case WM_PAINT:{
        PAINTSTRUCT ps{};HDC dc=BeginPaint(h,&ps);
        RECT client{};GetClientRect(h,&client);
        bool drawn=false;
        if(dc&&EnsureFrame(dc)){
            Draw(frameDC);
            const int width=(std::min)(W-viewX,static_cast<int>(client.right));
            const int height=(std::min)(H-viewY,static_cast<int>(client.bottom));
            if(width>0&&height>0){
                drawn=BitBlt(dc,0,0,width,height,frameDC,viewX,viewY,SRCCOPY)!=FALSE;
                if(drawn&&panelBrush){
                    // Only fill the strips not covered by the frame, never flash
                    // a solid color across the already double-buffered canvas.
                    RECT right{width,0,client.right,client.bottom};
                    RECT bottom{0,height,width,client.bottom};
                    if(right.right>right.left)FillRect(dc,&right,panelBrush);
                    if(bottom.bottom>bottom.top)FillRect(dc,&bottom,panelBrush);
                }
            }
        }
        if(!drawn&&dc){
            if(panelBrush)FillRect(dc,&client,panelBrush);
            else FillRect(dc,&client,GetSysColorBrush(COLOR_WINDOW));
            if(!viewX&&!viewY)Draw(dc);
        }
        if(liveSmoke&&drawn)++livePaints;
        EndPaint(h,&ps);return 0;}
    case WM_DESTROY:closing=true;KillTimer(h,1);KillTimer(h,2);StopRumble();StopSubscription();ReleaseFrame();if(font)DeleteObject(font);if(headingFont)DeleteObject(headingFont);if(panelBrush)DeleteObject(panelBrush);PostQuitMessage(exitStatus);return 0;
    }
    return DefWindowProcW(h,msg,wp,lp);
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR cmd,int show)
{
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token=0;
    if(Gdiplus::GdiplusStartup(&token,&input,nullptr)!=Gdiplus::Ok)return 1;
    struct GraphicsLifetime { ULONG_PTR token; ~GraphicsLifetime(){Gdiplus::GdiplusShutdown(token);} } lifetime{token};
    if(wcscmp(cmd,L"--render-preview")==0)return RenderPreview();
    smoke=wcscmp(cmd,L"--smoke")==0;liveSmoke=wcscmp(cmd,L"--live-smoke")==0;
    demo=smoke || wcscmp(cmd,L"--demo")==0;
    exeDir=ModuleDir();
    WNDCLASSW cls{};cls.hInstance=instance;cls.lpfnWndProc=Wnd;cls.lpszClassName=L"GameInputTestCenter";
    cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    if(!RegisterClassW(&cls))return 1;
    RECT rect{0,0,W,H};const DWORD style=WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN|WS_HSCROLL|WS_VSCROLL;
    AdjustWindowRect(&rect,style,FALSE);
    int width=rect.right-rect.left,height=rect.bottom-rect.top;
    RECT work{};
    if(SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0)){
        width=(std::min)(width,static_cast<int>(work.right-work.left));
        height=(std::min)(height,static_cast<int>(work.bottom-work.top));
    }
    HWND h=CreateWindowW(cls.lpszClassName,L"GameInput Test Center - 1.5.0-dev",style,CW_USEDEFAULT,CW_USEDEFAULT,
        width,height,nullptr,nullptr,instance,nullptr);
    if(!h)return 1;
    ShowWindow(h,(smoke||liveSmoke)?SW_SHOWNOACTIVATE:show);UpdateWindow(h);
    MSG msg{};int result;while((result=GetMessageW(&msg,nullptr,0,0))>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
    return result<0?1:static_cast<int>(msg.wParam);
}
