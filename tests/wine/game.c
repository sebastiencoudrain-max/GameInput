#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <stdio.h>
#ifdef T_winmm
#include <mmsystem.h>
#endif
#ifdef T_winhttp
#include <winhttp.h>
#endif
#ifdef T_dinput8
#include <initguid.h>
#include <dinput.h>
#endif
typedef struct {DWORD packet;WORD b;BYTE lt,rt;SHORT lx,ly,rx,ry;} S;
typedef DWORD (WINAPI *G)(DWORD,S*);
#ifdef T_xinput
DWORD WINAPI XInputGetState(DWORD,S*);
#endif
static int relay(void){
#if defined T_version
 DWORD z;return GetFileVersionInfoSizeA("kernel32.dll",&z)>0;
#elif defined T_winmm
 TIMECAPS c;DWORD a=timeGetTime();return timeGetDevCaps(&c,sizeof c)==0&&timeBeginPeriod(1)==0&&timeEndPeriod(1)==0&&timeGetTime()>=a;
#elif defined T_winhttp
 HINTERNET h=WinHttpOpen(L"t",1,0,0,0);int ok=h!=0;if(h)ok=WinHttpCloseHandle(h);return ok;
#elif defined T_dinput8
 IDirectInput8A* d=0;HRESULT r=DirectInput8Create(GetModuleHandleA(0),0x0800,&IID_IDirectInput8A,(void**)&d,0);if(d)IDirectInput8_Release(d);return r==0;
#else
 S s;DWORD r=XInputGetState(3,&s);return r==1167;
#endif
}
static LRESULT CALLBACK proc(HWND w,UINT m,WPARAM a,LPARAM b){
 if(m==WM_KEYDOWN)printf("[key %02x]",(int)a);else if(m==WM_LBUTTONDOWN)printf("[click]");else if(m==WM_TIMER&&a==1)PostQuitMessage(0);
 return DefWindowProcA(w,m,a,b);}
int main(void){setvbuf(stdout,0,_IONBF,0);int before=relay();
 WNDCLASSA c={0};c.lpfnWndProc=proc;c.hInstance=GetModuleHandleA(0);c.lpszClassName="g";RegisterClassA(&c);
 HWND w=CreateWindowA("g","g",WS_OVERLAPPEDWINDOW|WS_VISIBLE,0,0,400,300,0,0,c.hInstance,0);SetForegroundWindow(w);SetCursorPos(150,150);SetTimer(w,1,4200,0);
 G get=0;
#ifdef T_xinput
 get=XInputGetState;
#else
 HMODULE x=LoadLibraryA("xinput1_4.dll");if(x)get=(G)(void*)GetProcAddress(x,"XInputGetState");
#endif
 S last={0};int seen=-1;MSG m;
 for(;;){while(PeekMessageA(&m,0,0,0,PM_REMOVE)){if(m.message==WM_QUIT)goto end;TranslateMessage(&m);DispatchMessageA(&m);}
  S s={0};int on=get&&get(0,&s)==0;if(on!=seen){seen=on;printf(on?"{pad on}":"{pad off}");}
  if(on&&(s.b!=last.b||s.lt!=last.lt||(s.lx!=last.lx)))printf("{b=%04x lt=%d lx=%d}",s.b,s.lt,s.lx);if(on)last=s;Sleep(4);}
end:printf(" relay=%d/%d\n",before,relay());return 0;}
