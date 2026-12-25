#pragma once
#include "trace.hpp"
namespace it {
inline W widen(const std::string&s){return W(s.begin(),s.end());}
inline int collect(DWORD ui,const W &key){
    if(!validKey(key)||!peer(ui))return 10;
    Handle pipe(CreateFileW(pipeName(key).c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_EXISTING,
                            SECURITY_SQOS_PRESENT|SECURITY_IDENTIFICATION,nullptr));
    DWORD id=0,mode=PIPE_READMODE_MESSAGE|PIPE_NOWAIT;
    if(!pipe||!GetNamedPipeServerProcessId(pipe.h,&id)||id!=ui||!SetNamedPipeHandleState(pipe.h,&mode,nullptr,nullptr))return 11;
    auto born=Clock::now();
    Trace trace(ui);
    try{
        trace.start();
        if(!sendMsg(pipe.h,{L"test"}))return 12;
        int mask=0;D probeId=0;
        auto until=born+28s;
        Message m;
        while(Clock::now()<until&&mask!=7){
            int k=readMsg(pipe.h,m);
            if(k<0)return 13;
            if(k){
                if(m.size()!=2||m[0]!=L"probe"||probeId)return 14;
                probeId=std::stoul(m[1]);trace.flush();
            }
            if(probeId){
                for(auto &e:trace.take()){
                    if(e.pid!=probeId)continue;
                    if(e.k==Start&&e.parent==ui)mask|=1;
                    if((e.k==Open||e.k==NewFile)&&e.name.find(key)!=W::npos)mask|=2;
                    if(e.k==SetValue&&e.status==0&&e.detail.find(key)!=W::npos)mask|=4;
                }
            }
            if(trace.finished)break;
            Sleep(20);
        }
        if(mask!=7)throw std::runtime_error("probe mask="+std::to_string(mask)+" decode="+std::to_string(trace.bad.load()));
        if(!sendMsg(pipe.h,{L"ready",num(trace.netError)}))return 15;
        auto next=[&](int seconds){
            auto deadline=Clock::now()+std::chrono::seconds(seconds);
            while(Clock::now()<deadline){
                auto k=readMsg(pipe.h,m);
                if(k<0||trace.finished)return false;
                if(k)return true;
                Sleep(8);
            }
            return false;
        };
        if(!next(90)||m!=Message{L"arm"})return 16;
        trace.take();U armed=ticks();
        if(!sendMsg(pipe.h,{L"armed"}))return 17;
        if(!next(120)||m.size()!=3||m[0]!=L"root")return 18;
        D root=std::stoul(m[1]);U created=std::stoull(m[2]);
        if(!created||!root||root==ui||root==probeId||root==GetCurrentProcessId())return 19;
        bool broken=false;auto drainBy=born+125min;
        Router router(root,created,[&](Row r){
            if(broken||Clock::now()>=drainBy){broken=true;return;}
            auto fields=r.fields();fields.insert(fields.begin(),L"row");
            if(!sendMsg(pipe.h,fields))broken=true;
        });
        std::vector<Event> pending;U held=0;
        auto consume=[&](bool all){
            for(auto &e:trace.take()){
                if(e.at<armed)continue;
                U cost=sizeof(e)+(e.name.capacity()+e.detail.capacity())*2;
                if(held+cost>16*1024*1024||pending.size()>=65536){++router.dropped;continue;}
                held+=cost;pending.emplace_back(std::move(e));
            }
            std::stable_sort(pending.begin(),pending.end(),[](const Event&a,const Event&b){return a.at<b.at;});
            U threshold=all?~U(0):ticks()-freq()/3;
            size_t i=0;
            for(;i<pending.size()&&pending[i].at<=threshold&&!broken;++i){
                auto &e=pending[i];held-=sizeof(e)+(e.name.capacity()+e.detail.capacity())*2;
                router.accept(std::move(e));
            }
            pending.erase(pending.begin(),pending.begin()+i);
        };
        bool requested=false;
        auto nextHealth=Clock::now()+1s;
        while(!broken&&!trace.finished&&Clock::now()<born+123min){
            int k=readMsg(pipe.h,m);if(k<0)return 20;
            if(k){requested=m==Message{L"stop"};break;}
            consume(false);
            if(Clock::now()>=nextHealth){
                Trace::Props counters{};Trace::prepare(counters);
                auto rc=ControlTraceW(trace.id,nullptr,&counters.p,EVENT_TRACE_CONTROL_QUERY);
                U dropped=trace.dropped.load()+router.dropped;
                if(!rc&&(counters.p.EventsLost||counters.p.RealTimeBuffersLost||dropped)){
                    if(!sendMsg(pipe.h,{L"loss",num(counters.p.EventsLost),num(counters.p.RealTimeBuffersLost),num(dropped)}))broken=true;
                }
                nextHealth=Clock::now()+1s;
            }
            Sleep(60);
        }
        drainBy=Clock::now()+14500ms;
        trace.stop();consume(true);router.drain();
        if(broken)return 21;
        auto &p=trace.props.p;
        sendMsg(pipe.h,{L"done",num(p.EventsLost),num(p.RealTimeBuffersLost),num(trace.dropped+router.dropped),
            num(trace.bad),num(router.unmatched),num(router.cut),num(trace.excluded),num(router.found),num(trace.verified),
            num(trace.processResult),num(requested)});
        auto ackUntil=Clock::now()+1500ms;
        while(Clock::now()<ackUntil&&readMsg(pipe.h,m)==0)Sleep(10);
        return 0;
    }catch(const std::exception&e){
        trace.stop();sendMsg(pipe.h,{L"error",widen(e.what())});Sleep(200);return 22;
    }
}
inline int special(int argc,wchar_t**argv){
    if(argc==3&&W(argv[1])==L"--probe"&&validKey(argv[2]))return probe(argv[2]);
    if(argc==4&&W(argv[1])==L"--collect")return collect(std::stoul(argv[2]),argv[3]);
    return -1;
}
struct Session {
    Handle pipe,helper,target;
    Message stats;
    W lossWarning;
    W key=guid();
    U epoch=0;
    bool network=false,active=false,closing=false,armed=false;
    std::function<void(Row)> append;
    explicit Session(std::function<void(Row)> fn):append(std::move(fn)){}
    Message wait(Clock::time_point limit){
        Message m;
        while(Clock::now()<limit){
            int k=readMsg(pipe.h,m);
            if(k<0)throw std::runtime_error("pipe closed");
            if(k){
                if(m[0]==L"error"){std::string error;for(auto c:m.at(1))error+=char(c<=127?c:63);throw std::runtime_error(error);}
                return m;
            }
            Sleep(10);
        }
        throw std::runtime_error("timeout");
    }
    void prepare(){
        pipe=server(key);if(!pipe)throw std::runtime_error("pipe "+std::to_string(GetLastError()));
        helper=startExe(exe(),L"--collect "+num(GetCurrentProcessId())+L" "+key,true,SW_HIDE);
        if(!helper)throw std::runtime_error("collector");
        auto deadline=Clock::now()+30s;
        bool connected=false;
        while(Clock::now()<deadline){
            if(ConnectNamedPipe(pipe.h,nullptr)||GetLastError()==ERROR_PIPE_CONNECTED){connected=true;break;}
            if(WaitForSingleObject(helper.h,10)==WAIT_OBJECT_0)break;
        }
        DWORD id=0;
        if(!connected||!GetNamedPipeClientProcessId(pipe.h,&id)||id!=GetProcessId(helper.h))throw std::runtime_error("peer");
        if(wait(deadline)!=Message{L"test"})throw std::runtime_error("test");
        auto test=startExe(exe(),L"--probe "+key,false,SW_HIDE);
        if(!test || !sendMsg(pipe.h,{L"probe",num(GetProcessId(test.h))}))throw std::runtime_error("probe");
        auto m=wait(deadline);
        if(m.size()!=2||m[0]!=L"ready")throw std::runtime_error("ready");
        network=m[1]==L"0";
    }
    void arm(){
        if(armed||active||closing||!sendMsg(pipe.h,{L"arm"})||wait(Clock::now()+4s)!=Message{L"armed"})throw std::runtime_error("arm");
        armed=true;
    }
    void launch(const W&path,const W&args=L"",std::function<bool()> validate={}){
        if(!armed)arm();
        if(active||closing)throw std::runtime_error("already launched");
        armed=false;
        if(validate&&!validate())throw std::runtime_error("changed or cancelled");
        epoch=ticks();
        target=startExe(path,args);
        if(!target||!birthOf(target.h))throw std::runtime_error("no process handle");
        if(!sendMsg(pipe.h,{L"root",num(GetProcessId(target.h)),num(birthOf(target.h))}))throw std::runtime_error("root");
        active=true;
    }
    void pump(){
        if(!active)return;
        Message m;
        for(int i=0;i<1024;i++){
            int k=readMsg(pipe.h,m);
            if(k==0)return;
            if(k<0)throw std::runtime_error("collector disconnected");
            if(m[0]==L"loss"&&m.size()==4){
                lossWarning=L"Ghi một phần  ·  Mất "+m[1]+L" sự kiện, "+m[2]+L" bộ đệm, "+m[3]+L" mục trong hàng đợi.";
                continue;
            }
            if(m[0]==L"done"&&m.size()==12){
                stats=m;active=false;sendMsg(pipe.h,{L"ack"});return;
            }
            if(m[0]!=L"row"||m.size()!=17)throw std::runtime_error("invalid report");
            m.erase(m.begin());Row r=Row::decode(m);
            if(r.group==file||r.group==proc||r.group==L"Gói MSI"){
                r.original=r.name;r.name=nativePath(r.name);
                if(r.group==file)r.other=nativePath(r.other);
            }
            r.at=r.at>=epoch?(r.at-epoch)*1000000/freq():0;
            append(std::move(r));
        }
    }
    void stop(){
        if(closing||!active)return;
        closing=true;auto deadline=Clock::now()+15s;
        if(!sendMsg(pipe.h,{L"stop"}))throw std::runtime_error("stop");
        while(active&&Clock::now()<deadline){pump();if(active)Sleep(5);}
        if(active)throw std::runtime_error("drain timeout");
        WaitForSingleObject(helper.h,1000);
    }
    ~Session(){
        pipe.reset();if(helper)WaitForSingleObject(helper.h,1500);
    }
};
}
