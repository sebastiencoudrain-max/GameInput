#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <xinput.h>
#include <setupapi.h>
#include <hidsdi.h>
#include <hidpi.h>
#include <initguid.h>
#include <devpkey.h>
#include <objbase.h>
#include <string>
#include <vector>
#include <array>
#include <cstddef>
#include <utility>
#include "hid_correlation.h"

namespace research {
struct CapsEx {
    XINPUT_CAPABILITIES caps;
    WORD vid,pid,version,unknown;
    DWORD reserved;
};
static_assert(sizeof(CapsEx)==32,"Unexpected XInput extension layout");
using ExFn=DWORD(WINAPI*)(DWORD,DWORD,DWORD,CapsEx*);
inline ExFn Extended(){
    static const auto fn=reinterpret_cast<ExFn>(GetProcAddress(GetModuleHandleW(L"xinput1_4.dll"),MAKEINTRESOURCEA(108)));
    return fn;
}
struct Slot {
    DWORD result=ERROR_DEVICE_NOT_CONNECTED,exResult=ERROR_NOT_SUPPORTED;
    XINPUT_STATE state{};
    CapsEx caps{};
    bool baseline=false,pressed=false;
    WORD mask=0; uint64_t maskSince=0;
    std::vector<std::pair<uint64_t,WORD>> changes;
    correlation::Trace trace;
    correlation::Model Model()const{return {caps.vid,caps.pid,caps.version};}
    bool Connected()const{return result==ERROR_SUCCESS;}
};
inline void Metadata(Slot& s,DWORD i){
    s.caps={};
    auto fn=Extended();
    s.exResult=fn?fn(1,i,0,&s.caps):ERROR_NOT_SUPPORTED;
    if(s.exResult!=ERROR_SUCCESS)s.caps={};
}
struct Hid {
    HANDLE handle=nullptr;
    correlation::Model model{};
    DWORD version=0;
    std::wstring path,product,serial,container;
    std::vector<std::max_align_t> preparsed;
    bool supported=false,baseline=false,pressed=false;
    UCHAR reportId=0;
    USHORT reportLength=0;
    ULONG usageCapacity=0;
    correlation::Trace trace;
    unsigned reports=0;
    std::vector<USAGE> usages;
    std::vector<std::pair<uint64_t,std::vector<USAGE>>> changes;
    PHIDP_PREPARSED_DATA Data(){return reinterpret_cast<PHIDP_PREPARSED_DATA>(preparsed.data());}
};
inline bool GameUsage(USHORT page,USHORT usage){return page==1&&(usage==4||usage==5||usage==8);}
inline std::wstring DeviceName(HANDLE h){
    UINT n=0;if(GetRawInputDeviceInfoW(h,RIDI_DEVICENAME,nullptr,&n)==UINT(-1)||!n||n>32768)return {};
    std::vector<wchar_t> b(n+1);
    if(GetRawInputDeviceInfoW(h,RIDI_DEVICENAME,b.data(),&n)==UINT(-1))return {};
    return b.data();
}
inline void Prepare(Hid& d){
    UINT bytes=0;
    if(GetRawInputDeviceInfoW(d.handle,RIDI_PREPARSEDDATA,nullptr,&bytes)==UINT(-1)||!bytes||bytes>65536)return;
    d.preparsed.resize((bytes+sizeof(std::max_align_t)-1)/sizeof(std::max_align_t));
    if(GetRawInputDeviceInfoW(d.handle,RIDI_PREPARSEDDATA,d.preparsed.data(),&bytes)==UINT(-1))return;
    HIDP_CAPS caps{};
    if(HidP_GetCaps(d.Data(),&caps)!=HIDP_STATUS_SUCCESS||!caps.NumberInputButtonCaps||caps.NumberInputButtonCaps>256)return;
    std::vector<HIDP_BUTTON_CAPS> buttons(caps.NumberInputButtonCaps);
    USHORT count=caps.NumberInputButtonCaps;
    if(HidP_GetButtonCaps(HidP_Input,buttons.data(),&count,d.Data())!=HIDP_STATUS_SUCCESS)return;
    bool found=false;
    for(USHORT i=0;i<count;++i){
        if(buttons[i].UsagePage!=9)continue;
        if(found&&d.reportId!=buttons[i].ReportID)return; // multi-report buttons not interpreted
        found=true;d.reportId=buttons[i].ReportID;
    }
    d.usageCapacity=HidP_MaxUsageListLength(HidP_Input,9,d.Data());
    d.reportLength=caps.InputReportByteLength;
    d.supported=found&&d.usageCapacity>0&&d.usageCapacity<=1024&&d.reportLength>0;
}
inline void Enrich(std::vector<Hid>& list){
    GUID guid{};HidD_GetHidGuid(&guid);
    HDEVINFO set=SetupDiGetClassDevsW(&guid,nullptr,nullptr,DIGCF_PRESENT|DIGCF_DEVICEINTERFACE);
    if(set==INVALID_HANDLE_VALUE)return;
    for(DWORD i=0;i<4096;++i){
        SP_DEVICE_INTERFACE_DATA iface{};iface.cbSize=sizeof(iface);
        if(!SetupDiEnumDeviceInterfaces(set,nullptr,&guid,i,&iface))break;
        DWORD needed=0;
        SetupDiGetDeviceInterfaceDetailW(set,&iface,nullptr,0,&needed,nullptr);
        if(needed<sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W)||needed>131072)continue;
        std::vector<std::max_align_t> buf((needed+sizeof(std::max_align_t)-1)/sizeof(std::max_align_t));
        auto detail=reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(buf.data());
        detail->cbSize=sizeof(*detail);
        SP_DEVINFO_DATA info{};info.cbSize=sizeof(info);
        if(!SetupDiGetDeviceInterfaceDetailW(set,&iface,detail,needed,nullptr,&info))continue;
        for(auto& d:list){
            if(_wcsicmp(d.path.c_str(),detail->DevicePath))continue;
            GUID container{};DEVPROPTYPE type=0;
            if(SetupDiGetDevicePropertyW(set,&info,&DEVPKEY_Device_ContainerId,&type,
                reinterpret_cast<PBYTE>(&container),sizeof(container),nullptr,0)&&type==DEVPROP_TYPE_GUID){
                const GUID zero{};wchar_t id[40]{};
                if(memcmp(&container,&zero,sizeof(GUID))&&StringFromGUID2(container,id,40))d.container=id;
            }
            HANDLE h=CreateFileW(detail->DevicePath,0,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr);
            if(h==INVALID_HANDLE_VALUE)continue;
            wchar_t name[256]{},serial[256]{};
            if(HidD_GetProductString(h,name,sizeof(name))){name[255]=0;d.product=name;}
            if(HidD_GetSerialNumberString(h,serial,sizeof(serial))){serial[255]=0;d.serial=serial;}
            CloseHandle(h);
        }
    }
    SetupDiDestroyDeviceInfoList(set);
}
inline bool Inventory(std::vector<Hid>& out){
    out.clear();UINT count=0;
    if(GetRawInputDeviceList(nullptr,&count,sizeof(RAWINPUTDEVICELIST))==UINT(-1)||count>4096)return false;
    if(!count)return true;
    std::vector<RAWINPUTDEVICELIST> list(count);
    UINT got=GetRawInputDeviceList(list.data(),&count,sizeof(RAWINPUTDEVICELIST));
    if(got==UINT(-1)||got>list.size())return false;
    for(UINT i=0;i<got;++i){
        if(list[i].dwType!=RIM_TYPEHID)continue;
        RID_DEVICE_INFO info{};info.cbSize=sizeof(info);UINT bytes=sizeof(info);
        if(GetRawInputDeviceInfoW(list[i].hDevice,RIDI_DEVICEINFO,&info,&bytes)==UINT(-1)||
            !GameUsage(info.hid.usUsagePage,info.hid.usUsage))continue;
        if(out.size()>=128)return false;
        Hid d;d.handle=list[i].hDevice;
        d.model={static_cast<uint16_t>(info.hid.dwVendorId),static_cast<uint16_t>(info.hid.dwProductId)};
        d.version=info.hid.dwVersionNumber;d.model.revision=d.version;d.path=DeviceName(d.handle);
        Prepare(d);out.push_back(std::move(d));
    }
    Enrich(out);return true;
}
inline bool Decode(Hid& d,const BYTE* report,DWORD length,std::vector<USAGE>& active){
    if(!d.supported||length!=d.reportLength||!length||report[0]!=d.reportId)return false;
    std::vector<USAGE> usages(d.usageCapacity);
    ULONG n=d.usageCapacity;
    if(HidP_GetUsages(HidP_Input,9,0,usages.data(),&n,d.Data(),
        reinterpret_cast<PCHAR>(const_cast<BYTE*>(report)),length)!=HIDP_STATUS_SUCCESS)return false;
    usages.resize(n);std::sort(usages.begin(),usages.end());
    active=std::move(usages);return true;
}
}
