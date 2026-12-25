#pragma once
namespace it {
// Only the preference is stored in HKCU. No paths for packages or individual
// sessions, and no automatic launch or file association on startup.
inline constexpr wchar_t historySettings[]=L"Software\\InstallTracker\\Desktop";
inline fs::path savedFolder(bool&fallback){
    W raw=Key(HKEY_CURRENT_USER,historySettings).stringValue(L"HistoryFolder");
    fallback=false;
    if(!raw.empty()){
        std::error_code ec;
        fs::path path(raw);
        if(path.filename()==L"InstallTracker"&&plain(raw)&&fs::is_directory(path,ec))return path;
        fallback=true;
    }
    return home();
}
inline void chooseFolder(const fs::path&dir){
    if(dir.filename()!=L"InstallTracker"||!plain(dir.wstring()))throw std::runtime_error("folder");
    privateFolder(dir,false);
    putString(HKEY_CURRENT_USER,historySettings,L"HistoryFolder",dir==home()?L"":dir.wstring());
}
inline W readableBytes(U bytes){
    if(bytes<1024)return num(bytes)+L" B";
    const bool large=bytes>=(1ull<<30),medium=bytes>=(1ull<<20);
    U unit=large?1ull<<30:medium?1ull<<20:1024;
    return num(bytes/unit)+L","+num((bytes%unit)*10/unit)+(large?L" GiB":medium?L" MiB":L" KiB");
}
struct Recent {
    fs::path path;
    W app,time,state,size;
    bool interrupted=false;
};
inline std::vector<W> indexField(Database&db,Database::Statement&s){
    if(db.a.step(s.p)!=100)throw std::runtime_error("empty");
    auto n=db.a.bytes(s.p,0);
    auto ptr=db.a.blob(s.p,0);
    if(!ptr||n<2||n>120000||n%2)throw std::runtime_error("length");
    W payload(n/2,0);memcpy(payload.data(),ptr,n);
    return unpack(payload);
}
inline Recent describeRecent(const fs::path&path,U size){
    if(!plain(path.wstring())||!validKey(path.stem().wstring())||path.extension()!=L".itdb")throw std::runtime_error("path");
    Database db(path,false);
    Database::Statement query(db.db,"SELECT item FROM history WHERE n IN (0,1) ORDER BY n LIMIT 2");
    auto meta=indexField(db,query);
    if(meta.size()!=4||meta[0]!=L"InstallTracker/1"||meta[1]!=path.stem().wstring())throw std::runtime_error("header");
    Recent out{path,L"Phiên cục bộ",L"—",meta[3]==L"0"?L"Đã lưu":L"Ghi một phần",readableBytes(size),meta[2]==L"Đang ghi"};
    if(out.interrupted)out.state=L"Gián đoạn";
    try{
        auto row=Row::decode(indexField(db,query));
        if(row.group==L"Phiên"&&row.action==L"Tệp đã chọn"){
            out.app=leaf(row.name);
            if(row.reason.size()>=23&&row.reason.ends_with(L" UTC")){
                W stamp=row.reason.substr(row.reason.size()-23);
                SYSTEMTIME utc{},local{};
                if(swscanf_s(stamp.c_str(),L"%hu-%hu-%hu %hu:%hu:%hu",&utc.wYear,&utc.wMonth,&utc.wDay,
                   &utc.wHour,&utc.wMinute,&utc.wSecond)==6&&SystemTimeToTzSpecificLocalTime(nullptr,&utc,&local)){
                    wchar_t str[48]{};
                    swprintf_s(str,L"%02u/%02u/%04u   %02u:%02u:%02u",local.wDay,local.wMonth,local.wYear,
                        local.wHour,local.wMinute,local.wSecond);
                    out.time=str;
                }
            }
        }
    }catch(...){if(!out.interrupted)throw;}
    return out;
}
inline std::vector<Recent> recentIndex(const fs::path&dir,W&interrupted,bool&limited){
    // Reopening the application should not load entire multi-megabyte
    // captures. List at most 64 headers, never scanning subdirectories.
    std::vector<Recent> result;std::error_code ec;interrupted.clear();limited=false;
    std::vector<std::pair<fs::file_time_type,fs::path>> entries;
    auto until=Clock::now()+500ms;
    size_t checked=0;
    for(fs::directory_iterator i(dir,ec),end;!ec&&i!=end;i.increment(ec)){
        if(++checked>2048||Clock::now()>=until){limited=true;break;}
        auto path=i->path();
        if(path.extension()!=L".itdb"||!validKey(path.stem().wstring())||!plain(path.wstring()))continue;
        auto when=i->last_write_time(ec);if(!ec)entries.emplace_back(when,path);
    }
    if(ec)limited=true;
    std::sort(entries.rbegin(),entries.rend());
    checked=0;
    for(auto&entry:entries){
        if(++checked>64||Clock::now()>=until){limited=true;break;}
        try{
            auto rec=describeRecent(entry.second,fs::file_size(entry.second));
            if(rec.interrupted&&interrupted.empty())interrupted=rec.path.filename().wstring();
            result.emplace_back(std::move(rec));
        }catch(...){limited=true;}
    }
    return result;
}
}
