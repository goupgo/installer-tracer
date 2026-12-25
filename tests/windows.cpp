#include "../src/engine.hpp"
#include "msi.hpp"
#include "network.hpp"
#include "measure.hpp"
#include <iostream>
using namespace it;
struct Fixture {
    W key=guid(),folder=L"IT-Test-"+key,sub=L"Software\\"+folder;
    fs::path base=fs::temp_directory_path()/folder;
    HKEY hk=nullptr;
    Fixture(){
        if(!fs::create_directory(base))throw std::runtime_error("create");
        DWORD disp=0;
        if(RegCreateKeyExW(HKEY_CURRENT_USER,sub.c_str(),0,nullptr,REG_OPTION_VOLATILE,KEY_ALL_ACCESS,nullptr,&hk,&disp)||disp!=1)throw std::runtime_error("key");
        DWORD zero=0;
        for(int i=20;i<25;i++)if(RegSetValueExW(hk,(L"Giá trị "+num(i)).c_str(),0,REG_DWORD,(BYTE*)&zero,4))throw std::runtime_error("seed");
    }
    ~Fixture(){
        RegCloseKey(hk);RegDeleteKeyW(HKEY_CURRENT_USER,sub.c_str());
        std::error_code ec;fs::remove_all(base,ec);
    }
};
int networkTest(const W&fixture){
    using namespace it::testing;
    WSADATA data{};if(WSAStartup(MAKEWORD(2,2),&data))return 1;
    Fixture f;LocalSocket server;auto addr=loopback(0);int len=sizeof(addr);
    if(::bind(server.s,(sockaddr*)&addr,len)||listen(server.s,1)||getsockname(server.s,(sockaddr*)&addr,&len))return 2;
    auto port=ntohs(addr.sin_port);std::ofstream(f.base/L"port.txt")<<port;
    int events=0,loop=0;U bytes=0;bool tmp=false;
    Session s([&](Row row){
        if(row.group==net){
            events++;if(row.name==L"127.0.0.1"){loop++;if(row.action==L"Nhận")bytes+=row.bytes;}
        }
        if(row.group==file&&leaf(row.name)==L"sample.tmp"&&row.result==ok)tmp=true;
    });
    s.prepare();s.launch(fixture,L"network "+f.key);
    if(!server.readable())return 3;
    LocalSocket peer(accept(server.s,nullptr,nullptr));if(send(peer.s,"sample-payload",14,0)!=14)return 4;
    shutdown(peer.s,SD_SEND);
    if(WaitForSingleObject(s.target.h,8000)!=WAIT_OBJECT_0)return 5;
    s.stop();std::cout<<"T05 network events="<<events<<" loopback="<<loop<<" receive="<<bytes<<" temporary="<<tmp<<std::endl;
    if(!fs::exists(f.base/L"download.dat")||fs::file_size(f.base/L"download.dat")!=14||!tmp)return 6;
    if(!loop||!bytes)return 7;
    return 0;
}
int lifecycle(const W&fixture){
    Fixture f;
    auto root=f.base/L"Private";privateFolder(root,true);
    auto p=root/(guid()+L".itdb");
    std::vector<Row> rows;
    {
        Database db(p,true);
        rows.push_back({file,L"Tạo",L"test.txt",L"",ok,direct,L"private",L"1",0,4});
        db.save(rows,0);
    }
    if(findInterrupted(root)!=p.filename().wstring())return 19;
    Report r;r.read(p);
    if(!r.partial||r.rows.size()!=1||r.rows[0].fields()!=rows[0].fields())return 20;
    auto saved=writeReports(root,rows,true,true);
    if(!fs::exists(saved/L"report.html")||!fs::exists(saved/L"report.json"))return 21;
    std::cout<<"T12 partial database readable and T14 report write passed\n";
    {
        Session guard([](Row){});
        guard.prepare();bool blocked=false;
        try{guard.launch(fixture,L"main "+f.key,[]{return false;});}catch(...){blocked=true;}
        if(!blocked||guard.active||fs::exists(f.base/L"main.marker"))return 25;
    }
    std::cout<<"T10 refused validation did not launch fixture passed\n";
    Snapshot before;before.capture();
    {
        Session s([&](Row row){rows.emplace_back(std::move(row));});
        s.prepare();
        bool failed=false;
        try{Trace other(GetCurrentProcessId());other.start();}catch(...){failed=true;}
        if(!failed)return 22;
        s.launch(fixture,L"linger "+f.key);
        auto until=Clock::now()+4s;
        while(Clock::now()<until&&!fs::exists(f.base/L"linger.marker")){s.pump();Sleep(10);}
        s.stop();s.stop();
        bool running=WaitForSingleObject(s.target.h,0)==WAIT_TIMEOUT;
        if(!running||WaitForSingleObject(s.target.h,5000)!=WAIT_OBJECT_0||!fs::exists(f.base/L"later.marker")||
            s.stats.empty()||s.stats[8]!=L"1"||s.stats[9]!=L"1"||s.stats[7]==L"0")return 23;
    }
    Snapshot after;after.capture();before.compare(after,rows);
    reconcile(rows);
    std::cout<<"T12 name conflict, T18 independent completion and T21 double stop passed\n";
    Row marker{file,L"Tạo",(f.base/L"later.marker").wstring(),L"",ok,direct};
    r.rows={marker};reconcile(r.rows);fs::remove(f.base/L"later.marker");r.rescan();
    if(r.rows.size()!=2||r.rows.back().result!=L"Đã mất")return 24;
    std::cout<<"T16 offline rescan passed\n";
    return 0;
}
bool sameContext(HANDLE process){
    HANDLE token=nullptr;
    if(!OpenProcessToken(process,TOKEN_QUERY,&token))return false;
    Handle t(token);DWORD needed=0;std::vector<BYTE> buf(4096);
    if(!GetTokenInformation(token,TokenUser,buf.data(),DWORD(buf.size()),&needed))return false;
    LPWSTR other=nullptr;
    if(!ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(buf.data())->User.Sid,&other))return false;
    bool same=other==userSid();LocalFree(other);
    TOKEN_ELEVATION child{},own{};
    return same&&GetTokenInformation(token,TokenElevation,&child,sizeof(child),&needed)&&
        GetTokenInformation(GetCurrentProcessToken(),TokenElevation,&own,sizeof(own),&needed)&&child.TokenIsElevated==own.TokenIsElevated;
}
int fastTest(const W&fixture){
    int valid=0;
    for(int i=0;i<20;i++){
        Fixture f;std::set<W> markers;
        Session s([&](Row r){
            if(r.group==file&&r.action==L"Tạo"&&r.result==ok&&r.name.find(f.key)!=W::npos&&r.name.ends_with(L".marker"))markers.insert(leaf(r.name));
        });
        s.prepare();s.launch(fixture,L"fast "+f.key);bool context=sameContext(s.target.h);
        auto until=Clock::now()+5s;
        while(!fs::exists(f.base/L"child.marker")&&Clock::now()<until){s.pump();Sleep(10);}
        Sleep(50);s.stop();
        if(context&&fs::exists(f.base/L"fast.marker")&&fs::exists(f.base/L"child.marker")&&markers==std::set<W>{L"fast.marker",L"child.marker"}
            &&s.stats.size()==12&&s.stats[1]==L"0"&&s.stats[2]==L"0"&&s.stats[3]==L"0"&&s.stats[8]==L"1"&&s.stats[9]==L"1")valid++;
    }
    std::cout<<"T11 same identity, elevation, first file and quick child "<<valid<<"/20"<<std::endl;
    return valid==20?0:8;
}
int wmain(int argc,wchar_t**argv){
    try{
        int role=special(argc,argv);if(role>=0)return role;
        CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
        Fixture f;
        auto fixture=(fs::path(exe()).parent_path()/L"fixture.exe").wstring();
        if(argc==2&&W(argv[1])==L"x86")fixture=(fs::path(exe()).parent_path()/L"fixture32.exe").wstring();
        Selection selected(fixture);if(!selected.same()||selected.hash.size()!=64)return 11;selected.lock.reset();
        if(argc==2&&W(argv[1])==L"network")return networkTest(fixture);
        if(argc==2&&W(argv[1])==L"measure")return it::testing::benchmark(fixture);
        if(argc==2&&W(argv[1])==L"shared")return it::testing::sharedTest();
        if(argc==2&&W(argv[1])==L"chain")return it::testing::msiTest(true);
        if(argc==2&&W(argv[1])==L"msi")return it::testing::msiTest();
        if(argc==2&&W(argv[1])==L"lifecycle")return lifecycle(fixture);
        if(argc==2&&W(argv[1])==L"fast")return fastTest(fixture);
        std::vector<Row> rows;
        Session s([&](Row r){rows.emplace_back(std::move(r));});
        s.prepare();std::cout<<"Readiness mask 7. Network enabled "<<s.network<<std::endl;
        Snapshot first;first.scan(HKEY_CURRENT_USER,f.sub,0,0);
        s.launch(fixture,L"main "+f.key);
        auto noise=startExe(fixture,L"noise "+f.key,false,SW_HIDE);
        auto limit=Clock::now()+12s;
        while(Clock::now()<limit&&!fs::exists(f.base/L"C.marker")){s.pump();Sleep(25);}
        for(int i=0;i<20;i++){s.pump();Sleep(25);}
        s.stop();s.stop();
        Snapshot finalState;finalState.scan(HKEY_CURRENT_USER,f.sub,0,0);first.annotate(finalState,rows);
        int added=0,changed=0;
        for(const auto&r:rows){
            if(r.state==L"Mới so với đầu phiên")++added;
            if(r.state==L"Đã đổi so với đầu phiên")++changed;
        }
        std::cout<<"T02 exact key baseline new="<<added<<" changed="<<changed<<std::endl;
        DWORD rc=999;GetExitCodeProcess(s.target.h,&rc);
        int actual=0,values=0;
        for(auto &p:fs::recursive_directory_iterator(f.base))if(p.path().extension()==L".dat")++actual;
        for(DWORD i=0;i<25;i++){
            DWORD v=0,n=4;
            if(!RegQueryValueExW(f.hk,i?(L"Giá trị "+num(i)).c_str():L"",nullptr,nullptr,(BYTE*)&v,&n)&&v==i)++values;
        }
        std::set<W> created,removed,moved,written,keys,markers;
        int procs=0,denied=0,allSet=0,opens=0,matchedNames=0,emptyNames=0;bool noiseAttributed=false;
        for(auto &r:rows){
            if(r.group==proc&&r.action==L"Mở")procs++;
            if(r.group==file){
                opens++;
                if(r.name.find(f.key)==W::npos)continue;
                W name=leaf(r.name);
                if(name==L"noise.marker")noiseAttributed=true;
                if(r.result!=ok)continue;
                if(name.ends_with(L".marker"))markers.insert(name);
                if(!name.ends_with(L".dat"))continue;
                if(r.action==L"Tạo")created.insert(name);
                if(r.action==L"Xóa")removed.insert(name);
                if(r.action==L"Đổi tên"&&r.other.find(L"renamed")!=W::npos)moved.insert(name);
                if(r.action==L"Ghi")written.insert(name);
            }
            if(r.group==reg&&r.action==L"Đặt giá trị"){
                ++allSet;
                if(r.other.starts_with(L"Giá trị "))++matchedNames;
                if(r.name.starts_with(L"("))++emptyNames;
                if(r.result==L"Bị từ chối"&&r.other==L"Denied")++denied;
                if(lower(r.name).find(lower(f.key))!=W::npos&&r.result==ok)keys.insert(r.other);
            }
        }
        std::cout<<"Fixture exit "<<rc<<" actual files "<<actual<<" registry "<<values
            <<"\nObserved procs "<<procs<<" file ops "<<opens<<" creates "<<created.size()<<" writes "<<written.size()
            <<" removes "<<removed.size()<<" renames "<<moved.size()<<" markers "<<markers.size()
            <<" noise "<<noiseAttributed<<" sets "<<allSet<<" key values "<<keys.size()<<" denied "<<denied<<" matched names "<<matchedNames<<" unresolved "<<emptyNames<<std::endl;
        std::wcout<<L"Loss ETW/buffers/queue/decode/unmatched/cut/own/root/stopped/result/requested ";
        for(size_t i=1;i<s.stats.size();i++)std::wcout<<s.stats[i]<<L" ";
        std::wcout<<std::endl;
        if(rc||actual!=90||values!=25||!fs::exists(f.base/L"C.marker")||!fs::exists(f.base/L"noise.marker"))return 3;
        if(s.stats.empty()||s.stats[8]!=L"1"||s.stats[9]!=L"1"||s.stats[1]!=L"0"||s.stats[2]!=L"0"||s.stats[3]!=L"0")return 4;
        std::cout<<"T01 created="<<created.size()<<" removed="<<removed.size()<<" renamed="<<moved.size()<<" on disk="<<actual<<std::endl;
        std::cout<<"T02 values="<<keys.size()<<" denial="<<denied<<std::endl;
        std::cout<<"T03 stages="<<markers.size()<<" T06 noise attributed="<<noiseAttributed<<std::endl;
        if(procs!=3||markers.size()!=3||noiseAttributed||created.size()!=100||written.size()!=100||removed.size()!=10||moved.size()!=5||keys.size()!=25||added!=20||changed!=5||denied!=1)return 5;
        return 0;
    }catch(const std::exception&e){std::cerr<<"Test exception "<<e.what()<<std::endl;return 1;}
}
