#pragma once
#include "win.hpp"
#include <condition_variable>
namespace it {
// Manifest providers only. Classic kernel logger event IDs have different meanings.
constexpr GUID sources[]={
    {0x22fb2cd6,0x0e7b,0x422b,{0xa0,0xc7,0x2f,0xad,0x1f,0xd0,0xe7,0x16}},
    {0xedd08927,0x9cc4,0x4e65,{0xb9,0x70,0xc2,0x56,0x0f,0xb5,0xc2,0x89}},
    {0x70eb4f03,0xc1de,0x4f73,{0xa0,0x51,0x33,0xd1,0x3d,0x54,0x13,0xbd}},
    {0x7dd42a49,0x5329,0x4832,{0x8d,0xfd,0x43,0xd9,0x79,0x15,0x3a,0x88}}};
#ifdef IT_COMPARE_REGISTRY
// Disposable lab only. Compare the classic Registry/SetValue failure path
// independently. Never reinterpret a successful write as a failed one.
constexpr GUID classicRegistry{0xae53722e,0xc863,0x11d2,{0x86,0x59,0x00,0xc0,0x4f,0xa3,0x21,0xa1}};
#endif
constexpr U keywords[]={0x10,0x1ef0,0x7301,0x30};
constexpr wchar_t traceName[]=L"InstallTracker.LocalCapture";
struct Fields {
    EVENT_RECORD *r;
    ULONG get(const wchar_t*name,void*out,ULONG cap)const{
        PROPERTY_DATA_DESCRIPTOR d{};d.PropertyName=(ULONGLONG)name;d.ArrayIndex=ULONG_MAX;
        ULONG n=0;
        if(TdhGetPropertySize(r,0,nullptr,1,&d,&n)||n>cap||!n)return 0;
        if(TdhGetProperty(r,0,nullptr,1,&d,n,(BYTE*)out))return 0;
        return n;
    }
    U value(const wchar_t*name,U missing=0)const{U v=0;return get(name,&v,8)?v:missing;}
    W str(const wchar_t*name)const{
        PROPERTY_DATA_DESCRIPTOR d{};d.PropertyName=(ULONGLONG)name;d.ArrayIndex=ULONG_MAX;
        ULONG n=0;
        if(TdhGetPropertySize(r,0,nullptr,1,&d,&n)||!n||n%2||n>ULONG(r->UserDataLength)+2)return {};
        W s(n/2,0);
        if(TdhGetProperty(r,0,nullptr,1,&d,n,(BYTE*)s.data()))return {};
        if(s.back()==0)s.pop_back();return s;
    }
};
struct Trace {
    struct Props { EVENT_TRACE_PROPERTIES p{};wchar_t name[256]{};} props;
    TRACEHANDLE id=0,reader=INVALID_PROCESSTRACE_HANDLE;
    EVENT_TRACE_LOGFILEW log{};
    std::mutex lock;
    std::vector<Event> queue;
    std::condition_variable ready;
    QueueMeter intake{65536,12ull<<20};
    // These fixed-length File schemas are checked against TDH on the first
    // record per session. Unknown layouts and 32-bit headers keep using TDH.
    std::array<int,4> knownLayout{};
    bool fixedFile(Fields f,int n,Event&e){
        auto r=f.r;
        if(!(r->EventHeader.Flags&EVENT_HEADER_FLAG_64_BIT_HEADER)||r->UserData==nullptr)return false;
        auto v=r->EventHeader.EventDescriptor.Version;
        bool write=n==16;
        if((!write&&n!=14)||v>1)return false;
        if(r->UserDataLength!=(write?48:(v?28:32)))return false;
        int &known=knownLayout[(write?2:0)+v];
        auto bytes=static_cast<const BYTE*>(r->UserData);
        size_t pos=write?8:0;
        U irp=0,obj=0;D amount=0;
        memcpy(&irp,bytes+pos,8);
        memcpy(&obj,bytes+pos+(v?8:16),8);
        if(write){
            memcpy(&amount,bytes+(v?36:40),4);
            memcpy(&e.fileKey,bytes+(v?24:32),8);
        }
        if(!known){
            bool matches=irp&&obj&&irp==f.value(L"Irp")&&obj==f.value(L"FileObject")&&
                (!write||(amount==f.value(L"IOSize",~U(0))&&e.fileKey==f.value(L"FileKey",~U(0))));
            if(!matches)return false;
            known=1;
        }
        e.k=write?Write:Close;e.irp=irp;e.object=obj;e.size=amount;
        return true;
    }
    std::atomic<U> dropped{0},bad{0},excluded{0};
    std::atomic<bool> finished{false};
    std::thread worker;
    DWORD ui=0,self=GetCurrentProcessId();
    ULONG netError=0;
    bool stopped=false,verified=false;
    DWORD processResult=0;
    explicit Trace(DWORD peerPid):ui(peerPid){}
    static void WINAPI callback(EVENT_RECORD*r)noexcept{
        auto p=static_cast<Trace*>(r->UserContext);
        try{p->capture(r);}catch(...){++p->bad;}
    }
    void capture(EVENT_RECORD*r){
        auto &h=r->EventHeader;auto &g=h.ProviderId;int n=h.EventDescriptor.Id;
        Fields f{r};Event e{};e.at=h.TimeStamp.QuadPart;e.pid=h.ProcessId;
        if(g==sources[0]){
            if(n!=1&&n!=2)return;
            e.k=n==1?Start:Exit;e.pid=D(f.value(L"ProcessID"));e.born=f.value(L"CreateTime");
            if(n==1){e.parent=D(f.value(L"ParentProcessID"));e.name=f.str(L"ImageName");}
            else e.status=D(f.value(L"ExitCode",unknown));
            if(!e.pid||!e.born){++bad;return;}
        }else if(g==sources[1]){
            if(n!=10&&n!=11&&n!=12&&n!=14&&n!=16&&n!=18&&n!=19&&n!=24&&n!=26&&n!=27&&n!=28&&n!=29&&n!=30)return;
            if(n!=24 && (e.pid==ui||e.pid==self)){++excluded;return;}
            if(n==10||n==11||n==28){
                e.k=n==10?FileLabel:ForgetLabel;
                e.fileKey=f.value(L"FileKey");
                if(!e.fileKey)return;
                if(n==10)e.name=f.str(L"FileName");
            }else if(n==24 && h.EventDescriptor.Version==0 && !(h.Flags&EVENT_HEADER_FLAG_32_BIT_HEADER) && r->UserDataLength==20){
                auto b=(BYTE*)r->UserData;
                e.k=End;memcpy(&e.irp,b,8);memcpy(&e.size,b+8,8);memcpy(&e.status,b+16,4);
            }else if(!fixedFile(f,n,e)){
                e.irp=f.value(L"Irp");
                if(n!=24)e.object=f.value(L"FileObject");
                if(n==16||n==18||n==19||n==26||n==27||n==29)e.fileKey=f.value(L"FileKey");
                switch(n){
                    case 12:case 30:e.k=n==12?Open:NewFile;e.name=f.str(L"FileName");break;
                    case 14:e.k=Close;break;
                    case 16:e.k=Write;e.size=f.value(L"IOSize");break;
                    case 18:case 26:e.k=Remove;if(n==26)e.name=f.str(L"FilePath");break;
                    case 19:case 27:case 29:e.k=Rename;if(n==27)e.name=f.str(L"FilePath");break;
                    case 24:e.k=End;e.status=D(f.value(L"Status",unknown));e.size=f.value(L"ExtraInformation");break;
                }
            }
         }
#ifdef IT_COMPARE_REGISTRY
        else if(g==classicRegistry){
            if(h.EventDescriptor.Opcode!=14)return;
            e.status=D(f.value(L"Status",unknown));
            if(e.status!=0xc0000022u&&e.status!=5)return;
            e.k=SetValue;e.detail=f.str(L"KeyName");
        }
#endif
        else if(g==sources[2]){
            if(e.pid==ui||e.pid==self){++excluded;return;}
            if(n!=1&&n!=2&&n!=3&&n!=5&&n!=6&&n!=13)return;
            e.k=n==1?AddKey:n==2?RegOpen:n==3?DelKey:n==5?SetValue:n==6?DelValue:RegClose;
            e.status=D(f.value(L"Status",unknown));e.object=f.value(L"KeyObject");
            if(n==1||n==2){
                e.name=f.str(L"BaseName");e.detail=f.str(L"RelativeName");
                e.irp=f.value(L"BaseObject");e.size=f.value(L"Disposition");
            }else if(n!=13)e.name=f.str(L"KeyName");
            if(n==5||n==6){
                e.detail=f.str(L"ValueName");
                if(e.detail.empty()){
                    PROPERTY_DATA_DESCRIPTOR d{};d.PropertyName=(ULONGLONG)L"ValueName";d.ArrayIndex=ULONG_MAX;
                    ULONG count=0;
                    if(TdhGetPropertySize(r,0,nullptr,1,&d,&count)!=ERROR_SUCCESS){e.detail=L"(chưa giải mã tên giá trị)";++bad;}
                }
            }
            // No CapturedData, PreviousData, command lines, or payloads.
        }else if(g==sources[3]){
            if(n!=10&&n!=11&&n!=12&&n!=26&&n!=27&&n!=28&&n!=42&&n!=43&&n!=58&&n!=59)return;
            bool ipv6=n==26||n==27||n==28||n==58||n==59;
            e.pid=D(f.value(L"PID"));e.k=n==12||n==28?Connect:n==11||n==27||n==43||n==59?Receive:Send;
            BYTE addr[16]{};wchar_t buf[64]{};
            auto len=f.get(e.k==Receive?L"saddr":L"daddr",addr,16);
            if(!e.pid||len!=(ipv6?16u:4u)||!InetNtopW(ipv6?AF_INET6:AF_INET,addr,buf,64)){++bad;return;}
            e.name=buf;e.detail=(n>=42?L"UDP/":L"TCP/")+num(ntohs(USHORT(f.value(e.k==Receive?L"sport":L"dport"))));
            if(e.k!=Connect)e.size=f.value(L"size");
        }else return;
        if(e.k!=End&&(e.pid==ui||e.pid==self)){++excluded;return;}
        bool wake=false;
        {
            std::lock_guard guard(lock);
            if(!intake.reserve(eventCost(e),e.at)){++dropped;return;}
            queue.emplace_back(std::move(e));wake=queue.size()==512;
        }
        if(wake)ready.notify_one();
    }
    void swapBatch(std::vector<Event>&batch){
        batch.clear();
        std::lock_guard guard(lock);batch.swap(queue);intake.clear();
    }
    std::vector<Event> take(){
        std::vector<Event> batch;swapBatch(batch);return batch;
    }
    void pause(){
        std::unique_lock guard(lock);
        ready.wait_for(guard,12ms,[this]{return queue.size()>=512||finished.load();});
    }
    static void prepare(Props&v){
        v.p.Wnode.BufferSize=sizeof(v);v.p.LoggerNameOffset=offsetof(Props,name);
    }
    void start(){
        prepare(props);auto &p=props.p;
        p.Wnode.Flags=WNODE_FLAG_TRACED_GUID;p.Wnode.ClientContext=1;
        p.BufferSize=64;p.MinimumBuffers=32;p.MaximumBuffers=128;
        p.LogFileMode=EVENT_TRACE_REAL_TIME_MODE;p.FlushTimer=1;
        #ifdef IT_COMPARE_REGISTRY
        if(FAILED(CoCreateGuid(&p.Wnode.Guid)))throw std::runtime_error("trace id");
        p.LogFileMode|=EVENT_TRACE_SYSTEM_LOGGER_MODE;
        p.EnableFlags=EVENT_TRACE_FLAG_REGISTRY;
#endif
        TRACEHANDLE own=0;
        auto rc=StartTraceW(&own,traceName,&p);
        if(rc)throw std::runtime_error("StartTrace "+std::to_string(rc));
        id=own;
        log.LoggerName=const_cast<LPWSTR>(traceName);
        log.ProcessTraceMode=PROCESS_TRACE_MODE_REAL_TIME|PROCESS_TRACE_MODE_EVENT_RECORD|PROCESS_TRACE_MODE_RAW_TIMESTAMP;
        log.Context=this;log.EventRecordCallback=callback;
        reader=OpenTraceW(&log);
        if(reader==INVALID_PROCESSTRACE_HANDLE)throw std::runtime_error("OpenTrace");
        worker=std::thread([this]{auto h=reader;processResult=ProcessTrace(&h,1,nullptr,nullptr);finished=true;});
        for(int i=0;i<4;i++){
            auto code=EnableTraceEx2(id,&sources[i],EVENT_CONTROL_CODE_ENABLE_PROVIDER,TRACE_LEVEL_VERBOSE,keywords[i],0,2500,nullptr);
            if(i==3)netError=code;
            else if(code)throw std::runtime_error("Enable "+std::to_string(i)+"/"+std::to_string(code));
        }
    }
    void flush(){Props v{};prepare(v);if(id)ControlTraceW(id,nullptr,&v.p,EVENT_TRACE_CONTROL_FLUSH);}
    bool stop()noexcept{
        if(stopped)return verified;
        stopped=true;
        if(id){
            prepare(props);auto rc=ControlTraceW(id,nullptr,&props.p,EVENT_TRACE_CONTROL_STOP);
            Props v{};prepare(v);
            auto query=ControlTraceW(0,traceName,&v.p,EVENT_TRACE_CONTROL_QUERY);
            verified=!rc&&query==ERROR_WMI_INSTANCE_NOT_FOUND;id=0;
        }
        auto until=Clock::now()+10s;
        while(worker.joinable()&&!finished&&Clock::now()<until)Sleep(10);
        if(reader!=INVALID_PROCESSTRACE_HANDLE)CloseTrace(reader);
        if(worker.joinable()){
            if(!finished && WaitForSingleObject(worker.native_handle(),1500)!=WAIT_OBJECT_0)ExitProcess(75);
            worker.join();
        }
        return verified;
    }
    ~Trace(){stop();}
};
}
