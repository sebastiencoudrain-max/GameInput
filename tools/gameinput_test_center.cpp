// Native Win32 test center; reuse the CLI's actual ABI and reading helpers.
#define wmain diagnostic_wmain
#include "gameinput_test.cpp"
#undef wmain
#include "../gamepad_conversion.h"
#include <commdlg.h>
#include <shellapi.h>
#include <string>
#include <vector>

namespace {
constexpr int W=1000, H=740;
enum { Browse=101, Load, Multi, Source, Refresh, Low, High, Left, Right, Stop, Latency, Report };
HWND window, pathBox, multiBox, sourceBox, statusBox, latencyBox, loadButton, browseButton, refreshButton;
HFONT font;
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
void Shape(HDC dc,int x,int y,int w,int h,COLORREF fill,bool circle=false)
{
    HBRUSH b=CreateSolidBrush(fill);auto old=SelectObject(dc,b);
    auto pen=SelectObject(dc,GetStockObject(NULL_PEN));
    if(circle)Ellipse(dc,x,y,x+w,y+h);else RoundRect(dc,x,y,x+w,y+h,16,16);
    SelectObject(dc,pen);SelectObject(dc,old);DeleteObject(b);
}
void ControllerBody(HDC dc)
{
    // Original stylized Xbox-like silhouette, including two hand grips.
    HBRUSH b=CreateSolidBrush(RGB(28,40,59));
    HPEN pen=CreatePen(PS_SOLID,2,RGB(72,91,117));
    auto ob=SelectObject(dc,b);auto op=SelectObject(dc,pen);
    BeginPath(dc);MoveToEx(dc,230,190,nullptr);
    POINT curves[]={
        {300,173},{385,190},{500,190},
        {615,190},{700,173},{770,190},
        {845,210},{877,310},{900,410},
        {923,510},{882,561},{830,550},
        {780,540},{738,486},{688,480},
        {610,465},{390,465},{312,480},
        {262,486},{220,540},{170,550},
        {118,561},{77,510},{100,410},
        {123,310},{155,210},{230,190}
    };
    PolyBezierTo(dc,curves,_countof(curves));CloseFigure(dc);EndPath(dc);StrokeAndFillPath(dc);
    SelectObject(dc,op);SelectObject(dc,ob);DeleteObject(pen);DeleteObject(b);
}
void ButtonFace(HDC dc,int x,int y,int w,int h,const wchar_t* name,GameInputGamepadButtons bit,bool circle=false)
{
    bool pressed=valid && (state.buttons&bit)!=0;
    Shape(dc,x,y,w,h,pressed?RGB(35,203,139):RGB(58,72,93),circle);
    RECT r{x,y,x+w,y+h};SetTextColor(dc,pressed?RGB(8,35,27):RGB(230,238,248));SetBkMode(dc,TRANSPARENT);
    DrawTextW(dc,name,-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
}
void Stick(HDC dc,int x,int y,float a,float b,const wchar_t* name,GameInputGamepadButtons click)
{
    Shape(dc,x,y,126,126,RGB(14,22,35),true);
    HPEN pen=CreatePen(PS_SOLID,1,RGB(67,83,106));auto old=SelectObject(dc,pen);
    MoveToEx(dc,x+63,y+7,nullptr);LineTo(dc,x+63,y+119);MoveToEx(dc,x+7,y+63,nullptr);LineTo(dc,x+119,y+63);
    SelectObject(dc,old);DeleteObject(pen);
    const int dx=static_cast<int>((std::max)(-1.f,(std::min)(1.f,a))*44);
    const int dy=static_cast<int>((std::max)(-1.f,(std::min)(1.f,b))*44);
    Shape(dc,x+48+dx,y+48-dy,30,30,(state.buttons&click)?RGB(35,203,139):RGB(94,159,249),true);
    wchar_t s[120];swprintf_s(s,L"%ls  X %+.3f  Y %+.3f",name,a,b);Text(dc,x-10,y+133,s);
}
void Trigger(HDC dc,int x,int y,float v,const wchar_t* name)
{
    Shape(dc,x,y,160,20,RGB(58,72,93));
    if(v>0)Shape(dc,x,y,static_cast<int>(160*(std::min)(1.f,v)),20,RGB(35,203,139));
    wchar_t s[80];swprintf_s(s,L"%ls %.3f",name,v);Text(dc,x,y-23,s);
}
void Draw(HDC dc)
{
    RECT r{0,0,W,H};HBRUSH bg=CreateSolidBrush(RGB(16,24,39));FillRect(dc,&r,bg);DeleteObject(bg);
    auto old=SelectObject(dc,font);
    Text(dc,24,14,L"GAMEINPUT  /  TEST CENTER",RGB(100,185,255));
    Text(dc,24,150,demo?L"DEMO - SIMULATED INPUT":(valid?L"INPUT LIVE":L"NO ACTIVE READING"),valid?RGB(35,203,139):RGB(255,178,92));
    ControllerBody(dc);
    Shape(dc,170,237,660,264,RGB(40,54,75));
    Trigger(dc,208,223,state.leftTrigger,L"LT");Trigger(dc,632,223,state.rightTrigger,L"RT");
    ButtonFace(dc,208,255,160,36,L"LB",GameInputGamepadLeftShoulder);
    ButtonFace(dc,632,255,160,36,L"RB",GameInputGamepadRightShoulder);
    Stick(dc,210,310,state.leftThumbstickX,state.leftThumbstickY,L"L3",GameInputGamepadLeftThumbstick);
    Stick(dc,530,390,state.rightThumbstickX,state.rightThumbstickY,L"R3",GameInputGamepadRightThumbstick);
    ButtonFace(dc,429,292,55,32,L"VIEW",GameInputGamepadView);
    ButtonFace(dc,516,292,55,32,L"MENU",GameInputGamepadMenu);
    ButtonFace(dc,418,405,38,38,L"UP",GameInputGamepadDPadUp);
    ButtonFace(dc,418,481,38,38,L"DN",GameInputGamepadDPadDown);
    ButtonFace(dc,380,443,38,38,L"<",GameInputGamepadDPadLeft);
    ButtonFace(dc,456,443,38,38,L">",GameInputGamepadDPadRight);
    ButtonFace(dc,734,305,44,44,L"Y",GameInputGamepadY,true);
    ButtonFace(dc,687,352,44,44,L"X",GameInputGamepadX,true);
    ButtonFace(dc,781,352,44,44,L"B",GameInputGamepadB,true);
    ButtonFace(dc,734,399,44,44,L"A",GameInputGamepadA,true);
    wchar_t raw[250];swprintf_s(raw,L"Mask 0x%04X   |   Sequence / packet %llu   |   Timestamp %llu us   |   Observed changes/s %u",
        static_cast<unsigned>(state.buttons),static_cast<unsigned long long>(sequence),static_cast<unsigned long long>(stamp),observed);
    Text(dc,24,575,raw);
    Text(dc,24,600,L"Green = pressed / active. No Guide button in this ABI. Rates are observed, not hardware polling.");
    Text(dc,24,684,L"Latency = API service time, not physical button-to-display lag.");
    SelectObject(dc,old);
}
LRESULT CALLBACK Wnd(HWND h,UINT msg,WPARAM wp,LPARAM lp)
{
    switch(msg)
    {
    case WM_CREATE:
        window=h;
        font=CreateFontW(-17,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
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
    case WM_DESTROY:KillTimer(h,1);KillTimer(h,2);StopRumble();if(font)DeleteObject(font);PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(h,msg,wp,lp);
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR cmd,int show)
{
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
