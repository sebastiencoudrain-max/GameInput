#pragma once
#include "hid_inventory.h"
#ifndef DIRECTINPUT_VERSION
#define DIRECTINPUT_VERSION 0x0800
#endif
#include <dinput.h>
namespace research {
inline std::wstring SetupInventory(){
    std::wostringstream o;GUID guid{};HidD_GetHidGuid(&guid);
    auto set=SetupDiGetClassDevsW(&guid,nullptr,nullptr,DIGCF_PRESENT|DIGCF_DEVICEINTERFACE);
    if(set==INVALID_HANDLE_VALUE){o<<L"SetupAPI error="<<GetLastError();return o.str();}
    unsigned games=0,unreadable=0,other=0;bool limited=false;
    for(DWORD i=0;i<4096;++i){
        SP_DEVICE_INTERFACE_DATA iface{};iface.cbSize=sizeof(iface);
        if(!SetupDiEnumDeviceInterfaces(set,nullptr,&guid,i,&iface)){
            if(GetLastError()!=ERROR_NO_MORE_ITEMS)o<<L"  Enum error="<<GetLastError()<<L"\r\n";break;
        }
        DWORD needed=0;SetupDiGetDeviceInterfaceDetailW(set,&iface,nullptr,0,&needed,nullptr);
        if(needed<sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W)||needed>131072){++unreadable;continue;}
        std::vector<std::max_align_t> buf((needed+sizeof(std::max_align_t)-1)/sizeof(std::max_align_t));
        auto detail=reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(buf.data());detail->cbSize=sizeof(*detail);
        if(!SetupDiGetDeviceInterfaceDetailW(set,&iface,detail,needed,nullptr,nullptr)){++unreadable;continue;}
        HANDLE h=CreateFileW(detail->DevicePath,0,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr);
        if(h==INVALID_HANDLE_VALUE){++unreadable;continue;}
        PHIDP_PREPARSED_DATA pp=nullptr;HIDP_CAPS caps{};
        bool ok=HidD_GetPreparsedData(h,&pp)!=FALSE;
        if(ok)ok=HidP_GetCaps(pp,&caps)==HIDP_STATUS_SUCCESS;
        if(ok&&GameUsage(caps.UsagePage,caps.Usage)){
            HIDD_ATTRIBUTES a{};a.Size=sizeof(a);HidD_GetAttributes(h,&a);
            o<<L"  Game HID "<<++games<<L" VID/PID "<<std::hex<<a.VendorID<<L":"<<a.ProductID<<L" rev "<<a.VersionNumber<<std::dec
             <<L" input bytes "<<caps.InputReportByteLength<<L" value caps "<<caps.NumberInputValueCaps
             <<L" button caps "<<caps.NumberInputButtonCaps<<L" | "<<detail->DevicePath<<L"\r\n";
        }else if(ok)++other;else ++unreadable;
        if(pp)HidD_FreePreparsedData(pp);
        CloseHandle(h);
        if(games>=128){limited=true;break;}
        if(i==4095)limited=true;
    }
    SetupDiDestroyDeviceInfoList(set);
    o<<L"  SetupAPI totals: game collections="<<games<<L" other="<<other<<L" unreadable="<<unreadable<<L" limit="<<limited<<L"\r\n";
    return o.str();
}
struct DirectInventory {std::wostringstream text;unsigned count=0;};
inline BOOL CALLBACK DirectEnum(const DIDEVICEINSTANCEW* d,VOID* context){
    auto& out=*static_cast<DirectInventory*>(context);
    wchar_t guid[40]{};StringFromGUID2(d->guidInstance,guid,40);
    out.text<<L"  DirectInput #"<<++out.count<<L" "<<d->tszProductName<<L" | instance "<<guid
        <<L" type=0x"<<std::hex<<d->dwDevType<<std::dec<<L"\r\n";
    return out.count<128?DIENUM_CONTINUE:DIENUM_STOP;
}
inline std::wstring DirectInputInventory(){
    DirectInventory out;IDirectInput8W* di=nullptr;
    HRESULT hr=DirectInput8Create(GetModuleHandleW(nullptr),DIRECTINPUT_VERSION,IID_IDirectInput8W,reinterpret_cast<void**>(&di),nullptr);
    if(SUCCEEDED(hr)&&di){hr=di->EnumDevices(DI8DEVCLASS_GAMECTRL,DirectEnum,&out,DIEDFL_ATTACHEDONLY);di->Release();}
    out.text<<L"  DirectInput enumeration status=0x"<<std::hex<<static_cast<ULONG>(hr)<<std::dec<<L" count="<<out.count<<L" (max 128; no device acquired)\r\n";
    return out.text.str();
}
}
