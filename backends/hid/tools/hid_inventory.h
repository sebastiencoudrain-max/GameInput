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
#include <sstream>
#include <iomanip>
#include "hid_correlation.h"
#include "hid_analog.h"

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
    std::array<analog::Axis,6> axes{};
    correlation::Model Model()const{return {caps.vid,caps.pid,caps.version};}
    bool Connected()const{return result==ERROR_SUCCESS;}
};
inline void Metadata(Slot& s,DWORD i){
    s.caps={};
    auto fn=Extended();
    s.exResult=fn?fn(1,i,0,&s.caps):ERROR_NOT_SUPPORTED;
    if(s.exResult!=ERROR_SUCCESS)s.caps={};
}
struct ValueField {
    USHORT page=0,usage=0,link=0;
    UCHAR reportId=0;
    USHORT bits=0;
    int64_t logicalMin=0,logicalMax=0;
    bool hat=false,nullable=false;
    analog::Axis axis;
    unsigned invalid=0,neutral=0,validReads=0;
    LONG lastStatus=0;
    bool isNeutral=false;
};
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
    unsigned reports=0,analogReports=0;
    std::vector<ValueField> values;
    bool valuesPartial=false;
    std::wstring descriptor;
    std::vector<std::pair<uint64_t,std::vector<BYTE>>> rawSamples;
    unsigned rawReports=0,rawOmitted=0,rawTruncated=0;
    DWORD lastRawLength=0;
    LONG buttonStatus=0;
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
    std::wostringstream o;
    UINT bytes=0;
    if(GetRawInputDeviceInfoW(d.handle,RIDI_PREPARSEDDATA,nullptr,&bytes)==UINT(-1)||!bytes||bytes>65536){
        d.descriptor=L"Preparsed data size unavailable/invalid";return;
    }
    d.preparsed.resize((bytes+sizeof(std::max_align_t)-1)/sizeof(std::max_align_t));
    if(GetRawInputDeviceInfoW(d.handle,RIDI_PREPARSEDDATA,d.preparsed.data(),&bytes)==UINT(-1)){
        d.descriptor=L"Preparsed data query failed";return;
    }
    HIDP_CAPS caps{};
    const auto capStatus=HidP_GetCaps(d.Data(),&caps);
    o<<L"HidP_GetCaps status=0x"<<std::hex<<static_cast<ULONG>(capStatus)<<std::dec<<L" preparsed bytes="<<bytes<<L"\r\n";
    if(capStatus!=HIDP_STATUS_SUCCESS){d.descriptor=o.str();return;}
    d.reportLength=caps.InputReportByteLength;
    o<<L"  TLC page="<<caps.UsagePage<<L" usage="<<caps.Usage<<L" input/output/feature bytes="
      <<caps.InputReportByteLength<<L"/"<<caps.OutputReportByteLength<<L"/"<<caps.FeatureReportByteLength
      <<L" input values/buttons/data indices="<<caps.NumberInputValueCaps<<L"/"<<caps.NumberInputButtonCaps
      <<L"/"<<caps.NumberInputDataIndices<<L" link nodes="<<caps.NumberLinkCollectionNodes<<L"\r\n";
    if(caps.NumberInputValueCaps>256){d.valuesPartial=true;o<<L"  Value caps limit exceeded\r\n";}
    else if(caps.NumberInputValueCaps){
        std::vector<HIDP_VALUE_CAPS> values(caps.NumberInputValueCaps);
        USHORT count=caps.NumberInputValueCaps;
        const auto status=HidP_GetValueCaps(HidP_Input,values.data(),&count,d.Data());
        o<<L"  HidP_GetValueCaps status=0x"<<std::hex<<static_cast<ULONG>(status)<<std::dec<<L" count="<<count<<L"\r\n";
        if(status!=HIDP_STATUS_SUCCESS||count>values.size())d.valuesPartial=true;
        else for(USHORT i=0;i<count;++i){
            const auto& v=values[i];
            const unsigned lo=v.IsRange?v.Range.UsageMin:v.NotRange.Usage;
            const unsigned hi=v.IsRange?v.Range.UsageMax:v.NotRange.Usage;
            const auto maximum=analog::LogicalMaximum(v.LogicalMin,v.LogicalMax,v.BitSize);
            o<<L"  VALUE "<<i<<L" page=0x"<<std::hex<<v.UsagePage<<L" usage=0x"<<lo<<L"..0x"<<hi<<std::dec
             <<L" link="<<v.LinkCollection<<L" report="<<unsigned(v.ReportID)<<L" bits="<<v.BitSize
             <<L" count="<<v.ReportCount<<L" absolute="<<unsigned(v.IsAbsolute)<<L" null="<<unsigned(v.HasNull)
             <<L" alias="<<unsigned(v.IsAlias)<<L" range="<<unsigned(v.IsRange)
             <<L" logical="<<v.LogicalMin<<L".." <<v.LogicalMax<<L" interpreted max="<<maximum
             <<L" physical="<<v.PhysicalMin<<L".." <<v.PhysicalMax
             <<L" data index="<<(v.IsRange?v.Range.DataIndexMin:v.NotRange.DataIndex)
             <<L".." <<(v.IsRange?v.Range.DataIndexMax:v.NotRange.DataIndex)
             <<L" bitfield=0x"<<std::hex<<v.BitField<<L" units=0x"<<v.Units<<L" exponent=0x"<<v.UnitsExp<<std::dec;
            const wchar_t* reject=nullptr;
            if(v.UsagePage!=1)reject=L"non Generic Desktop";
            else if(!v.IsAbsolute)reject=L"relative flag";
            else if(!v.BitSize||v.BitSize>32)reject=L"unsupported bit width";
            else if(v.LogicalMin>=maximum)reject=L"invalid logical range";
            else if(hi<lo||hi-lo>64)reject=L"invalid/large usage range";
            else if(!v.IsRange&&v.ReportCount>1)reject=L"repeated usage/value array";
            if(reject){d.valuesPartial=true;o<<L" | REJECTED: "<<reject<<L"\r\n";continue;}
            unsigned accepted=0;
            for(unsigned u=lo;u<=hi;++u){
                if(u<0x30||u>0x39)continue;
                if(d.values.size()>=analog::MaxAxes){d.valuesPartial=true;break;}
                if(std::any_of(d.values.begin(),d.values.end(),[&](const ValueField& f){return f.page==v.UsagePage&&f.usage==u&&f.link==v.LinkCollection&&f.reportId==v.ReportID;})){d.valuesPartial=true;continue;}
                ValueField f;f.page=v.UsagePage;f.usage=static_cast<USHORT>(u);f.link=v.LinkCollection;f.reportId=v.ReportID;
                f.bits=v.BitSize;f.logicalMin=v.LogicalMin;f.logicalMax=maximum;f.hat=u==0x39;f.nullable=v.HasNull!=FALSE;
                d.values.push_back(std::move(f));++accepted;
            }
            o<<L" | accepted fields="<<accepted<<L" (others outside subset/duplicate/limit)\r\n";
        }
    }
    if(!caps.NumberInputButtonCaps||caps.NumberInputButtonCaps>256){d.descriptor=o.str();return;}
    std::vector<HIDP_BUTTON_CAPS> buttons(caps.NumberInputButtonCaps);
    USHORT count=caps.NumberInputButtonCaps;
    const auto status=HidP_GetButtonCaps(HidP_Input,buttons.data(),&count,d.Data());
    o<<L"  HidP_GetButtonCaps status=0x"<<std::hex<<static_cast<ULONG>(status)<<std::dec<<L" count="<<count<<L"\r\n";
    if(status!=HIDP_STATUS_SUCCESS||count>buttons.size()){d.descriptor=o.str();return;}
    bool found=false,multi=false;
    for(USHORT i=0;i<count;++i){
        const auto& b=buttons[i];
        o<<L"  BUTTON "<<i<<L" page=0x"<<std::hex<<b.UsagePage<<L" usage=0x"<<(b.IsRange?b.Range.UsageMin:b.NotRange.Usage)
         <<L"..0x"<<(b.IsRange?b.Range.UsageMax:b.NotRange.Usage)<<std::dec<<L" link="<<b.LinkCollection
         <<L" report="<<unsigned(b.ReportID)<<L" absolute="<<unsigned(b.IsAbsolute)<<L"\r\n";
        if(b.UsagePage!=9)continue;
        if(found&&d.reportId!=b.ReportID)multi=true;
        found=true;d.reportId=b.ReportID;
    }
    d.usageCapacity=HidP_MaxUsageListLength(HidP_Input,9,d.Data());
    d.supported=found&&!multi&&d.usageCapacity>0&&d.usageCapacity<=1024&&d.reportLength>0;
    o<<L"  Button decoder "<<(d.supported?L"supported subset":L"rejected")<<L" multi-report="<<multi<<L"\r\n";
    d.descriptor=o.str();
}
// Bounded diagnostic samples, independent of successful decoding and capture
// state. Only game-controller reports already delivered through Raw Input.
inline void RememberRaw(Hid& d,const BYTE* report,DWORD length,uint64_t now){
    ++d.rawReports;
    constexpr size_t limit=64,bytes=128;
    const size_t n=(std::min)(size_t(length),bytes);
    if(!n)return;
    d.lastRawLength=length;if(length>bytes)++d.rawTruncated;
    if(!d.rawSamples.empty()){
        const auto& last=d.rawSamples.back().second;
        if(last.size()==n&&std::equal(last.begin(),last.end(),report))return;
    }
    // Retain the first half and the most recent half, so later controls
    // are not entirely lost to earlier stick noise.
    if(d.rawSamples.size()>=limit){++d.rawOmitted;d.rawSamples.erase(d.rawSamples.begin()+limit/2);}
    d.rawSamples.emplace_back(now,std::vector<BYTE>(report,report+n));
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
inline bool DecodeValues(Hid& d,const BYTE* report,DWORD length,uint64_t now){
    if(!length||length!=d.reportLength)return false;
    bool any=false;
    for(auto& f:d.values){
        if(report[0]!=f.reportId)continue;
        ULONG raw=0;
        const auto status=HidP_GetUsageValue(HidP_Input,f.page,f.link,f.usage,&raw,d.Data(),
            reinterpret_cast<PCHAR>(const_cast<BYTE*>(report)),length);
        f.lastStatus=status;f.isNeutral=false;
        if(status!=HIDP_STATUS_SUCCESS){
            f.axis.valid=false;
            if(f.hat&&f.nullable&&status==HIDP_STATUS_NULL){f.isNeutral=true;++f.neutral;any=true;}
            else ++f.invalid;
            continue;
        }
        const auto value=analog::SignedValue(raw,f.bits,f.logicalMin<0);
        double normalized=0;
        if(!analog::Normalize(value,f.logicalMin,f.logicalMax,normalized)){
            f.axis.valid=false;f.axis.raw=value;
            if(f.hat&&analog::HatNeutral(value,f.logicalMin,f.logicalMax,f.nullable)){f.isNeutral=true;++f.neutral;any=true;}
            else ++f.invalid;
            continue;
        }
        f.axis.Set(normalized,value,now);++f.validReads;any=true;
    }
    return any;
}
inline bool Decode(Hid& d,const BYTE* report,DWORD length,std::vector<USAGE>& active){
    if(!d.supported||length!=d.reportLength||!length||report[0]!=d.reportId)return false;
    std::vector<USAGE> usages(d.usageCapacity);
    ULONG n=d.usageCapacity;
    d.buttonStatus=HidP_GetUsages(HidP_Input,9,0,usages.data(),&n,d.Data(),
        reinterpret_cast<PCHAR>(const_cast<BYTE*>(report)),length);
    if(d.buttonStatus!=HIDP_STATUS_SUCCESS||n>usages.size())return false;
    usages.resize(n);std::sort(usages.begin(),usages.end());
    active=std::move(usages);return true;
}
}
