#pragma once
#include "legacy.hpp"
namespace it {
enum class Part {Package,History,Empty,Verb};
struct Candidate {
    Part kind;
    fs::path path;
    W label,id,hash;
    U size=0;
};
inline Handle verifiedOpen(const fs::path&p,bool eraseAccess=false,bool folder=false){
    if(!plain(p.wstring())||p==p.root_path())return {};
    Handle h(CreateFileW(p.c_str(),(folder?FILE_READ_ATTRIBUTES:GENERIC_READ)|(eraseAccess?DELETE:0),
        FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT|(folder?FILE_FLAG_BACKUP_SEMANTICS:0),nullptr));
    BY_HANDLE_FILE_INFORMATION info{};
    if(!h||!GetFileInformationByHandle(h.h,&info)||info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE)||
       !!(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)!=folder||(!folder&&info.nNumberOfLinks!=1))return {};
    return h;
}
inline Candidate inspectOld(const fs::path&p,Part type){
    auto h=verifiedOpen(p,false,type==Part::Empty);
    if(!h)throw std::runtime_error("locked or unsafe");
    Candidate item{type,p,L"",identity(h.h)};
    if(item.id.empty())throw std::runtime_error("file id");
    if(type!=Part::Empty){
        LARGE_INTEGER n{};
        if(!GetFileSizeEx(h.h,&n)||n.QuadPart>(type==Part::History?128ll<<20:4ll<<20))throw std::runtime_error("size");
        item.size=n.QuadPart;item.hash=sha256(h.h);
    }
    return item;
}
inline W priorMenu(){
    W path;
    for(W kind:{L"exefile",L"Msi.Package"}){
        W root=L"Software\\Classes\\"+kind+L"\\shell\\InstallTracker.Watch";
        Key k(HKEY_CURRENT_USER,root),cmd(HKEY_CURRENT_USER,root+L"\\command");
        if(!k.h)continue;
        W old=k.stringValue(L"InstallTracker.Path");
        if(k.stringValue(L"InstallTracker.Owner")!=L"InstallTracker.01"||old.empty()||
           cmd.stringValue(L"")!=q(old)+L" \"%1\""||(!path.empty()&&old!=path))throw std::runtime_error("menu conflict");
        path=old;
    }
    return path;
}
inline bool orphanMenu(const W&path){
    if(path.empty()||!plain(path)||lower(leaf(path))!=L"installtracker.exe")return false;
    auto attr=GetFileAttributesW(path.c_str());
    auto code=GetLastError();
    return attr==INVALID_FILE_ATTRIBUTES&&(code==ERROR_PATH_NOT_FOUND||code==ERROR_FILE_NOT_FOUND);
}
inline W oldVersion(const fs::path&base){
    if(base.empty()||base==base.root_path()||fs::equivalent(base,fs::path(exe()).parent_path()))return {};
    auto app=inspectOld(base/L"InstallTracker.exe",Part::Package);
    for(auto &e:legacyFiles)if(W(e.name)==L"InstallTracker.exe"&&app.hash==e.digest)return e.version;
    return {};
}
inline bool hasSidecars(const fs::path&p){
    for(auto ext:{L"-wal",L"-journal",L"-shm"})if(fs::exists(p.wstring()+ext))return true;
    return false;
}
inline std::vector<Candidate> upgradePlan(const fs::path&base,const fs::path&logs,const W&registered){
    std::vector<Candidate> plan;
    bool stale=orphanMenu(registered);
    if(stale)plan.push_back({Part::Verb,registered,L"Sửa lệnh trỏ đến tệp đã mất"});
    if(!base.empty()){
        W version=oldVersion(base);
        if(version.empty())throw std::runtime_error("unsupported build");
        if(!stale&&!registered.empty()&&fs::equivalent(registered,base/L"InstallTracker.exe"))
            plan.push_back({Part::Verb,registered,L"Chuyển menu sang bản mới"});
        for(auto&e:legacyFiles)if(version==e.version){
            try{
                auto item=inspectOld(base/e.name,Part::Package);
                if(item.hash!=e.digest)continue;
                item.label=L"Chương trình "+version;
                plan.push_back(item);
            }catch(...){/* preserve locked or unknown content */}
        }
        W name=lower(base.filename().wstring());
        if(name==L"installtracker"||name==L"installtracker-"+version||name==L"installtracker-"+version+L"-windows-x64"){
            auto folder=inspectOld(base,Part::Empty);
            folder.label=L"Chỉ xóa khi trống";plan.push_back(folder);
        }
    }
    if(!plain(logs.wstring())||logs.filename()!=L"InstallTracker")return plan;
    size_t seen=0;U bytes=0;
    for(const auto&entry:fs::directory_iterator(logs)){
        if(++seen>512)break;
        auto p=entry.path();
        if(p.extension()!=L".itdb"||!validKey(p.stem().wstring()))continue;
        try{
            if(!plain(p.wstring())||hasSidecars(p))continue;
            auto n=fs::file_size(p);if(n>128ull<<20||bytes+n>256ull<<20)continue;
            bytes+=n;
            auto locked=verifiedOpen(p);if(!locked)continue;
            auto item=inspectOld(p,Part::History);
            Database db(p,false);
            if(db.interrupted())continue;
            Database::Statement first(db.db,"SELECT item FROM history WHERE n=1");
            if(db.a.step(first.p)!=100)continue;
            int len=db.a.bytes(first.p,0);auto data=db.a.blob(first.p,0);
            if(!data||len<2||len>120000||len%2)continue;
            W payload(len/2,0);memcpy(payload.data(),data,len);
            Row row=Row::decode(unpack(payload));
            if(row.group!=L"Phiên"||row.action!=L"Tệp đã chọn")continue;
            auto pos=row.reason.rfind(L" · InstallTracker ");
            if(pos==W::npos)continue;
            W stamp=row.reason.substr(pos+W(L" · InstallTracker ").size());
            if(!stamp.starts_with(L"0.1 · ")&&!stamp.starts_with(L"0.1.1 · ")&&!stamp.starts_with(L"0.2 · "))continue;
            item.label=L"Lịch sử "+stamp+L" · "+leaf(row.name);
            plan.push_back(item);
        }catch(...){/* leave unrecognized databases alone */}
    }
    return plan;
}
inline Handle recheck(const Candidate&item){
    bool folder=item.kind==Part::Empty;
    if(item.kind==Part::Verb||(item.kind==Part::History&&hasSidecars(item.path)))return {};
    auto h=verifiedOpen(item.path,true,folder);
    LARGE_INTEGER n{};
    if(!h||item.id.empty()||item.id!=identity(h.h)||(!folder&&
       (!GetFileSizeEx(h.h,&n)||U(n.QuadPart)!=item.size||item.hash!=sha256(h.h))))return {};
    return h;
}
inline bool discard(const Candidate&item,const fs::path&backup){
    auto h=recheck(item);
    if(!h)return false;
    if(item.kind!=Part::Empty&&!backup.empty()){
        fs::path dest=backup/item.path.filename();
        Handle out(CreateFileW(dest.c_str(),GENERIC_WRITE|GENERIC_READ,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
        LARGE_INTEGER zero{};
        if(!out||!SetFilePointerEx(h.h,zero,nullptr,FILE_BEGIN))return false;
        std::vector<BYTE> data(65536);
        for(U left=item.size;left;){
            DWORD n=0,w=0;
            if(!ReadFile(h.h,data.data(),DWORD(std::min<U>(left,data.size())),&n,nullptr)||!n||
               !WriteFile(out.h,data.data(),n,&w,nullptr)||w!=n)return false;
            left-=n;
        }
        if(!FlushFileBuffers(out.h)||sha256(out.h)!=item.hash)return false;
    }
    // Windows refuses a directory disposition if anything remains inside.
    FILE_DISPOSITION_INFO remove{TRUE};
    return SetFileInformationByHandle(h.h,FileDispositionInfo,&remove,sizeof(remove))!=0;
}
}
