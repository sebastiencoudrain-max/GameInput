#include <windows.h>
typedef struct {DWORD packet;WORD b;BYTE lt,rt;SHORT lx,ly,rx,ry;} S;
#define AT(a,z) (t>=(a)&&t<(z))
DWORD WINAPI XInputGetState(DWORD i,S* s){ZeroMemory(s,sizeof *s);if(i)return 1167;
 static ULONGLONG t0;if(!t0)t0=GetTickCount64();const ULONGLONG t=GetTickCount64()-t0;s->packet=(DWORD)t;
 if(AT(1000,1150))s->b=0x1000;if(AT(1300,1450))s->b=0x4000;if(AT(1600,1750))s->lt=128;if(AT(1900,2050))s->lx=-20000;if(AT(2200,2350))s->b=0x2000;
 if(AT(2600,3600))s->b=0x100;if(AT(2900,3500))s->rx=32767;   /* left bumper, then right stick to the right */
 return 0;}
DWORD WINAPI XInputGetCapabilities(DWORD i,DWORD f,void*c){(void)f;(void)c;return i?1167:0;}
DWORD WINAPI XInputSetState(DWORD i,void*v){(void)v;return i?1167:0;}
