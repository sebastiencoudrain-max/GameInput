// Test program: uses version.dll and XInput the way a game does, and prints
// what it receives. Compile-time variants:
//   (none)     version.dll imported, XInput loaded at run time
//   T_STATIC   both imported (link with -lxinput...)
//   T_LATE     XInput obtained first, version.dll loaded afterwards
#include <windows.h>
#include <stdio.h>
typedef struct {DWORD packet;WORD b;BYTE lt,rt;SHORT lx,ly,rx,ry;} S;
typedef DWORD (WINAPI *G)(DWORD,S*);
typedef DWORD (WINAPI *V)(const char*,DWORD*);
#ifdef T_STATIC
DWORD WINAPI XInputGetState(DWORD,S*);
#endif
static V size;
// Menu windows of keyB-mapping: visible, right place, disc drawn, focus kept by the game.
static HWND own;static int menus;
static BOOL CALLBACK count(HWND w,LPARAM p){
    char c[64];RECT r;
    if(GetClassNameA(w,c,sizeof c)&&!lstrcmpA(c,"keyb-mapping-menu")&&IsWindowVisible(w)&&GetWindowRect(w,&r)){
        HDC d=GetDC(w);const int s=r.right-r.left;
        const int ok=s>=80&&s==r.bottom-r.top&&GetPixel(d,0,0)==RGB(1,2,3)&&GetPixel(d,s/2,s/2-s/5+2)!=RGB(1,2,3)&&GetForegroundWindow()==own;
        ReleaseDC(w,d);if(ok)++*(int*)p;
    }
    return TRUE;
}
static int relay(void){DWORD z;return size&&size("kernel32.dll",&z)>0;}
static LRESULT CALLBACK proc(HWND w,UINT m,WPARAM a,LPARAM b){
    if(m==WM_KEYDOWN)printf("[key %02x]",(int)a);
    else if(m==WM_LBUTTONDOWN)printf("[click]");
    else if(m==WM_TIMER&&a==1)PostQuitMessage(0);
    return DefWindowProcA(w,m,a,b);
}
int main(void){
    G get=0;S last={0};int seen=-1,before;MSG m;
    setvbuf(stdout,0,_IONBF,0);
#ifdef T_LATE
    get=(G)(void*)GetProcAddress(LoadLibraryA("xinput1_4.dll"),"XInputGetState");
    size=(V)(void*)GetProcAddress(LoadLibraryA("version.dll"),"GetFileVersionInfoSizeA");
#else
    size=GetFileVersionInfoSizeA;
#endif
    before=relay();
    WNDCLASSA c={0};c.lpfnWndProc=proc;c.hInstance=GetModuleHandleA(0);c.lpszClassName="g";RegisterClassA(&c);
    HWND w=CreateWindowA("g","g",WS_OVERLAPPEDWINDOW|WS_VISIBLE,0,0,640,480,0,0,c.hInstance,0);
    own=w;SetForegroundWindow(w);SetCursorPos(150,150);SetTimer(w,1,5200,0);
#ifdef T_STATIC
    get=XInputGetState;
#elif !defined T_LATE
    HMODULE x=LoadLibraryA("xinput1_4.dll");if(x)get=(G)(void*)GetProcAddress(x,"XInputGetState");
#endif
    for(;;){
        while(PeekMessageA(&m,0,0,0,PM_REMOVE)){if(m.message==WM_QUIT)goto end;TranslateMessage(&m);DispatchMessageA(&m);}
        S s={0};const int on=get&&get(0,&s)==0;
        if(on!=seen){seen=on;printf(on?"{pad on}":"{pad off}");}
        if(on&&(s.b!=last.b||s.lt!=last.lt||s.lx!=last.lx))printf("{b=%04x lt=%d lx=%d}",s.b,s.lt,s.lx);
        if(on)last=s;
        int n=0;EnumWindows(count,(LPARAM)&n);if(n!=menus){menus=n;printf("{menus %d}",n);}
        Sleep(4);
    }
end:
    printf(" relay=%d/%d\n",before,relay());return 0;
}
