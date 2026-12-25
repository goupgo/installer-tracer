#include "../src/app.cpp"
#include <iostream>
using namespace it;
using namespace it::migration;
static void insist(bool condition){if(!condition)throw std::runtime_error("unexpected state");}
int wmain(){
    auto base=fs::temp_directory_path()/guid(),other=base/L"Disk";
    try{
        privateFolder(base,true);
        for(wchar_t d=L'D';d<=L'Z';++d){
            fs::path root=W(1,d)+L":\\";
            if(root==base.root_path()||!suitable(root))continue;
            try{auto trial=root/(L"IT-Check-"+guid());privateFolder(trial,true);other=trial;break;}catch(...){}
        }
        if(!fs::exists(other))privateFolder(other,true);
        auto src=base/L"Discord";privateFolder(src,true);
        privateFolder(src/L"Trống",true);
        std::ofstream(src/L"Tệp (1)")<<"initial";
        W tag=L"Discord-Application";
        auto p=plan(src,other,tag);
        execute(p);insist(hasDirectoryJunction(src)&&fs::equivalent(src,p.dest)&&fs::is_directory(p.saved/L"Trống"));
        std::ofstream(src/L"Tệp (1)")<<"new content";
        auto back=plan(src,{},tag);
        insist(back.undo);execute(back);insist(!hasDirectoryJunction(src)&&fs::file_size(src/L"Tệp (1)")==11&&fs::file_size(p.saved/L"Tệp (1)")==7);
        bool refused=false;
        try{plan(src,other,tag);}catch(const Problem&){refused=true;}
        insist(refused);
        fs::create_hard_link(src/L"Tệp (1)",src/L"Link");
        refused=false;
        try{inventory(src,{},{});}catch(const Problem&){refused=true;}
        insist(refused);fs::remove(src/L"Link");
        auto trial=plan(src,other,L"Discord-UserData");refused=false;
        try{execute(trial,[](const W&,U){throw Problem{L"cancel"};});}catch(const Problem&){refused=true;}
        insist(refused&&!hasDirectoryJunction(src)&&fs::file_size(src/L"Tệp (1)")==11);
        std::cout<<"MOVE crossDrive="<<(other.root_path()!=base.root_path())<<" preserve=1 restoreLatest=1 rejectCollision=1 hardLink=1 cancel=1"<<std::endl;
        fs::remove_all(other);fs::remove_all(base);return 0;
    }catch(const Problem&e){std::cerr<<"MOVE issue "<<utf8(e.message)<<" error="<<GetLastError()<<std::endl;return 1;}
    catch(...){std::cerr<<"MOVE exception "<<GetLastError()<<std::endl;return 2;}
}
