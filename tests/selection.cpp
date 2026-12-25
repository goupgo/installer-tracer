// Isolated desktop test. This console harness is never bundled with the GUI.
#include "../src/app.cpp"
#include <iostream>
using namespace it;

static void checkThat(bool value,const char*name){
    if(!value)throw std::runtime_error(name);
}
static void messages(){
    MSG msg{};
    for(int i=0;i<200&&PeekMessageW(&msg,nullptr,0,0,PM_REMOVE);++i){
        TranslateMessage(&msg);DispatchMessageW(&msg);
    }
}
static void deliver(App&app,const W&path){
    auto sender=startExe(exe(),L"--forward "+q(path),false,SW_HIDE);
    checkThat(!!sender,"sender");
    auto until=Clock::now()+30s;
    do{
        messages();
        if(WaitForSingleObject(sender.h,5)==WAIT_OBJECT_0&&!app.ctl.busy)break;
    }while(Clock::now()<until);
    DWORD code=1;
    checkThat(GetExitCodeProcess(sender.h,&code)&&code==0&&!app.ctl.busy,"delivery");
}
static void selectionTest(const W&path){
    INITCOMMONCONTROLSEX controls{sizeof(controls),ICC_LISTVIEW_CLASSES|ICC_STANDARD_CLASSES};InitCommonControlsEx(&controls);
    App app;
    WNDCLASSW wc{};wc.lpfnWndProc=windowProc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=cls;
    checkThat(RegisterClassW(&wc)!=0,"register");
    HWND h=CreateWindowExW(0,cls,L"Test",WS_OVERLAPPEDWINDOW,0,0,1190,760,nullptr,nullptr,wc.hInstance,&app);
    checkThat(!!h&&!IsWindowEnabled(app.c[track]),"initial state");
    deliver(app,path);
    checkThat(app.target&&app.target->same()&&fs::equivalent(path,app.target->path)&&
        IsWindowEnabled(app.c[track])&&IsWindowEnabled(app.c[normal])&&
        getText(app.c[status]).find(app.target->hash)!=W::npos&&app.report.rows.empty(),"selected file");
    std::cout<<"HANDOFF loaded=1 enabled=1 auto_launch=0 bytes="<<app.target->size<<std::endl;
    auto id=app.target->id;
    app.recording=true;
    deliver(app,(fs::path(exe()).parent_path()/L"fixture.exe").wstring());
    checkThat(app.target&&app.target->id==id,"selection changed while recording");
    app.recording=false;
    std::cout<<"HANDOFF recording_preserved=1"<<std::endl;
    DestroyWindow(h);
}
static int observeDiscord(const W&path){
    // CI has already checked the public WinGet manifest and Windows signature.
    auto base=known(FOLDERID_LocalAppData)/L"Discord";
    if(fs::exists(base))throw std::runtime_error("nonempty test profile");
    Selection input(path);
    checkThat(input.publisher.find(L"Discord Inc.")!=W::npos&&input.path.ends_with(L"DiscordSetup.exe"),"publisher or filename");
    std::vector<Row> rows;
    CaptureBuffer buffer{rows};
    Session session([&](Row r){buffer.append(std::move(r));});
    session.prepare(true);
    std::cout<<"DISCORD readiness=1 network="<<session.network<<std::endl;
    session.launch(path,L"-s",[&]{return input.same();});input.lock.reset();
    auto start=Clock::now(),quiet=start;
    U old=0;DWORD exitCode=STILL_ACTIVE;
    const auto target=base/L"app-1.0.9275"/L"Discord.exe";
    while(Clock::now()-start<120s&&session.active){
        session.pump();
        if(old!=buffer.events){old=buffer.events;quiet=Clock::now();}
        if(!GetExitCodeProcess(session.target.h,&exitCode))break;
        if(exitCode!=STILL_ACTIVE&&Clock::now()-quiet>15s)break;
        if(buffer.overflow)break;
        if(!session.saturated)Sleep(6);
    }
    session.stop();
    const auto update=base/L"Update.exe";
    bool hasUpdate=fs::is_regular_file(update),hasApp=fs::is_regular_file(target);
    int roots=0,updaters=0,discord=0,regWrites=0,network=0,otherChildren=0,errors=0;
    std::set<W> writes;
    for(const auto &r:rows){
        if(r.group==L"Phiên"&&r.action==L"Đường dẫn")std::cout<<"DISCORD names "<<utf8(r.reason)<<std::endl;
        if(r.group==proc&&r.action==L"Mở"){
            auto name=lower(leaf(r.name));
            if(name==L"discordsetup.exe")roots++;
            else if(name==L"update.exe")updaters++;
            else if(name==L"discord.exe")discord++;
            else otherChildren++;
        }
        if(r.group==file&&r.result==ok&&(r.action==L"Tạo"||r.action==L"Ghi"||r.action==L"Đổi tên")){
            writes.insert(lower(r.name));
            if(!r.other.empty())writes.insert(lower(r.other));
        }
        if(r.group==reg&&r.result==ok)++regWrites;
        if(r.group==net)++network;
        if(r.result==unverified)++errors;
    }
    auto &m=session.stats;
    checkThat(m.size()==12,"statistics unavailable");
    auto observedUpdate=writes.count(lower(update.wstring())),observedApp=writes.count(lower(target.wstring()));
    std::cout<<"DISCORD exit="<<exitCode<<" root="<<roots<<" updateProcesses="<<updaters<<" discordProcesses="<<discord
        <<" other="<<otherChildren<<" rows="<<rows.size()<<" paths="<<writes.size()<<" registry="<<regWrites<<" netRows="<<network<<" unconfirmed="<<errors<<std::endl;
    std::cout<<"DISCORD actualUpdate="<<hasUpdate<<" actualApp="<<hasApp<<" observedUpdate="<<observedUpdate<<" observedApp="<<observedApp<<std::endl;
    std::cout<<"DISCORD lost="<<std::stoull(m[1])<<" lostBuffers="<<std::stoull(m[2])<<" dropped="<<std::stoull(m[3])<<" decode="<<std::stoull(m[4])
        <<" unmatched="<<std::stoull(m[5])<<" cuts="<<std::stoull(m[6])<<" rootLinked="<<std::stoull(m[8])<<" stopped="<<std::stoull(m[9])<<std::endl;
    std::cout<<"DISCORD raw="<<buffer.events<<" retainedBytes="<<buffer.ram<<" overflow="<<buffer.overflow
        <<" rootExit="<<buffer.rootEnded<<" requested="<<std::stoull(m[11])<<std::endl;
    checkThat(session.diagnostics.size()==23,"missing capture counters");
    std::cout<<"DISCORD metrics";
    for(size_t i=1;i<session.diagnostics.size();i++)std::cout<<" "<<std::stoull(session.diagnostics[i]);
    std::cout<<std::endl;
    if(buffer.overflow||!buffer.rootEnded||m[11]!=L"1")return 13;
    if(exitCode!=0||!hasUpdate||!hasApp)return 10;
    if(!roots||!updaters||!observedApp||!observedUpdate||m[8]!=L"1"||m[9]!=L"1")return 11;
    if(m[1]!=L"0"||m[2]!=L"0"||m[3]!=L"0"||m[4]!=L"0"||m[6]!=L"0"||m[10]!=L"0")return 12;
    std::cout<<"DISCORD verified two file markers; no completeness claim"<<std::endl;
    return 0;
}
int wmain(int argc,wchar_t**argv){
    try{
        int role=special(argc,argv);if(role>=0)return role;
        CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
        if(argc!=3)return 2;
        W path=fs::absolute(argv[2]).wstring();
        if(W(argv[1])==L"--forward")return forwardSelection(FindWindowW(cls,nullptr),path)?0:3;
        if(W(argv[1])==L"--select"){selectionTest(path);return 0;}
        if(W(argv[1])==L"--observe")return observeDiscord(path);
        return 4;
    }catch(const std::exception&e){std::cerr<<"Test exception "<<e.what()<<std::endl;return 1;}
}
