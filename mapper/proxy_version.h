// Relays every version.dll export to the system DLL (x64, GCC/MinGW syntax).
#pragma once
extern "C" {
#define PROXY_COUNT 17
static const char* const proxyNames[PROXY_COUNT]={"GetFileVersionInfoA","GetFileVersionInfoByHandle","GetFileVersionInfoExA","GetFileVersionInfoExW","GetFileVersionInfoSizeA","GetFileVersionInfoSizeExA","GetFileVersionInfoSizeExW","GetFileVersionInfoSizeW","GetFileVersionInfoW","VerFindFileA","VerFindFileW","VerInstallFileA","VerInstallFileW","VerLanguageNameA","VerLanguageNameW","VerQueryValueA","VerQueryValueW"};
__attribute__((used)) void* proxyReal[PROXY_COUNT];
__attribute__((naked)) void p_GetFileVersionInfoA(void){__asm__("jmp *proxyReal+0(%rip)");}
__attribute__((naked)) void p_GetFileVersionInfoByHandle(void){__asm__("jmp *proxyReal+8(%rip)");}
__attribute__((naked)) void p_GetFileVersionInfoExA(void){__asm__("jmp *proxyReal+16(%rip)");}
__attribute__((naked)) void p_GetFileVersionInfoExW(void){__asm__("jmp *proxyReal+24(%rip)");}
__attribute__((naked)) void p_GetFileVersionInfoSizeA(void){__asm__("jmp *proxyReal+32(%rip)");}
__attribute__((naked)) void p_GetFileVersionInfoSizeExA(void){__asm__("jmp *proxyReal+40(%rip)");}
__attribute__((naked)) void p_GetFileVersionInfoSizeExW(void){__asm__("jmp *proxyReal+48(%rip)");}
__attribute__((naked)) void p_GetFileVersionInfoSizeW(void){__asm__("jmp *proxyReal+56(%rip)");}
__attribute__((naked)) void p_GetFileVersionInfoW(void){__asm__("jmp *proxyReal+64(%rip)");}
__attribute__((naked)) void p_VerFindFileA(void){__asm__("jmp *proxyReal+72(%rip)");}
__attribute__((naked)) void p_VerFindFileW(void){__asm__("jmp *proxyReal+80(%rip)");}
__attribute__((naked)) void p_VerInstallFileA(void){__asm__("jmp *proxyReal+88(%rip)");}
__attribute__((naked)) void p_VerInstallFileW(void){__asm__("jmp *proxyReal+96(%rip)");}
__attribute__((naked)) void p_VerLanguageNameA(void){__asm__("jmp *proxyReal+104(%rip)");}
__attribute__((naked)) void p_VerLanguageNameW(void){__asm__("jmp *proxyReal+112(%rip)");}
__attribute__((naked)) void p_VerQueryValueA(void){__asm__("jmp *proxyReal+120(%rip)");}
__attribute__((naked)) void p_VerQueryValueW(void){__asm__("jmp *proxyReal+128(%rip)");}
}
