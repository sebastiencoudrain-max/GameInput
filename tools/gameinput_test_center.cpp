// Native Win32 test center; reuse the CLI's actual ABI and reading helpers.
#define wmain diagnostic_wmain
#include "gameinput_test.cpp"
#undef wmain
#include "../gamepad_conversion.h"
#include <commdlg.h>
#include <shellapi.h>
#include <string>
#include <vector>
#include "controller_visual.h"

namespace {
constexpr int W=1000, H=740;
enum { Browse=101, Load, Multi, Source, Refresh, Low, High, Left, Right, Stop, Latency, Report };
HWND window, pathBox, multiBox, sourceBox, statusBox, latencyBox, loadButton, browseButton, refreshButton;
HFONT font, headingFont;
HBRUSH panelBrush;
HMODULE module=nullptr;
IGameInput* api=nullptr;
Inventory* inventory=nullptr; // process lifetime if callback unregister is unsupported
std::vector<IGameInputDevice*> devices;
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
    wchar_t p[32768]{};
    DWORD n=GetModuleFileNameW(nullptr,p,static_cast<DWORD>(_countof(p)));
    if (!n || n>=_countof(p)) return L".";
    std::wstring s(p,n); auto pos=s.find_last_of(L"\\/");
    return pos==std::wstring::npos?L".":s.substr(0,pos);
}
bool Exists(const std::wstring& p)
{
    DWORD a=GetFileAttributesW(p.c_str()); return a!=INVALID_FILE_ATTRIBUTES && !(a&FILE_ATTRIBUTE_DIRECTORY);
}
void Label(HWND h,const wchar_t* s){SetWindowTextW(h,s);}
HWND Control(const wchar_t* cls,const wchar_t* name,DWORD style,int x,int y,int w,int h,int id=0)
{
    HWND c=CreateWindowExW(0,cls,name,WS_CHILD|WS_VISIBLE|style,x,y,w,h,window,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
    SendMessageW(c,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE); return c;
}
void StopRumble()
{
    if(rumbleDevice){const GameInputRumbleParams zero{}; rumbleDevice->SetRumbleState(&zero); rumbleDevice->SetRumbleState(nullptr);}
    if(rumbleSlot>=0){XINPUT_VIBRATION zero{};XInputSetState(static_cast<DWORD>(rumbleSlot),&zero);}
    rumbleDevice=nullptr;rumbleSlot=-1;stopAt=0;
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
void RebuildSources()
{
    StopRumble();
    devices.clear();
    SendMessageW(sourceBox,CB_RESETCONTENT,0,0);
    for(unsigned i=0;i<4;++i)
    {
        wchar_t text[100];XINPUT_STATE raw{};
        swprintf_s(text,L"XInput %u - %ls",i,XInputGetState(i,&raw)==ERROR_SUCCESS?L"connected":L"empty");
        SendMessageW(sourceBox,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(text));
    }
    if(api)
    {
        // Fresh one-shot enumeration: context stays alive for the project ABI.
        // Do not repeatedly register on the timer.
        if(!inventory)inventory=new Inventory{};
        {std::lock_guard<std::mutex> lock(inventory->mutex);
         for(unsigned i=0;i<inventory->count;++i)inventory->entries[i].connected=false;}
        GameInputCallbackToken token=0;
        HRESULT hr=api->RegisterDeviceCallback(nullptr,GameInputKindGamepad,GameInputDeviceConnected,
            GameInputBlockingEnumeration,inventory,OnDevice,&token);
        Entry entries[MaxDevices]{};
        if(SUCCEEDED(hr))
            for(unsigned i=0,n=Snapshot(*inventory,entries);i<n;++i)
            {
                if(!entries[i].connected)continue;
                devices.push_back(entries[i].device);
                wchar_t text[100];swprintf_s(text,L"GameInput #%u",static_cast<unsigned>(devices.size()));
                SendMessageW(sourceBox,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(text));
            }
        api->StopCallback(token);
        api->UnregisterCallback(token,1000000);
        // Retain at most MaxDevices unique objects and one callback context for
        // the process, including legacy DLLs with unsupported unregister.
        // Refresh is explicit, never on the timer.
        selected=devices.empty()?0:4;
        Label(statusBox,FAILED(hr)?L"Enumeration failed. XInput direct remains available.":L"DLL loaded. Refresh after changing controllers.");
    } else selected=0;
    SendMessageW(sourceBox,CB_SETCURSEL,selected,0);
    lastSequence=0;changes=observed=0;rateStart=GetTickCount64();
}
void BrowseDll()
{
    StopRumble();
    wchar_t file[32768]{};
    OPENFILENAMEW of{};of.lStructSize=sizeof(of);of.hwndOwner=window;of.lpstrFile=file;of.nMaxFile=_countof(file);
    of.lpstrFilter=L"GameInput DLL (*.dll)\0*.dll\0All files\0*.*\0";of.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR;
    if(GetOpenFileNameW(&of))Label(pathBox,file);
}
void LoadDll()
{
    if(module || demo)return;
    StopRumble();
    wchar_t raw[32768]{},absolute[32768]{};
    GetWindowTextW(pathBox,raw,_countof(raw));
    if(!*raw){BrowseDll();GetWindowTextW(pathBox,raw,_countof(raw));}
    if(!*raw)return;
    DWORD n=GetFullPathNameW(raw,_countof(absolute),absolute,nullptr);
    if(!n || n>=_countof(absolute)){Label(statusBox,L"Invalid DLL path.");return;}
    SetEnvironmentVariableW(L"GAMEINPUT2XINPUT_LOG",L"0");
    SetEnvironmentVariableW(L"GAMEINPUT2XINPUT_MULTIPAD",SendMessageW(multiBox,BM_GETCHECK,0,0)==BST_CHECKED?L"1":L"0");
    module=LoadLibraryExW(absolute,nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!module){Label(statusBox,L"Cannot load DLL. Check architecture and file.");return;}
    auto create=reinterpret_cast<CreateFn>(GetProcAddress(module,"GameInputCreate"));
    if(!create || FAILED(create(&api)) || !api)
    {
        Label(statusBox,L"GameInputCreate failed. Restart to select another DLL.");
        api=nullptr;
    }
    EnableWindow(loadButton,FALSE);EnableWindow(browseButton,FALSE);EnableWindow(pathBox,FALSE);EnableWindow(multiBox,FALSE);
    if(api)RebuildSources();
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
void Text(HDC dc,int x,int y,const wchar_t* s,COLORREF color=RGB(224,233,245))
{
    SetTextColor(dc,color);SetBkMode(dc,TRANSPARENT);TextOutW(dc,x,y,s,static_cast<int>(wcslen(s)));
}
void Draw(HDC dc)
{
    RECT r{0,0,W,H};HBRUSH bg=CreateSolidBrush(RGB(16,24,36));FillRect(dc,&r,bg);DeleteObject(bg);
    auto old=SelectObject(dc,headingFont?headingFont:font);
    Text(dc,24,9,L"GameInput Test Center",RGB(235,241,247));
    SelectObject(dc,font);
    Text(dc,750,14,L"XINPUT / GAMEINPUT",RGB(143,166,185));
    Text(dc,24,150,demo?L"DEMO  /  SIMULATED INPUT":(valid?L"INPUT LIVE":L"NO ACTIVE READING"),valid?RGB(87,218,132):RGB(255,178,92));
    {
        Gdiplus::Graphics graphics(dc);
        controller_visual::Draw(graphics,state,valid);
    }
    wchar_t raw[250];swprintf_s(raw,L"Mask 0x%04X   |   Sequence / packet %llu   |   Timestamp %llu us   |   Observed changes/s %u",
        static_cast<unsigned>(state.buttons),static_cast<unsigned long long>(sequence),static_cast<unsigned long long>(stamp),observed);
    Text(dc,24,575,raw);
    Text(dc,24,600,L"Active buttons light up. Guide and Share: visual only (not available through this ABI).",RGB(154,174,191));
    Text(dc,24,684,L"Latency = API service time, not physical button-to-display lag.",RGB(154,174,191));
    SelectObject(dc,old);
}
// Render deterministic sample artwork in CI without a controller or window.
// This is the visual panel only, not a screenshot of the native controls.
int RenderPreview()
{
    Gdiplus::Bitmap bitmap(1000,400,PixelFormat32bppARGB);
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
    }
    const CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
    return bitmap.Save(L"controller-preview.png",&png,nullptr)==Gdiplus::Ok?0:1;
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
        pathBox=Control(L"EDIT",L"",WS_BORDER|ES_AUTOHSCROLL,24,46,690,30);
        browseButton=Control(L"BUTTON",L"Browse...",BS_PUSHBUTTON,726,46,110,30,Browse);
        loadButton=Control(L"BUTTON",L"Load DLL",BS_PUSHBUTTON,848,46,126,30,Load);
        multiBox=Control(L"BUTTON",L"Multi mode",BS_AUTOCHECKBOX,24,86,145,30,Multi);
        SendMessageW(multiBox,BM_SETCHECK,BST_CHECKED,0);
        sourceBox=Control(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL,180,86,375,220,Source);
        refreshButton=Control(L"BUTTON",L"Refresh devices",BS_PUSHBUTTON,568,86,155,30,Refresh);
        statusBox=Control(L"STATIC",L"Direct XInput available. Choose a trusted project DLL to test GameInput.",SS_LEFT,24,122,950,25);
        Control(L"BUTTON",L"Low motor",BS_PUSHBUTTON,24,632,112,32,Low);
        Control(L"BUTTON",L"High motor",BS_PUSHBUTTON,143,632,112,32,High);
        Control(L"BUTTON",L"LT rumble",BS_PUSHBUTTON,262,632,112,32,Left);
        Control(L"BUTTON",L"RT rumble",BS_PUSHBUTTON,381,632,112,32,Right);
        Control(L"BUTTON",L"Stop",BS_PUSHBUTTON,500,632,80,32,Stop);
        Control(L"BUTTON",L"API latency",BS_PUSHBUTTON,590,632,150,32,Latency);
        Control(L"BUTTON",L"CI benchmark report",BS_PUSHBUTTON,750,632,224,32,Report);
        latencyBox=Control(L"STATIC",L"Select a device and click API latency.",SS_LEFT,24,710,950,24);
        {auto p=exeDir+L"\\..\\gameinput.dll";if(!Exists(p))p=exeDir+L"\\gameinput.dll";if(Exists(p))Label(pathBox,p.c_str());}
        if(!font || !pathBox || !browseButton || !loadButton || !multiBox || !sourceBox || !refreshButton || !statusBox || !latencyBox)
            return -1;
        RebuildSources();
        if(!SetTimer(h,1,16,nullptr))return -1;
        if(smoke && !SetTimer(h,2,400,nullptr))return -1;
        return 0;
    case WM_COMMAND:
        if(LOWORD(wp)==Source && HIWORD(wp)==CBN_SELCHANGE)
        {StopRumble();selected=static_cast<int>(SendMessageW(sourceBox,CB_GETCURSEL,0,0));if(selected<0)selected=0;lastSequence=0;changes=observed=0;rateStart=GetTickCount64();}
        else if(HIWORD(wp)==BN_CLICKED)
        {
            switch(LOWORD(wp)){
            case Browse:BrowseDll();break;
            case Load:LoadDll();break;
            case Refresh:RebuildSources();break;
            case Low:case High:case Left:case Right:Pulse(LOWORD(wp));break;
            case Stop:StopRumble();break;
            case Latency:MeasureSelected();break;
            case Report:{auto p=exeDir+L"\\input-latency.txt";if(!Exists(p))p=exeDir+L"\\..\\input-latency.txt";
                if(Exists(p))ShellExecuteW(h,L"open",p.c_str(),nullptr,nullptr,SW_SHOWNORMAL);
                else Label(statusBox,L"No packaged CI benchmark report found.");break;}
            }
        }return 0;
    case WM_CTLCOLORSTATIC:
        if(panelBrush){HDC dc=reinterpret_cast<HDC>(wp);SetTextColor(dc,RGB(221,231,242));SetBkColor(dc,RGB(16,24,36));return reinterpret_cast<LRESULT>(panelBrush);}
        break;
    case WM_TIMER:
        if(wp==2){DestroyWindow(h);return 0;}
        if(stopAt && GetTickCount64()>=stopAt)StopRumble();
        PollSelected();InvalidateRect(h,nullptr,FALSE);return 0;
    case WM_PAINT:{
        PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);HDC mem=CreateCompatibleDC(dc);
        HBITMAP bmp=CreateCompatibleBitmap(dc,W,H);
        if(mem && bmp){auto old=SelectObject(mem,bmp);Draw(mem);BitBlt(dc,0,0,W,H,mem,0,0,SRCCOPY);SelectObject(mem,old);}
        else Draw(dc);
        if(bmp)DeleteObject(bmp);if(mem)DeleteDC(mem);EndPaint(h,&ps);return 0;}
    case WM_DESTROY:KillTimer(h,1);KillTimer(h,2);StopRumble();if(font)DeleteObject(font);if(headingFont)DeleteObject(headingFont);if(panelBrush)DeleteObject(panelBrush);PostQuitMessage(0);return 0;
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
    smoke=wcscmp(cmd,L"--smoke")==0;demo=smoke || wcscmp(cmd,L"--demo")==0;
    exeDir=ModuleDir();
    WNDCLASSW cls{};cls.hInstance=instance;cls.lpfnWndProc=Wnd;cls.lpszClassName=L"GameInputTestCenter";
    cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    if(!RegisterClassW(&cls))return 1;
    RECT rect{0,0,W,H};const DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN;
    AdjustWindowRect(&rect,style,FALSE);
    HWND h=CreateWindowW(cls.lpszClassName,L"GameInput Test Center - Development",style,CW_USEDEFAULT,CW_USEDEFAULT,
        rect.right-rect.left,rect.bottom-rect.top,nullptr,nullptr,instance,nullptr);
    if(!h)return 1;
    ShowWindow(h,smoke?SW_SHOWNOACTIVATE:show);UpdateWindow(h);
    MSG msg{};int result;while((result=GetMessageW(&msg,nullptr,0,0))>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
    return result<0?1:static_cast<int>(msg.wParam);
}
