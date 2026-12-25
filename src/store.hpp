#pragma once
#include "session.hpp"
#include "inspect.hpp"
#include "report.hpp"
namespace it {
inline W userSid(){
    HANDLE raw=nullptr;if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&raw))throw std::runtime_error("token");
    Handle h(raw);DWORD n=0;GetTokenInformation(h.h,TokenUser,nullptr,0,&n);
    std::vector<BYTE> buf(n);
    if(!GetTokenInformation(h.h,TokenUser,buf.data(),n,&n))throw std::runtime_error("user");
    LPWSTR text=nullptr;
    if(!ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(buf.data())->User.Sid,&text))throw std::runtime_error("SID");
    W sid=text;LocalFree(text);return sid;
}
inline fs::path known(REFKNOWNFOLDERID id){
    PWSTR s=nullptr;if(FAILED(SHGetKnownFolderPath(id,0,nullptr,&s)))throw std::runtime_error("folder");
    fs::path p(s);CoTaskMemFree(s);return p;
}
inline void privateFolder(const fs::path&path,bool fresh){
    if(!plain(path.wstring()))throw std::runtime_error("unsafe folder");
    auto sddl=L"D:P(A;OICI;FA;;;SY)(A;OICI;FA;;;"+userSid()+L")";
    PSECURITY_DESCRIPTOR desc=nullptr;
    if(!ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl.c_str(),SDDL_REVISION_1,&desc,nullptr))throw std::runtime_error("ACL");
    SECURITY_ATTRIBUTES sa{sizeof(sa),desc,FALSE};
    bool valid=CreateDirectoryW(path.c_str(),&sa)!=0;
    DWORD err=GetLastError();LocalFree(desc);
    if(!valid&&(fresh||err!=ERROR_ALREADY_EXISTS||!fs::is_directory(path)))throw std::runtime_error("create directory");
}
inline fs::path home(){return known(FOLDERID_LocalAppData)/L"InstallTracker";}
struct Sql {
    HMODULE h=LoadLibraryExW(L"winsqlite3.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    template<class T> T load(const char*name){
        auto fn=h?GetProcAddress(h,name):nullptr;
        if(!fn)throw std::runtime_error("WinSQLite");
        return reinterpret_cast<T>(fn);
    }
    using P=void*;
    using Destructor=void(*)(void*);
    int (*open)(const char*,P*,int,const char*)=load<decltype(open)>("sqlite3_open_v2");
    int (*close)(P)=load<decltype(close)>("sqlite3_close");
    int (*prepare)(P,const char*,int,P*,const char**)=load<decltype(prepare)>("sqlite3_prepare_v2");
    int (*bind)(P,int,const void*,int,Destructor)=load<decltype(bind)>("sqlite3_bind_blob");
    int (*step)(P)=load<decltype(step)>("sqlite3_step");
    int (*reset)(P)=load<decltype(reset)>("sqlite3_reset");
    int (*finalize)(P)=load<decltype(finalize)>("sqlite3_finalize");
    const void* (*blob)(P,int)=load<decltype(blob)>("sqlite3_column_blob");
    int (*bytes)(P,int)=load<decltype(bytes)>("sqlite3_column_bytes");
};
inline Sql& sqlite(){static Sql x;return x;}
struct Database {
    Sql &a=sqlite();
    void* db=nullptr;
    fs::path path;
    struct Statement {
        Sql &a=sqlite();void*p=nullptr;
        Statement(void*db,const char*sql){
            if(a.prepare(db,sql,-1,&p,nullptr))throw std::runtime_error("prepare");
        }
        ~Statement(){if(p)a.finalize(p);}
        void write(const W&data){
            if(a.bind(p,1,data.data(),int(data.size()*2),reinterpret_cast<Sql::Destructor>(INT_PTR(-1)))||a.step(p)!=101||a.reset(p))throw std::runtime_error("sqlite write");
        }
    };
    void exec(const char*sql){
        Statement s(db,sql);
        int rc=a.step(s.p);if(rc!=101&&rc!=100)throw std::runtime_error("sqlite");
    }
    Database(fs::path p,bool create):path(p){
        if(!plain(p.wstring())||p.extension()!=L".itdb"||!validKey(p.stem().wstring()))throw std::runtime_error("path");
        if(create){
            Handle f(CreateFileW(p.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
            if(!f)throw std::runtime_error("create");
        }
        try{
            if(a.open(utf8(p.wstring()).c_str(),&db,create?2:1,nullptr))throw std::runtime_error("open");
            exec("PRAGMA trusted_schema=OFF");exec("PRAGMA temp_store=MEMORY");
            if(create){
                exec("PRAGMA journal_mode=DELETE");exec("PRAGMA synchronous=FULL");
                exec("CREATE TABLE history(n INTEGER PRIMARY KEY, item BLOB NOT NULL)");
                Statement put(db,"INSERT INTO history VALUES(0,?)");
                put.write(pack({L"InstallTracker/1",p.stem().wstring(),L"Đang ghi",L"1"}));
            }
        }catch(...){if(db)a.close(db);db=nullptr;throw;}
    }
    ~Database(){if(db)a.close(db);}
    Database(const Database&)=delete;
    void save(const std::vector<Row>&rows,size_t from,bool complete=false,bool partial=true,const W&reason=L""){
        exec("BEGIN IMMEDIATE");
        if(complete)exec("DELETE FROM history WHERE n>0");
        Statement put(db,"INSERT INTO history(item) VALUES(?)");
        for(size_t i=from;i<rows.size();++i)put.write(pack(rows[i].fields()));
        if(complete){
            Statement update(db,"UPDATE history SET item=? WHERE n=0");
            update.write(pack({L"InstallTracker/1",path.stem().wstring(),reason,partial?L"1":L"0"}));
        }
        exec("COMMIT");
    }
    bool interrupted(){
        Statement s(db,"SELECT item FROM history WHERE n=0");
        if(a.step(s.p)!=100)return false;
        int n=a.bytes(s.p,0);if(n<2||n>2048||n%2)return false;
        auto ptr=a.blob(s.p,0);if(!ptr)return false;
        W header(n/2,0);memcpy(header.data(),ptr,n);
        auto fields=unpack(header);
        return fields.size()==4&&fields[0]==L"InstallTracker/1"&&fields[1]==path.stem().wstring()&&fields[2]==L"Đang ghi";
    }
    void read(std::vector<Row>&rows,W&reason,bool&partial){
        Statement get(db,"SELECT item FROM history ORDER BY n LIMIT 100002");
        bool first=true;size_t total=0;int rc=0;
        while((rc=a.step(get.p))==100){
            int n=a.bytes(get.p,0);
            if(n<2||n%2||n>512*1024||(total+=n)>(128u<<20))throw std::runtime_error("size");
            W s(n/2,0);auto ptr=a.blob(get.p,0);if(!ptr)throw std::runtime_error("entry");memcpy(s.data(),ptr,n);
            auto f=unpack(s);
            if(first){
                if(f.size()!=4||f[0]!=L"InstallTracker/1"||f[1]!=path.stem().wstring())throw std::runtime_error("header");
                reason=f[2];partial=f[3]!=L"0";if(reason==L"Đang ghi")reason=L"Gián đoạn, chỉ có dữ liệu đã lưu";
                first=false;
            }else rows.emplace_back(Row::decode(f));
        }
        if(first||rc!=101||rows.size()>100000)throw std::runtime_error("history");
    }
    U used()const{
        U sum=0;
        for(auto suffix:{L"",L"-journal",L"-wal",L"-shm"}){
            fs::path p(path.wstring()+suffix);if(fs::exists(p))sum+=fs::file_size(p);
        }
        return sum;
    }
};
inline W findInterrupted(const fs::path&dir){
    std::error_code ec;
    auto until=Clock::now()+500ms;int inspected=0;
    for(fs::directory_iterator i(dir,ec),end;!ec&&i!=end&&inspected<64&&Clock::now()<until;i.increment(ec)){
        auto path=i->path();
        if(path.extension()!=L".itdb"||!validKey(path.stem().wstring()))continue;
        ++inspected;
        try{Database saved(path,false);if(saved.interrupted())return path.filename().wstring();}
        catch(...){continue;}
    }
    return {};
}
inline fs::path writeReports(const fs::path&dir,const std::vector<Row>&rows,bool share,bool partial){
    auto p=dir/(L"InstallTracker-"+guid());privateFolder(p,true);
    Export output(rows,share,partial);
    auto save=[&](const W&name,const W&content,bool bom=false){
        std::ofstream fileOut(p/name,std::ios::binary);
        if(bom)fileOut<<"\xef\xbb\xbf";
        fileOut<<utf8(content);fileOut.close();if(!fileOut)throw std::runtime_error("export");
    };
    save(L"report.html",output.page);save(L"report.json",output.document);
    int i=1;
    for(auto &[group,table]:output.tables)save(L"table-"+num(i++)+L".csv",table,true);
    return p;
}
}
