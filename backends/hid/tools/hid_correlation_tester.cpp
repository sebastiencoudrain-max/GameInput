// Standalone read-only research tool. No GameInput DLL loaded, no output reports.
#include "hid_inventory.h"
#include "hid_offline_ui.h"
#include "hid_autonomous_ui.h"
#include "hid_backend_inventory.h"
#include "hid_session_log.h"
#include "hid_detailed_correlation.h"
#include <sstream>
#include <iomanip>
#include <cwchar>
#include <utility>
namespace {
constexpr int Start=101,Refresh=102,Auto=103,Finish=104,Save=107;
constexpr UINT_PTR Timer=1;
constexpr WORD Buttons=0xF3FF; // standard XInput buttons, no guide/reserved bits
struct App {
    HWND h{},report{},status{},automatic{},start{},finish{},logStatus{};
    research_log::Session log;
    bool initialized=false,rescanning=false,closing=false;
    correlation::AdaptiveGate gate;
    bool confirming=false,completed=false,partial=false;
    std::wstring pendingSignature;
    std::vector<correlation::Observation> history;
    uint64_t nextAudit=0,nextAnalog=0;
    HWND live{};
    std::wstring liveText;
    unsigned maxBurstDelay=750;
    uint64_t nextBackend=0;
    std::wstring backendSnapshot;
    bool directInputEnabled=true;
    std::vector<std::wstring> topologyTrace;
    unsigned topologyOmitted=0;
    uint64_t epoch=0,captureStart=0,nextMeta=0,cooldown=0;
    unsigned topologyEvents=0;
    std::array<research::Slot,4> slots{};
    std::vector<research::Hid> hid;
    bool available=false,capturing=false,inventoryOk=false,smoke=false,failed=false;
    uint64_t deadline=0,nextDisplay=0,smokeEnd=0;
    std::vector<correlation::DetailedPair> results;
    std::wstring outcome=L"No correlation performed.";
    HWND Add(const wchar_t* cls,const wchar_t* text,DWORD style,int id){
        auto child=CreateWindowW(cls,text,WS_CHILD|WS_VISIBLE|style,0,0,1,1,h,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
        if(child)SendMessageW(child,WM_SETFONT,reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)),TRUE);
        return child;
    }
    void Layout(){
        RECT r{};GetClientRect(h,&r);
        const int w=r.right,ht=r.bottom;
        MoveWindow(automatic,12,12,150,28,TRUE);
        MoveWindow(start,172,12,155,28,TRUE);
        MoveWindow(finish,337,12,100,28,TRUE);
        MoveWindow(GetDlgItem(h,Refresh),447,12,145,28,TRUE);
        MoveWindow(GetDlgItem(h,Save),602,12,130,28,TRUE);
        MoveWindow(status,12,48,(std::max)(1,w-24),44,TRUE);
        MoveWindow(logStatus,12,94,(std::max)(1,w-24),40,TRUE);
        MoveWindow(live,12,138,(std::max)(1,w-24),148,TRUE);
        MoveWindow(report,12,294,(std::max)(1,w-24),(std::max)(1,ht-306),TRUE);
    }
    void ButtonsState(){
        EnableWindow(start,available&&inventoryOk&&!capturing&&!gate.pending&&(!hid.empty()||std::any_of(slots.begin(),slots.end(),[](const research::Slot& s){return s.Connected();})));
        EnableWindow(finish,capturing);
    }
    void LogStatus(){
        const auto text=log.Ready()?L"Auto log: "+log.Path():L"Log unavailable / stopped (Windows error "+std::to_wstring(log.Error())+L"). Check folder write access.";
        if(logStatus)SetWindowTextW(logStatus,text.c_str());
    }
    void Record(const std::wstring& event){
        if(log.Ready())log.Record(event,L"Result: "+outcome+L"\r\n"+Snapshot()+DiagnosticDetails());
        LogStatus();
    }
    bool AutoEnabled()const{return automatic&&SendMessageW(automatic,BM_GETCHECK,0,0)==BST_CHECKED;}
    bool CanStart()const{
        return initialized&&available&&inventoryOk&&!gate.pending&&!closing&&!capturing&&
            (!hid.empty()||std::any_of(slots.begin(),slots.end(),[](const research::Slot& s){return s.Connected();}));
    }
    void Cancel(const wchar_t* reason){
        if(!capturing)return;
        capturing=false;completed=false;partial=false;results.clear();outcome=reason;ButtonsState();Record(L"CAPTURE CANCELLED");
    }
    void Schedule(const wchar_t* reason){
        if(topologyTrace.size()<128){std::wostringstream o;o<<GetTickCount64()<<L"ms "<<reason;
            for(unsigned i=0;i<slots.size();++i)o<<L" X"<<i<<L"="<<slots[i].result<<L"/"<<slots[i].state.dwPacketNumber;
            topologyTrace.push_back(o.str());}else ++topologyOmitted;
        const bool first=!gate.pending;
        ++topologyEvents;
        gate.Change(GetTickCount64());maxBurstDelay=(std::max)(maxBurstDelay,static_cast<unsigned>(gate.Delay()));confirming=false;pendingSignature.clear();completed=false;partial=false;
        if(capturing)Cancel(reason);
        results.clear();outcome=L"Topology changing; waiting for quiet inventory.";
        for(auto& s:slots){s.trace.clear();s.changes.clear();}
        for(auto& d:hid){d.trace.clear();d.changes.clear();}
        if(first){outcome=reason;Record(L"TOPOLOGY CHANGE DETECTED");outcome=L"Topology changing; waiting for quiet inventory.";}
        ButtonsState();
    }
    void Begin(bool autoStart=false){
        if(!CanStart())return;
        if(autoStart&&(!AutoEnabled()||GetTickCount64()<cooldown))return;
        for(auto& s:slots){s.trace.clear();s.changes.clear();for(auto& a:s.axes)a.ResetCapture();}
        for(auto& d:hid){d.trace.clear();d.changes.clear();d.reports=0;d.analogReports=0;for(auto& f:d.values){f.axis.ResetCapture();f.invalid=0;f.validReads=0;f.neutral=0;}}
        results.clear();completed=false;partial=false;capturing=true;captureStart=GetTickCount64();deadline=captureStart+15000;nextAnalog=captureStart;
        outcome=L"Capture all slots: test one button or move ONE stick axis/trigger repeatedly for 15s.";
        ButtonsState();Render();Record(autoStart?L"AUTO CAPTURE STARTED":L"CAPTURE STARTED");
    }
    void Poll(bool record){
        const auto now=GetTickCount64();
        const bool checkMeta=now>=nextMeta;
        if(checkMeta)nextMeta=now+1000;
        bool changed=false;
        std::array<bool,4> edge{},maskChange{};
        bool axisMotion=false;
        for(DWORD i=0;i<4;++i){
            auto& s=slots[i];
            XINPUT_STATE state{};
            const DWORD old=s.result,oldPacket=s.state.dwPacketNumber;
            const auto prior=s.Model();const auto priorEx=s.exResult;
            s.result=XInputGetState(i,&state);s.state=state;
            if(old!=s.result){changed=true;s.baseline=false;}
            if((checkMeta||old!=s.result)&&s.Connected()){
                research::Metadata(s,i);
                const auto current=s.Model();
                if(old==ERROR_SUCCESS&&(prior.vid!=current.vid||prior.pid!=current.pid||
                    prior.revision!=current.revision||priorEx!=s.exResult)){changed=true;s.baseline=false;}
            }
            if(!s.Connected()){s.baseline=false;s.mask=0;s.pressed=false;for(auto& a:s.axes){a.valid=false;a.anchorValid=false;}continue;}
            const auto& g=state.Gamepad;
            const std::array<int,6> raw{g.sThumbLX,g.sThumbLY,g.sThumbRX,g.sThumbRY,g.bLeftTrigger,g.bRightTrigger};
            for(unsigned k=0;k<6;++k){
                double v=0;analog::Normalize(raw[k],k<4?-32768:0,k<4?32767:255,v);
                auto& a=s.axes[k];
                a.Set(v,raw[k],now);
                if(a.DetectMotion())axisMotion=true;
            }
            if(old==ERROR_SUCCESS&&state.dwPacketNumber<oldPacket){changed=true;s.baseline=false;}
            const WORD mask=state.Gamepad.wButtons&Buttons;
            maskChange[i]=s.baseline&&mask!=s.mask;
            edge[i]=s.baseline&&((mask!=0)!=s.pressed);
            if(!s.baseline||maskChange[i])s.maskSince=now;
            s.mask=mask;s.pressed=mask!=0;s.baseline=true;
        }
        if(changed&&!rescanning){Schedule(L"XInput topology/metadata changed; capture discarded.");return;}
        if(!record||gate.pending||rescanning)return;
        if(!capturing&&(axisMotion||std::any_of(maskChange.begin(),maskChange.end(),[](bool v){return v;})))Begin(true);
        if(!capturing)return;
        for(size_t i=0;i<slots.size();++i){
            auto& s=slots[i];
            if(maskChange[i]){
                if(s.changes.size()>=correlation::MaxEdges){Cancel(L"XInput change limit exceeded.");return;}
                s.changes.emplace_back(now,s.mask);
            }
            if(edge[i]&&!correlation::Append(s.trace,now,s.pressed)){Cancel(L"XInput edge limit exceeded.");return;}
        }
    }
    std::wstring Signature(const std::vector<research::Hid>& devices)const{
        std::vector<std::wstring> keys;
        for(const auto& d:devices){
            std::wostringstream o;
            o<<reinterpret_cast<UINT_PTR>(d.handle)<<L"|" <<d.model.vid<<L":"<<d.model.pid<<L":"<<d.version
             <<L"|" <<d.path<<L"|" <<d.container<<L"|" <<d.serial;
            keys.push_back(o.str());
        }
        std::sort(keys.begin(),keys.end());
        std::wostringstream o;
        for(const auto& s:slots){
            const auto m=s.Model();
            o<<s.result<<L":"<<(s.Connected()?m.vid:0)<<L":"<<(s.Connected()?m.pid:0)
             <<L":"<<(s.Connected()?m.revision:0)<<L";";
        }
        for(const auto& k:keys)o<<k.size()<<L":"<<k;
        return o.str();
    }
    std::wstring ReadBackends()const{
        return research::SetupInventory()+(directInputEnabled?research::DirectInputInventory():L"  DirectInput enumeration disabled (--no-directinput)\r\n");
    }
    void Rescan(){
        if(rescanning||closing)return;
        rescanning=true;
        if(capturing)Cancel(L"Inventory refresh; capture discarded.");
        results.clear();completed=false;partial=false;
        inventoryOk=research::Inventory(hid);
        for(DWORD i=0;i<4;++i){slots[i]={};}
        Poll(false);
        rescanning=false;
        const auto now=GetTickCount64();
        const auto signature=Signature(hid);
        if(!initialized){
            backendSnapshot=ReadBackends();nextBackend=now+5000;
            ++epoch;initialized=true;
            outcome=L"Initial inventory; waiting for confirmation.";
            gate.Change(now);confirming=inventoryOk;pendingSignature=signature;
            ButtonsState();Render();Record(L"INITIAL INVENTORY");return;
        }
        if(!inventoryOk||!confirming||pendingSignature!=signature){
            confirming=inventoryOk;pendingSignature=signature;
            gate.ConfirmLater(now);
            outcome=inventoryOk?L"Confirming inventory with a second snapshot.":L"Inventory incomplete; waiting to retry.";
            ButtonsState();Render();return;
        }
        confirming=false;pendingSignature.clear();gate.Clear();++epoch;
        backendSnapshot=ReadBackends();nextBackend=GetTickCount64()+5000;
        outcome=L"Inventory ready. Tap one controller repeatedly; automatic capture enabled by default.";
        ButtonsState();Render();Record(L"SETTLED INVENTORY");nextAudit=now+3000;
        topologyTrace.clear();topologyOmitted=0;
    }
    void AuditInventory(uint64_t now){
        if(gate.pending||closing||now<nextAudit)return;
        nextAudit=now+3000;
        // Only audit when idle, to avoid expensive descriptor queries during capture.
        if(capturing)return;
        if(now>=nextBackend){
            nextBackend=now+5000;
            auto current=ReadBackends();
            const bool empty=hid.empty()&&std::none_of(slots.begin(),slots.end(),[](const research::Slot& v){return v.Connected();});
            if(current!=backendSnapshot||empty){backendSnapshot=std::move(current);Record(L"BACKEND INVENTORY AUDIT");}
        }
        std::vector<research::Hid> fresh;
        if(!research::Inventory(fresh)||Signature(fresh)!=Signature(hid))
            Schedule(L"Periodic HID inventory differs; capture evidence invalidated.");
    }
    void SampleAnalog(uint64_t now){
        if(!capturing||gate.pending||now<captureStart||now<nextAnalog)return;
        const auto ms=now-captureStart;
        nextAnalog=now+analog::GridMs;
        for(auto& s:slots)for(auto& a:s.axes)a.Sample(ms,now,false);
        for(auto& d:hid)for(auto& f:d.values)f.axis.Sample(ms,now,true);
    }
    bool XActivity()const{
        for(const auto& s:slots){
            if(!s.changes.empty())return true;
            for(const auto& a:s.axes)if(a.range.Active())return true;
        }
        return false;
    }
    size_t HidActivityCount(const research::Hid& d)const{
        size_t count=d.changes.size();
        for(const auto& f:d.values)if(f.axis.range.Active())++count;
        return count;
    }
    void End(bool interrupted=false){
        if(!capturing)return;
        // Final topology check before accepting any association. This is
        // observational, not an atomic guarantee against silent reassignment.
        Poll(false);
        if(!capturing||gate.pending)return;
        std::vector<research::Hid> fresh;
        if(!research::Inventory(fresh)||Signature(fresh)!=Signature(hid)){
            Schedule(L"Final HID inventory differs; capture discarded.");return;
        }
        capturing=false;cooldown=GetTickCount64()+1000;ButtonsState();
        std::vector<correlation::Trace> xs,hs;
        std::vector<correlation::Channels> xc,hc;
        bool evidenceValid=!interrupted;
        for(const auto& s:slots){
            xs.push_back(s.trace);correlation::StateChanges states;
            for(const auto& e:s.changes)states.push_back({e.first,correlation::MaskState(e.second)});
            correlation::Channels ch;bool exact=false;
            replay::Aggregate(states,int(s.trace.size()),exact);
            evidenceValid=correlation::BuildChannels(states,ch)&&exact&&correlation::Ordered(s.trace)&&evidenceValid;
            xc.push_back(std::move(ch));
        }
        for(const auto& d:hid){
            hs.push_back(d.trace);correlation::StateChanges states;
            for(const auto& e:d.changes)states.push_back({e.first,e.second});
            correlation::Channels ch;bool exact=false;
            replay::Aggregate(states,int(d.trace.size()),exact);
            evidenceValid=correlation::BuildChannels(states,ch)&&exact&&correlation::Ordered(d.trace)&&evidenceValid;
            hc.push_back(std::move(ch));
        }
        results=correlation::DetailedPairs(xs,hs,xc,hc);
        if(!evidenceValid)correlation::Invalidate(results);
        completed=true;partial=interrupted;
        std::wostringstream o;unsigned unique=0,ambiguous=0,possible=0,invalid=0;
        if(interrupted)o<<L"PARTIAL CAPTURE (window closed); diagnostic evidence only. ";
        for(const auto& p:results){
            if(p.unique){
                ++unique;o<<L"PROBABLE (temporal only) XInput "<<p.slot<<L" -> HID #"<<p.hid+1
                    <<L" (aggregate "<<p.aggregate.coverage<<L"%, unique buttons "<<p.UniqueButtons()<<L"); ";
                if(!interrupted)correlation::Remember(history,{epoch,p.slot,hid[p.hid].path,hid[p.hid].container,p.aggregate.coverage,p.UniqueButtons()});
            }else if(p.confidence==correlation::Confidence::Possible){++possible;o<<L"POSSIBLE XInput "<<p.slot<<L" -> HID #"<<p.hid+1<<L" (silent competitor); ";}
            else if(p.confidence==correlation::Confidence::Invalid)++invalid;
            else ++ambiguous;
        }
        if(ambiguous)o<<L"AMBIGUOUS "<<ambiguous<<L" candidate pair(s); ";
        if(!evidenceValid||invalid)o<<L"INVALID evidence: no association accepted; ";
        if(!unique&&!ambiguous&&!possible&&!invalid)o<<L"NO BUTTON MATCH: insufficient or inconsistent evidence. ";
        const bool xActivity=XActivity();
        for(size_t i=0;i<hid.size();++i)
            if(correlation::HidActivity(results,i,HidActivityCount(hid[i]),xActivity)==correlation::Activity::HidOnly)
                o<<L"HID #"<<i+1<<L" ACTIVE WITHOUT XINPUT ACTIVITY; ";
        outcome=o.str();if(!closing)Render();Record(interrupted?L"PARTIAL CAPTURE RESULT":L"CAPTURE RESULT");
    }
    void Raw(HRAWINPUT input){
        if(gate.pending||closing)return;
        UINT bytes=0;
        if(GetRawInputData(input,RID_INPUT,nullptr,&bytes,sizeof(RAWINPUTHEADER))==UINT(-1)||
            bytes<sizeof(RAWINPUTHEADER)||bytes>262144)return;
        std::vector<std::max_align_t> buffer((bytes+sizeof(std::max_align_t)-1)/sizeof(std::max_align_t));
        const UINT capacity=bytes;
        const UINT received=GetRawInputData(input,RID_INPUT,buffer.data(),&bytes,sizeof(RAWINPUTHEADER));
        if(received==UINT(-1)||received>capacity||received<offsetof(RAWINPUT,data.hid.bRawData))return;
        bytes=received;
        auto raw=reinterpret_cast<RAWINPUT*>(buffer.data());
        if(raw->header.dwType!=RIM_TYPEHID)return;
        auto it=std::find_if(hid.begin(),hid.end(),[&](const research::Hid& d){return d.handle==raw->header.hDevice;});
        if(it==hid.end()){Schedule(L"Unknown HID handle; capture discarded.");return;}
        const auto& data=raw->data.hid;
        const size_t offset=reinterpret_cast<const BYTE*>(data.bRawData)-reinterpret_cast<const BYTE*>(raw);
        if(offset>bytes||!data.dwSizeHid||data.dwCount>(bytes-offset)/data.dwSizeHid)return;
        // Buffered reports share receipt time; no hardware timestamp is assumed.
        const auto now=GetTickCount64();
        Poll(true);if(gate.pending)return;
        for(DWORD i=0;i<data.dwCount;++i){
            research::RememberRaw(*it,data.bRawData+size_t(i)*data.dwSizeHid,data.dwSizeHid,now);
            const bool values=research::DecodeValues(*it,data.bRawData+size_t(i)*data.dwSizeHid,data.dwSizeHid,now);
            bool motion=false;
            for(auto& f:it->values)if(f.axis.DetectMotion())motion=true;
            if(motion&&!capturing)Begin(true);
            if(capturing&&values)++it->analogReports;
            std::vector<USAGE> usages;
            if(!research::Decode(*it,data.bRawData+size_t(i)*data.dwSizeHid,data.dwSizeHid,usages))continue;
            const bool down=!usages.empty();
            const bool change=it->baseline&&usages!=it->usages;
            const bool edge=it->baseline&&it->pressed!=down;
            it->pressed=down;it->baseline=true;it->usages=std::move(usages);
            if(change&&!capturing)Begin(true);
            if(!capturing)continue;
            ++it->reports;
            if(change){
                if(it->changes.size()>=correlation::MaxEdges){Cancel(L"HID change limit exceeded.");return;}
                it->changes.emplace_back(now,it->usages);
            }
            if(edge&&!correlation::Append(it->trace,now,down)){Cancel(L"HID edge limit exceeded.");return;}
        }
    }
    std::wstring Snapshot() const {
        std::wostringstream o;
        o<<L"Research 0.4.5 | architecture "<<sizeof(void*)*8<<L"-bit | all XInput slots | capture "<<(capturing?L"active":L"inactive")<<L" | epoch "<<epoch<<L" | topology notifications "<<topologyEvents<<L" | settling "<<(gate.pending?L"yes":L"no")<<L" | quiet interval "<<gate.Delay()<<L"ms"<<L" | max burst delay "<<maxBurstDelay<<L"ms | partial "<<(partial?L"yes":L"no")<<L"\r\n";
        using WineVersion=const char* (__cdecl*)();
        auto ntdll=GetModuleHandleW(L"ntdll.dll");
        auto wine=ntdll?reinterpret_cast<WineVersion>(GetProcAddress(ntdll,"wine_get_version")):nullptr;
        if(wine){const char* version=wine();if(version)o<<L"Wine runtime: "<<version<<L"\r\n";}
        else o<<L"Wine runtime: not detected\r\n";
        o<<L"XINPUT / HID CORRELATION - read-only experimental diagnostic\r\n"
         <<L"Ordinal 108: "<<(research::Extended()?L"available (undocumented)":L"unavailable")
         <<L" | Raw Input registration: "<<(available?L"OK":L"FAILED")
         <<L" | inventory: "<<(inventoryOk?L"OK":L"FAILED/partial")<<L"\r\n\r\n";
        for(unsigned i=0;i<4;++i){
            const auto& s=slots[i];o<<L"XInput "<<i<<L": ";
            if(!s.Connected())o<<L"not available (error "<<s.result<<L")";
            else{
                o<<L"connected | VID/PID "<<std::hex<<std::setfill(L'0')<<std::setw(4)<<s.caps.vid<<L":"
                    <<std::setw(4)<<s.caps.pid<<L" rev "<<std::setw(4)<<s.caps.version<<std::dec
                    <<L" | capsEx result "<<s.exResult<<L" | packet "<<s.state.dwPacketNumber
                    <<L" | buttons "<<(s.pressed?L"pressed":L"released")<<L" | mask 0x"<<std::hex<<std::setw(4)<<s.mask<<std::dec;
                if(s.pressed&&GetTickCount64()-s.maskSince>=3000)o<<L" | unchanged held mask >=3s (not proof of stuck button)";
                unsigned candidates=0;
                for(size_t j=0;j<hid.size();++j)if(correlation::SameModel(s.Model(),hid[j].model)){
                    o<<(candidates?L", ":L" | model candidates HID #")<<j+1;++candidates;
                }
                if(!candidates)o<<L" | no VID/PID match";
                unsigned rev=0;for(size_t j=0;j<hid.size();++j)if(correlation::SameRevision(s.Model(),hid[j].model)){
                    o<<(rev?L", ":L" | VID/PID/revision candidates HID #")<<j+1;++rev;
                }
            }
            o<<L" | edges "<<s.trace.size()<<L"\r\n";
            if(!capturing&&!gate.pending)for(const auto& change:s.changes)o<<L"  X event +"<<(change.first>=captureStart?change.first-captureStart:0)<<L"ms mask=0x"<<std::hex<<change.second<<std::dec<<L"\r\n";
        }
        const auto connected=std::count_if(slots.begin(),slots.end(),[](const research::Slot& s){return s.Connected();});
        o<<L"\r\nINVENTORY COUNTS: XInput "<<connected<<L" / HID "<<hid.size()<<L" (not necessarily one-to-one)\r\n";
        o<<L"\r\nRAW INPUT HID COLLECTIONS ("<<hid.size()<<L")\r\n";
        for(size_t i=0;i<hid.size();++i){
            const auto& d=hid[i];o<<L"\r\nHID #"<<i+1<<L" "<<(d.product.empty()?L"(product unavailable)":d.product)
              <<L" | VID/PID "<<std::hex<<std::setw(4)<<d.model.vid<<L":"<<std::setw(4)<<d.model.pid
              <<L" rev "<<std::setw(4)<<d.version<<std::dec<<L"\r\n"
              <<L"  Button decoder: "<<(d.supported?L"supported subset":L"unsupported")<<L" | reports "<<d.reports
              <<L" | edges "<<d.trace.size()<<L"\r\n  ContainerID: "<<(d.container.empty()?L"unavailable":d.container)
              <<L"\r\n  Serial: "<<(d.serial.empty()?L"unavailable":d.serial)
              <<L"\r\n  Path: "<<d.path<<L"\r\n";
            if(correlation::ObservedSyntheticPattern(d.serial))o<<L"  Serial warning: observed Wine-like synthetic pattern; do not use as persistent ID.\r\n";
            o<<L"  Interface hint: "<<(d.path.find(L"&IG_")!=std::wstring::npos?L"IG marker present":L"no IG marker")<<L" (not proof of XInput support)\r\n";
            if(completed&&!gate.pending){
                const bool xActivity=XActivity();
                auto a=correlation::HidActivity(results,i,HidActivityCount(d),xActivity);
                o<<L"  Capture classification: "<<(a==correlation::Activity::Correlated?L"probable temporal correlation":a==correlation::Activity::Possible?L"possible (silent HID competitor)":a==correlation::Activity::Invalid?L"invalid evidence":a==correlation::Activity::Ambiguous?L"ambiguous":a==correlation::Activity::HidOnly?L"HID activity without XInput activity":a==correlation::Activity::Unmatched?L"active, unmatched":L"no observed activity")<<L"\r\n";
            }
            o<<L"  Active HID usages:";for(auto u:d.usages)o<<L" "<<u;o<<L"\r\n";
            if(!capturing&&!gate.pending){
                for(size_t k=0;k<slots.size();++k)if(!slots[k].trace.empty()||!d.trace.empty()){
                    const auto m=correlation::Compare(slots[k].trace,d.trace);
                    o<<L"  XInput "<<k<<L" evidence: "<<m.pairs<<L" pairs, "<<m.presses<<L" presses, "<<m.releases
                      <<L" releases, "<<m.coverage<<L"% coverage | timing collision "<<(m.timingAmbiguous?L"yes":L"no")<<L"\r\n";
                }
                for(const auto& change:d.changes){
                    o<<L"  HID event +"<<(change.first>=captureStart?change.first-captureStart:0)<<L"ms usages:";
                    for(auto u:change.second)o<<L" "<<u;o<<L"\r\n";
                }
            }
        }
        for(const auto& p:results){
            o<<L"\r\n"<<correlation::ConfidenceLabel(p.confidence)<<L" XInput "<<p.slot<<L" -> HID #"<<p.hid+1
             <<L" | aggregate "<<p.aggregate.coverage<<L"% | unique buttons "<<p.UniqueButtons()
             <<L" | "<<(correlation::SameRevision(slots[p.slot].Model(),hid[p.hid].model)?L"revision agrees":L"revision differs/unavailable")<<L"\r\n";
            for(const auto& b:p.buttons)o<<L"  Button candidate XInput mask 0x"<<std::hex<<b.x<<std::dec
                <<L" -> HID usage "<<b.h<<L" | "<<b.evidence.pairs<<L" pairs, "<<b.evidence.coverage<<L"% | "
                <<(b.unique?L"unique within pair":L"ambiguous chord/timing")<<L"\r\n";
        }
        o<<L"\r\nANALOG DIAGNOSTICS (normalized -1..1; descriptor range, not calibration)\r\n";
        for(size_t i=0;i<slots.size();++i)if(slots[i].Connected()){
            o<<L"XInput "<<i<<L":";
            for(unsigned k=0;k<6;++k){
                const auto& a=slots[i].axes[k];
                o<<L" "<<analog::Name(k)<<L"="<<a.raw;
                if(completed&&a.range.seen)o<<L" ["<<std::fixed<<std::setprecision(3)<<a.range.low<<L","<<a.range.high<<L"]";
            }o<<L"\r\n";
        }
        for(size_t j=0;j<hid.size();++j){
            const auto& d=hid[j];
            o<<L"HID #"<<j+1<<L" value fields "<<d.values.size()<<L" | decoded value reports "<<d.analogReports
             <<L" | descriptor "<<(d.valuesPartial?L"partial":L"supported subset")<<L"\r\n";
            std::vector<analog::Axis> axes;
            for(const auto& f:d.values){
                const auto& a=f.axis;
                o<<L"  page 0x"<<std::hex<<f.page<<L" usage 0x"<<f.usage<<std::dec
                 <<L" link "<<f.link<<L" report "<<unsigned(f.reportId)<<L" bits "<<f.bits
                 <<L" logical "<<f.logicalMin<<L".." <<f.logicalMax<<L" | "<<(f.hat?L"hat":L"axis")
                 <<L" | "<<(f.isNeutral?L"neutral hat":a.valid?L"valid":L"unavailable")<<L" raw "<<a.raw<<L" | invalid reads "<<f.invalid
                 <<L" | valid reads "<<f.validReads<<L" | neutral reads "<<f.neutral<<L" | HidP status=0x"<<std::hex<<static_cast<ULONG>(f.lastStatus)<<std::dec;
                if(a.range.seen)o<<L" | normalized observed "<<std::fixed<<std::setprecision(3)<<a.range.low<<L".." <<a.range.high
                    <<L" | first "<<a.range.first<<L" | last "<<a.range.last<<L" | samples "<<a.range.samples
                    <<L" | movement "<<(a.range.Active()?L"yes":L"no");
                o<<L"\r\n";
                axes.push_back(f.hat?analog::Axis{}:a);
            }
            if(completed&&!gate.pending)for(size_t i=0;i<slots.size();++i){
                for(const auto& p:analog::Candidates(slots[i].axes,axes))
                    o<<L"  Analog candidate XInput "<<i<<L" "<<analog::Name(p.x)<<L" -> HID field "<<p.h+1
                     <<L" | correlation "<<p.evidence.correlation<<L" | motion samples "<<p.evidence.motion
                     <<L" | "<<(p.evidence.inverted?L"inverted":L"same direction")
                     <<L" | "<<(p.unique?L"unique within pair":L"ambiguous")<<L" (not device identity)\r\n";
            }
        }
        o<<L"\r\nSESSION HISTORY (historical observations, never persistent identities; max 32)\r\n";
        for(const auto& v:history)o<<L"  epoch "<<v.epoch<<L" | XInput "<<v.slot<<L" | aggregate "<<v.aggregate
            <<L"% | unique buttons "<<v.buttons<<L" | ContainerID "<<(v.container.empty()?L"unavailable":v.container)
            <<L" | path "<<v.path<<L"\r\n";
        o<<L"\r\nPress-and-release slowly, only one controller. Probable is temporal evidence only, never a physical ID guarantee.\r\n"
          <<L"Session log is saved beside this executable. Serial numbers and paths may be identifying; redact before sharing.";
        return o.str();
    }
    std::wstring DiagnosticDetails()const{
        std::wostringstream o;
        o<<L"\r\nBACKEND INVENTORY (metadata only; cached at last rescan/audit)\r\n"<<backendSnapshot
         <<L"\r\nTOPOLOGY EVENT TRACE (bounded 128, omitted "<<topologyOmitted<<L")\r\n";
        for(const auto& t:topologyTrace)o<<L"  "<<t<<L"\r\n";
        o<<L"\r\nHID DESCRIPTOR AND RAW REPORT DIAGNOSTICS (max 64 changed samples/collection/epoch, 128 bytes each)\r\n";
        for(size_t i=0;i<hid.size();++i){
            const auto& d=hid[i];
            o<<L"HID #"<<i+1<<L" | "<<d.path<<L"\r\n"<<d.descriptor
             <<L"  Last button HidP status=0x"<<std::hex<<static_cast<ULONG>(d.buttonStatus)<<std::dec
             <<L" raw reports="<<d.rawReports<<L" last report bytes="<<d.lastRawLength<<L" truncated reports="<<d.rawTruncated<<L" stored samples="<<d.rawSamples.size()<<L" omitted="<<d.rawOmitted<<L"\r\n";
            for(const auto& sample:d.rawSamples){
                o<<L"  RAW "<<sample.first<<L"ms ";
                for(auto b:sample.second)o<<std::hex<<std::setw(2)<<std::setfill(L'0')<<unsigned(b)<<L" ";
                o<<std::dec<<L"\r\n";
            }
        }
        return o.str();
    }
    void DrawLive(){
        if(!live)return;
        std::wostringstream o;
        o<<L"LIVE INPUT (XInput and HID independently; no assumed mapping)\r\n";
        auto bar=[&](double v){
            const int pos=(std::max)(0,(std::min)(10,int((v+1)*5+0.5)));
            std::wstring b=L"...........";b[pos]=L'|';return b;
        };
        for(unsigned i=0;i<slots.size();++i)if(slots[i].Connected()){
            o<<L"X"<<i<<L" ";
            for(unsigned k=0;k<6;++k)o<<analog::Name(k)<<L":"<<bar(slots[i].axes[k].value)<<L" ";
            o<<L" buttons 0x"<<std::hex<<slots[i].mask<<std::dec<<L"\r\n";
        }
        for(size_t j=0;j<hid.size()&&j<4;++j){
            o<<L"HID "<<j+1<<L" ";
            unsigned count=0;for(const auto& f:hid[j].values){
                if(count++>=6)break;
                o<<L"0x"<<std::hex<<f.usage<<std::dec<<L":"<<(f.axis.valid?bar(f.axis.value):L"unavailable")<<L" ";
            }o<<L"\r\n";
        }
        auto t=o.str();if(t!=liveText){liveText=std::move(t);SetWindowTextW(live,liveText.c_str());}
    }
    void Render(){
        const auto now=GetTickCount64();
        std::wstring title=outcome;
        if(capturing)title+=L"  ["+std::to_wstring((deadline>now?deadline-now:0)/1000)+L"s]";
        SetWindowTextW(status,title.c_str());
        DrawLive();
        const auto text=Snapshot();
        if(capturing||GetFocus()!=report)SetWindowTextW(report,text.c_str());
    }
    static LRESULT CALLBACK Proc(HWND h,UINT m,WPARAM w,LPARAM l){
        if(m==WM_NCCREATE){auto cs=reinterpret_cast<CREATESTRUCTW*>(l);
            SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(cs->lpCreateParams));}
        auto* a=reinterpret_cast<App*>(GetWindowLongPtrW(h,GWLP_USERDATA));
        if(!a)return DefWindowProcW(h,m,w,l);
        switch(m){
        case WM_CREATE:{
            a->h=h;
            a->automatic=a->Add(L"BUTTON",L"Auto capture",BS_AUTOCHECKBOX|WS_TABSTOP,Auto);
            SendMessageW(a->automatic,BM_SETCHECK,BST_CHECKED,0);
            a->start=a->Add(L"BUTTON",L"Start all slots (15s)",BS_PUSHBUTTON|WS_TABSTOP,Start);
            a->finish=a->Add(L"BUTTON",L"Finish",BS_PUSHBUTTON|WS_TABSTOP,Finish);
            auto refresh=a->Add(L"BUTTON",L"Refresh inventory",BS_PUSHBUTTON|WS_TABSTOP,Refresh);
            a->status=a->Add(L"STATIC",L"",SS_LEFT,105);
            a->logStatus=a->Add(L"STATIC",L"",SS_LEFT,108);
            auto save=a->Add(L"BUTTON",L"Save snapshot",BS_PUSHBUTTON|WS_TABSTOP,Save);
            a->live=a->Add(L"EDIT",L"",ES_MULTILINE|ES_READONLY|WS_BORDER|WS_VSCROLL,109);
            a->report=a->Add(L"EDIT",L"",WS_BORDER|WS_VSCROLL|WS_HSCROLL|ES_AUTOHSCROLL|ES_MULTILINE|ES_READONLY|WS_TABSTOP,106);
            if(!a->automatic||!a->start||!a->finish||!refresh||!a->status||!a->report||!a->live||!a->logStatus||!save)return -1;
            SendMessageW(a->report,EM_SETLIMITTEXT,1000000,0);
            RAWINPUTDEVICE devices[]={{1,4,RIDEV_DEVNOTIFY,h},{1,5,RIDEV_DEVNOTIFY,h},{1,8,RIDEV_DEVNOTIFY,h}};
            a->available=RegisterRawInputDevices(devices,3,sizeof(RAWINPUTDEVICE))!=FALSE;
            a->log.Open(research_log::ModuleDirectory(),a->smoke);
            a->Layout();a->Rescan();a->smokeEnd=GetTickCount64()+3500;
            return SetTimer(h,Timer,20,nullptr)?0:-1;
        }
        case WM_SIZE:if(a->report)a->Layout();return 0;
        case WM_INPUT_DEVICE_CHANGE:if(a->report&&!a->closing){
            std::wostringstream o;o<<L"HID "<<(w==GIDC_ARRIVAL?L"arrival":w==GIDC_REMOVAL?L"removal":L"change")
                <<L" handle=0x"<<std::hex<<static_cast<UINT_PTR>(l);
            a->Schedule(o.str().c_str());}return 0;
        case WM_INPUT:a->Raw(reinterpret_cast<HRAWINPUT>(l));return DefWindowProcW(h,m,w,l);
        case WM_COMMAND:
            if(HIWORD(w)==BN_CLICKED){
                if(LOWORD(w)==Refresh)a->Schedule(L"Manual refresh; capture discarded.");
                if(LOWORD(w)==Start)a->Begin();
                if(LOWORD(w)==Finish)a->End();
                if(LOWORD(w)==Save){a->Record(L"MANUAL SNAPSHOT");}
            }return 0;
        case WM_TIMER:
            if(w==Timer){
                a->Poll(true);const auto now=GetTickCount64();
                if(a->gate.Due(now))a->Rescan();
                a->AuditInventory(now);
                a->SampleAnalog(now);
                if(a->capturing&&now>=a->deadline)a->End();
                if(now>=a->nextDisplay){a->nextDisplay=now+250;a->Render();}
                if(a->smoke&&now>=a->smokeEnd){a->Record(L"SMOKE TEST");a->failed=!a->inventoryOk||!a->available||!a->log.Ready()||a->gate.pending;DestroyWindow(h);}
            }return 0;
        case WM_DESTROY:a->closing=true;KillTimer(h,Timer);if(a->capturing)a->End(true);a->Record(L"SESSION CLOSED");if(a->smoke&&!a->log.Ready())a->failed=true;a->log.Close();PostQuitMessage(a->failed?1:0);return 0;
        }
        return DefWindowProcW(h,m,w,l);
    }
};
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR cmd,int show){
    if(!wcscmp(cmd,L"--autotest-gui")||!wcscmp(cmd,L"--autotest-gui-smoke"))return dashboard::Run(instance,show,!wcscmp(cmd,L"--autotest-gui-smoke"));
    if(!wcscmp(cmd,L"--autotest"))return offline::AutoTest();
    if(!wcscmp(cmd,L"--demo")||!wcscmp(cmd,L"--simulate")||!wcscmp(cmd,L"--offline-smoke"))
        return offline::Run(instance,show,!wcscmp(cmd,L"--offline-smoke"));
    App app;app.smoke=!wcscmp(cmd,L"--smoke");
    app.directInputEnabled=wcscmp(cmd,L"--no-directinput")!=0;
    WNDCLASSW cls{};cls.hInstance=instance;cls.lpfnWndProc=App::Proc;cls.lpszClassName=L"HidCorrelationResearch";
    cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);cls.hbrBackground=GetSysColorBrush(COLOR_BTNFACE);
    if(!RegisterClassW(&cls))return 1;
    auto h=CreateWindowW(cls.lpszClassName,L"XInput - HID Correlation Tester | Research 0.4.5",
        WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,1050,720,nullptr,nullptr,instance,&app);
    if(!h)return 1;
    ShowWindow(h,app.smoke?SW_SHOWNOACTIVATE:show);UpdateWindow(h);
    MSG msg{};int result;while((result=GetMessageW(&msg,nullptr,0,0))>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
    return result<0?1:static_cast<int>(msg.wParam);
}
