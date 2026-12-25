// Local, disposable stress fixture. Run the executable without arguments.
#include "../src/engine.hpp"
#include <iostream>
using namespace it;
static constexpr int files=64,repeats=512,amount=512;
static fs::path area(const W&key){return fs::temp_directory_path()/(L"IT-Burst-"+key);}
static fs::path nameAt(const fs::path&dir,int i){return dir/(num(i)+L".dat");}
static int generate(const W&key){
    if(!validKey(key))return 2;
    const auto dir=area(key);
    if(!plain(dir.wstring())||!fs::is_directory(dir))return 3;
    std::array<BYTE,amount> bytes{};
    for(int i=0;i<files;++i){
        Handle h(CreateFileW(nameAt(dir,i).c_str(),GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
        if(!h)return 4;
        for(int j=0;j<repeats;++j){
            DWORD wrote=0;
            if(!WriteFile(h.h,bytes.data(),amount,&wrote,nullptr)||wrote!=amount)return 5;
        }
    }
    return 0;
}
int wmain(int argc,wchar_t**argv){
    try{
        int role=special(argc,argv);if(role>=0)return role;
        if(argc==3&&W(argv[1])==L"--fixture")return generate(argv[2]);
        if(argc!=1)return 2;
        CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
        auto key=guid();const auto dir=area(key);
        if(!fs::create_directory(dir))return 3;
        struct Cleanup{fs::path dir;~Cleanup(){
            std::error_code ec;
            for(int i=0;i<files;++i)fs::remove(nameAt(dir,i),ec);
            fs::remove(dir,ec);
        }} cleanup{dir};
        std::vector<Row> rows;
        CaptureBuffer buffer{rows};
        Session s([&](Row r){buffer.append(std::move(r));});
        s.prepare(true);s.launch(exe(),L"--fixture "+key);
        auto deadline=Clock::now()+50s;
        while(Clock::now()<deadline&&WaitForSingleObject(s.target.h,0)==WAIT_TIMEOUT){
            s.pump();if(!s.saturated)Sleep(3);
        }
        DWORD code=1;if(!GetExitCodeProcess(s.target.h,&code)||code)return 4;
        s.stop();
        if(s.stats.size()!=12||s.diagnostics.size()!=23)return 5;
        auto &m=s.stats;auto &d=s.diagnostics;
        std::set<W> written,created;
        U operations=0,total=0,audit=0,gaps=0;
        for(auto &r:rows){
            if(r.group==L"Cấu hình"&&r.name==L"Tác vụ theo lịch"){++audit;if(r.action==L"Thiếu dữ liệu")++gaps;}
            if(r.group!=file||r.result!=ok||r.name.find(key)==W::npos)continue;
            if(r.action==L"Tạo")created.insert(lower(leaf(r.name)));
            if(r.action==L"Ghi"){written.insert(lower(leaf(r.name)));operations+=r.count;total+=r.bytes;}
        }
        std::cout<<"BURST created="<<created.size()<<" written="<<written.size()<<" successful="<<operations
            <<" requested="<<files*repeats<<" bytes="<<total<<" stored="<<rows.size()
            <<" taskChecks="<<audit<<" partialTasks="<<gaps<<std::endl;
        std::cout<<"BURST lost="<<std::stoull(m[1])<<" dropped="<<std::stoull(m[3])
            <<" unmatched="<<std::stoull(m[5])<<" metrics";
        for(size_t i=1;i<d.size();++i)std::cout<<" "<<std::stoull(d[i]);
        std::cout<<std::endl;
        for(int i=0;i<files;++i){
            auto p=nameAt(dir,i);auto name=p.filename().wstring();
            if(!fs::exists(p)||fs::file_size(p)!=repeats*amount||!created.count(name)||!written.count(name))return 6;
        }
        U internal=0;for(int i=1;i<=6;++i)internal+=std::stoull(d[i]);
        if(internal!=std::stoull(m[3])||std::stoull(d[7])+std::stoull(d[8])+std::stoull(d[9])!=std::stoull(m[5]))return 7;
        if(m[1]!=L"0"||m[2]!=L"0"||m[3]!=L"0"||m[4]!=L"0"||m[6]!=L"0"||
           m[8]!=L"1"||m[9]!=L"1"||m[10]!=L"0"||m[11]!=L"1"||buffer.overflow||!buffer.rootEnded||!audit)return 8;
        if(operations!=U(files)*repeats||total!=U(files)*repeats*amount)return 9;
        std::cout<<"BURST verified 32768 writes, file contents by length and separate counters"<<std::endl;
        return 0;
    }catch(const std::exception&e){std::cerr<<"BURST exception "<<e.what()<<std::endl;return 10;}
}
