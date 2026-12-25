#pragma once
#include "trace.hpp"
#include "tasks.hpp"
#include <deque>
namespace it {
inline W widen(const std::string&s){return W(s.begin(),s.end());}
// Only the writer thread calls WriteFile during capture. Its queue contains
// bounded, already encoded batches, never ETW records or unrestricted input.
struct CapturePipe {
    HANDLE pipe;
    std::mutex lock;
    std::condition_variable ready;
    std::deque<Message> jobs;
    QueueMeter meter{1024,4ull<<20};
    std::atomic<bool> failed{false};
    bool closing=false;
    Clock::time_point deadline=Clock::time_point::max();
    U dropped=0,batches=0,encoded=0;
    Message packet{L"batch"};
    U chars=6,operations=0;
    Row last;
    bool haveLast=false;
    std::thread worker;
    explicit CapturePipe(HANDLE h):pipe(h),worker([this]{
        try{writeLoop();}catch(...){failed=true;}
    }){}
    static U cost(const Message&m){
        U n=sizeof(m)+m.capacity()*sizeof(W);
        for(auto&s:m)n+=s.capacity()*sizeof(wchar_t);
        return n;
    }
    void writeLoop(){
        for(;;){
            Message m;
            {
                std::unique_lock guard(lock);
                ready.wait(guard,[&]{return closing||!jobs.empty();});
                if(jobs.empty())return;
                if(Clock::now()>=deadline){failed=true;return;}
                meter.release(cost(jobs.front()));
                m=std::move(jobs.front());jobs.pop_front();
            }
            if(!sendMsg(pipe,m)){failed=true;return;}
        }
    }
    void enqueue(Message m,U count){
        if(failed)return;
        {
            std::lock_guard guard(lock);
            if(!meter.reserve(cost(m),ticks())){dropped+=count;return;}
            jobs.push_back(std::move(m));++batches;
        }
        ready.notify_one();
    }
    void sendBatch(){
        if(packet.size()==1)return;
        enqueue(std::move(packet),operations);
        packet={L"batch"};chars=6;operations=0;
    }
    void encode(){
        if(!haveLast)return;
        W body=pack(last.fields());
        if(packet.size()>=24||chars+1+body.size()>16000)sendBatch();
        if(body.size()+7>60000){dropped+=last.count;}
        else{
            chars+=1+body.size();operations+=last.count;packet.emplace_back(std::move(body));++encoded;
        }
        haveLast=false;
    }
    void append(Row row){
        // Preserve the actor, result, byte sum and operation count. Never
        // merge across rename, close/reopen with visible creation, or exit.
        if(haveLast&&row.group==file&&row.action==L"Ghi"&&row.group==last.group&&
           row.action==last.action&&row.actor==last.actor&&row.name==last.name&&
           row.other==last.other&&row.result==last.result&&row.confidence==last.confidence&&row.reason==last.reason){
            last.bytes+=row.bytes;last.count+=row.count;return;
        }
        encode();last=std::move(row);haveLast=true;
    }
    void flush(){encode();sendBatch();}
    void finish(Clock::time_point end){
        flush();
        {std::lock_guard guard(lock);deadline=end;closing=true;}
        ready.notify_one();worker.join();
    }
    ~CapturePipe(){
        if(worker.joinable()){
            {std::lock_guard guard(lock);jobs.clear();closing=true;}
            ready.notify_one();worker.join();
        }
    }
};
inline int collect(DWORD ui,const W &key){
    if(!validKey(key)||!peer(ui))return 10;
    Handle pipe(CreateFileW(pipeName(key).c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_EXISTING,
                            SECURITY_SQOS_PRESENT|SECURITY_IDENTIFICATION,nullptr));
    DWORD id=0,mode=PIPE_READMODE_MESSAGE|PIPE_NOWAIT;
    if(!pipe||!GetNamedPipeServerProcessId(pipe.h,&id)||id!=ui||!SetNamedPipeHandleState(pipe.h,&mode,nullptr,nullptr))return 11;
    auto born=Clock::now();
    Trace trace(ui);
    try{
        Message hello;auto helloDeadline=born+4s;
        while(Clock::now()<helloDeadline){
            auto read=readMsg(pipe.h,hello);if(read<0)return 13;if(read>0)break;
            Sleep(5);
        }
        bool withTasks=hello==Message{L"tasks"};
        if(!withTasks&&hello!=Message{L"start"})return 13;
        TaskInventory tasksBefore;
        if(withTasks)tasksBefore=taskSnapshot(2500ms);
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
        CapturePipe sender(pipe.h);
        Router router(root,created,[&](Row r){sender.append(std::move(r));});
        OrderedEvents pending;
        std::vector<Event> batch;
        auto consume=[&](bool all){
            trace.swapBatch(batch);
            auto tick=ticks(),window=freq()/3;
            auto watermark=all?~U(0):(tick>window?tick-window:0);
            pending.consume(batch,armed,watermark,[&](Event e){router.accept(std::move(e));});
            sender.flush();
        };
        auto totalDropped=[&]{return trace.dropped.load()+pending.meter.drops+router.dropped+sender.dropped;};
        bool requested=false;
        auto nextHealth=Clock::now()+1s;
        while(!sender.failed&&!trace.finished&&Clock::now()<born+123min){
            int k=readMsg(pipe.h,m);if(k<0)return 20;
            if(k){requested=m==Message{L"stop"};break;}
            consume(false);
            if(Clock::now()>=nextHealth){
                Trace::Props counters{};Trace::prepare(counters);
                auto rc=ControlTraceW(trace.id,nullptr,&counters.p,EVENT_TRACE_CONTROL_QUERY);
                U dropped=totalDropped();
                if(!rc&&(counters.p.EventsLost||counters.p.RealTimeBuffersLost||dropped))
                    sender.enqueue({L"loss",num(counters.p.EventsLost),num(counters.p.RealTimeBuffersLost),num(dropped)},0);
                nextHealth=Clock::now()+1s;
            }
            trace.pause();
        }
        auto drainBy=Clock::now()+14500ms;
        trace.stop();consume(true);router.drain();sender.flush();
        if(withTasks&&!sender.failed){
            W info=L"Ghi "+num(router.missingWrites)+L", đổi tên "+num(router.missingRename)+L", xóa "+num(router.missingRemove)+
                L", thao tác khác không có tên "+num(router.unnamed)+L". Khớp bổ sung theo mã tệp "+num(router.recoveredByKey)+
                L". Mục ghép bổ sung không được tính vào dung lượng đã xác nhận.";
            sender.append({L"Phiên",L"Đường dẫn",L"Phân loại lượt thiếu tên",L"",num(router.noFile)+L" lượt",direct,info});
            auto available=std::chrono::duration_cast<std::chrono::milliseconds>(drainBy-Clock::now())-500ms;
            if(available>=100ms){
                auto changes=taskChanges(tasksBefore,taskSnapshot(std::min(2500ms,available)));
                for(auto &row:changes)sender.append(std::move(row));
            }else sender.append({L"Cấu hình",L"Thiếu dữ liệu",L"Tác vụ theo lịch",L"",L"Đã hết hạn đối chiếu",unclear});
        }
        sender.finish(drainBy);
        if(sender.failed||Clock::now()>=drainBy)return 21;
        auto &p=trace.props.p;
        auto ms=[&](U value){return value>=armed?(value-armed)*1000/freq():0;};
        auto &q=trace.intake,&o=pending.meter;
        Message metrics{L"metrics",num(q.drops),num(o.drops),num(router.fullNames),num(router.fullKeys),
            num(router.fullRequests),num(sender.dropped),num(router.noFile),num(router.noKey),num(router.noResult),
            num(q.peak),num(o.peak),num(sender.meter.peak),num(pending.late),num(sender.batches),num(sender.encoded),
            num(ms(q.first)),num(ms(q.last)),num(ms(o.first)),num(ms(o.last)),num(q.peakBytes),num(o.peakBytes),
            num(sender.meter.peakBytes)};
        if(!sendMsg(pipe.h,metrics))return 21;
        sendMsg(pipe.h,{L"done",num(p.EventsLost),num(p.RealTimeBuffersLost),num(totalDropped()),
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
    Message stats,diagnostics;
    bool saturated=false;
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
    void prepare(bool withTasks=false){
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
        if(!sendMsg(pipe.h,{withTasks?L"tasks":L"start"}))throw std::runtime_error("start handshake");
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
    void receive(Row r){
        if(r.group==file||r.group==proc||r.group==L"Gói MSI"){
            r.original=r.name;r.name=nativePath(r.name);
            if(r.group==file)r.other=nativePath(r.other);
        }
        r.at=r.at>=epoch?(r.at-epoch)*1000000/freq():0;
        append(std::move(r));
    }
    void pump(){
        saturated=false;
        if(!active)return;
        Message m;
        auto until=Clock::now()+12ms;
        for(int i=0;i<256;i++){
            int k=readMsg(pipe.h,m);
            if(k==0)return;
            if(k<0)throw std::runtime_error("collector disconnected");
            if(m[0]==L"loss"&&m.size()==4){
                lossWarning=L"Ghi một phần  ·  Mất "+m[1]+L" sự kiện, "+m[2]+L" bộ đệm, "+m[3]+L" mục trong hàng đợi.";
                continue;
            }
            if(m[0]==L"metrics"&&m.size()==23){
                for(size_t j=1;j<m.size();++j)if(m[j].empty()||m[j].size()>20||
                    m[j].find_first_not_of(L"0123456789")!=W::npos)throw std::runtime_error("capture metrics");
                diagnostics=std::move(m);continue;
            }
            if(m[0]==L"done"&&m.size()==12){
                stats=m;active=false;sendMsg(pipe.h,{L"ack"});return;
            }
            if(m[0]!=L"batch"||m.size()<2)throw std::runtime_error("invalid report");
            for(size_t j=1;j<m.size();++j)receive(Row::decode(unpack(m[j])));
            if(Clock::now()>=until)break;
        }
        saturated=true;
    }
    void stop(){
        if(closing||!active)return;
        closing=true;auto deadline=Clock::now()+15s;
        if(!sendMsg(pipe.h,{L"stop"}))throw std::runtime_error("stop");
        while(active&&Clock::now()<deadline){pump();if(active&&!saturated)Sleep(3);}
        if(active)throw std::runtime_error("drain timeout");
        WaitForSingleObject(helper.h,1000);
    }
    ~Session(){
        pipe.reset();if(helper)WaitForSingleObject(helper.h,1500);
    }
};
}
