#pragma once
#include "config.hpp"
namespace it {
struct Report {
    std::vector<Row> rows;
    W reason;
    bool partial=true;
    fs::path path;
    void read(const fs::path&p){
        rows.clear();Database db(p,false);db.read(rows,reason,partial);path=p;
    }
    W overview()const{
        W detail;size_t missing=0,products=0;
        for(auto&r:rows){
            if(r.group==L"Sản phẩm")products++;
            if(r.confidence==unclear)missing++;
            if(r.group==L"Phiên"&&r.action==L"Chất lượng")detail=r.reason;
        }
        return (partial?W(L"Ghi một phần  ·  "):W(L"Đã dừng  ·  "))+reason+L"\r\n"+summary(rows)+
          L"\r\n"+num(products)+L" mục sản phẩm  ·  "+num(missing)+L" mục chưa rõ  ·  "+detail;
    }
    size_t rescan(){
        std::vector<Row> found;std::set<W> scanned;
        for(auto it=rows.rbegin();it!=rows.rend()&&found.size()<20000;++it){
            auto &r=*it;
            if(r.group==file){
                W path=r.action==L"Đổi tên"&&!r.other.empty()?r.other:r.name;
                if(!scanned.insert(path).second)continue;
                auto o=observe(path);W state=o.state;
                if(state==L"Còn tồn tại"&&((!r.identity.empty()&&o.id!=r.identity)||o.size!=r.after))state=L"Đã đổi";
                if(r.reason.starts_with(L"Dùng chung")&&o.state==L"Còn tồn tại")state=L"Có thể dùng chung";
                Row next{L"Đối chiếu",L"Quét lại",path,L"",state,unclear,L"Phát hiện ngoài phiên · "+now()};
                next.before=r.after;next.after=o.size;found.emplace_back(std::move(next));
            }
            if(r.group==L"Sản phẩm"&&r.action==L"Kiểm tra MSI"&&r.other.size()==38){
                auto state=MsiQueryProductStateW(r.other.c_str());
                found.push_back({L"Đối chiếu",L"Sản phẩm MSI",r.name,r.other,state==INSTALLSTATE_DEFAULT?L"Còn đăng ký":
                    state==INSTALLSTATE_UNKNOWN?L"Không còn đăng ký":L"Chưa xác minh",unclear,L"Phát hiện ngoài phiên · "+now()});
            }
        }
        if(rows.size()+found.size()>95000)throw std::runtime_error("limit");
        rows.insert(rows.end(),found.begin(),found.end());return found.size();
    }
};
struct Control {
    std::atomic<bool> stop{false},hold{false},busy{false};
    std::atomic<unsigned> extra{0},minutes{60};
    W compareFile;
    std::atomic<U> maxBytes{512ull<<20};
    std::mutex m;W status;
    void say(W s){std::lock_guard guard(m);status=std::move(s);}
    W read(){std::lock_guard guard(m);return status;}
    void reset(){stop=hold=false;extra=0;minutes=60;maxBytes=512ull<<20;}
};
inline W version(){
    using Fn=LONG(WINAPI*)(OSVERSIONINFOW*);
    auto fn=reinterpret_cast<Fn>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"RtlGetVersion"));
    OSVERSIONINFOW v{};v.dwOSVersionInfoSize=sizeof(v);
    if(!fn||fn(&v))return L"Windows";
    return L"Windows "+num(v.dwMajorVersion)+L"."+num(v.dwMinorVersion)+L"."+num(v.dwBuildNumber);
}
// Shared with the high-volume installer check. Apply limits to the
// retained report and keep the raw event count separate.
struct CaptureBuffer {
    std::vector<Row>& rows;
    U procs=0,files=0,registry=0,ram=0;bool overflow=false,rootEnded=false;
    W root;
    Clock::time_point last=Clock::now();
    std::map<W,size_t> aggregate;
    std::set<W> distinct;
    U events=0;
    void append(Row r){
        ++events;
        if(overflow)return;
        if(rows.size()>=60000||ram>=48*1024*1024){overflow=true;return;}
        last=Clock::now();
        if(r.group==proc&&r.action==L"Mở"){if(root.empty())root=r.actor;procs++;}
        if(r.group==proc&&r.action==L"Thoát"&&root==r.actor)rootEnded=true;
        if(r.group==file&&distinct.insert(r.name).second)++files;
        if(r.group==reg)++registry;
        if((r.group==file&&r.action==L"Ghi")||r.group==net){
            W k=pack({r.actor,r.action,r.name,r.other,r.result});
            auto [ix,added]=aggregate.emplace(k,rows.size());
            if(!added){auto &old=rows[ix->second];old.bytes+=r.bytes;old.count++;return;}
        }else if(r.group==file&&(r.action==L"Xóa"||r.action==L"Đổi tên"))aggregate.clear();
        ram+=sizeof(r)+pack(r.fields()).size()*2;rows.emplace_back(std::move(r));
    }
};
inline void runCapture(HWND parent,Control&ctl,Report&report,Selection&input,const fs::path&dir){
    if(!plain(dir.wstring())||fs::space(dir).available<(32ull<<20))throw std::runtime_error("storage");
    report.path=dir/(guid()+L".itdb");
    Database db(report.path,true);
    auto &rows=report.rows;
    rows.push_back({L"Phiên",L"Tệp đã chọn",input.path,input.hash,input.sign,unclear,
        input.publisher+L" · "+version()+L" · InstallTracker 0.1.1 · "+now(),L"",0,input.size});
    db.save(rows,0);size_t saved=rows.size();
    ctl.say(L"Đang đọc cấu hình ban đầu…");
    std::map<W,Observation> initial;
    if(!ctl.compareFile.empty()){
        auto old=observe(ctl.compareFile);
        if(old.size>=0&&!old.id.empty())initial.emplace(lower(ctl.compareFile),old);
    }
    Snapshot before;before.capture();Package package(input.path);
    if(ctl.stop)throw std::runtime_error("cancel");
    CaptureBuffer buffer{rows};
    auto &last=buffer.last;
    auto &overflow=buffer.overflow;
    auto &rootEnded=buffer.rootEnded;
    Session s([&](Row r){buffer.append(std::move(r));});
    ctl.say(L"Đang chờ quyền quản trị cho bộ ghi và kiểm tra ba nguồn bắt buộc…");
    s.prepare();
    if(!s.network&&MessageBoxW(parent,L"Thiếu nguồn mạng. Bạn muốn tiếp tục ghi một phần?",L"InstallTracker",MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)!=IDYES)throw std::runtime_error("network");
    if(ctl.stop||!input.same())throw std::runtime_error("changed or cancelled");
    s.arm();
    auto start=Clock::now();last=start;
    s.launch(input.path,L"",[&]{return !ctl.stop&&input.same();});input.lock.reset();
    auto nextSave=start+500ms,update=start;U used=db.used();
    bool early=false;auto suggestAt=start+15s;
    Limits limits;
    while(s.active&&!limits.closing&&!overflow&&Clock::now()-start<121min){
        s.pump();
        auto t=Clock::now();
        if(t>=nextSave||rows.size()-saved>512){
            if(saved<rows.size()){db.save(rows,saved);saved=rows.size();}
            used=db.used();nextSave=t+500ms;
        }
        if(ctl.extra.exchange(0))suggestAt=t+60s;
        U elapsed=std::chrono::duration_cast<std::chrono::milliseconds>(t-start).count();
        limits.ms=U(ctl.minutes)*60000;limits.bytes=ctl.maxBytes;
        W reason=limits.stop(elapsed,used,ctl.stop);
        if(!reason.empty()){
            early=!rootEnded||t-last<15s||!ctl.stop;
            report.reason=reason;break;
        }
        if(t>=update){
            W msg=L"Đang theo dõi  ·  "+leaf(input.path)+L"  ·  "+num(elapsed/1000)+L" giây\r\n"+
                num(buffer.procs)+L" tiến trình   ·   "+num(buffer.files)+L" đường dẫn   ·   "+num(buffer.registry)+L" thao tác sổ đăng ký   ·   "+num(used/1024)+L" KiB\r\n";
            if(limits.warn(elapsed,used))msg+=L"Đã dùng ít nhất 80% hạn mức. Có thể gia hạn một lần.";
            else if(!ctl.hold&&rootEnded&&t-last>=15s&&t>=suggestAt)msg+=L"Bộ cài gốc đã thoát và yên tĩnh 15 giây. Có thể còn gói phụ. Hãy chọn thời điểm dừng.";
            else msg+=L"Dừng theo dõi vẫn để bộ cài chạy. Hạn phiên "+num(ctl.minutes)+L" phút.";
            if(!s.lossWarning.empty())msg+=L"\r\n"+s.lossWarning;
            ctl.say(msg);update=t+300ms;
        }
        Sleep(15);
    }
    ctl.say(L"Đang nhận nốt sự kiện, kiểm tra đã đóng bộ ghi và đối chiếu dữ liệu…");
    s.stop();
    if(overflow)report.reason=L"Đạt giới hạn bộ nhớ hoặc số dòng";
    if(report.reason.empty())report.reason=L"Bộ ghi kết thúc ngoài dự kiến";
    auto &m=s.stats;bool valid=m.size()==12;
    bool missing=!valid||!s.network||early||overflow||!rootEnded;
    W details=L"Không có số liệu cuối phiên";
    if(valid){
        for(int i=1;i<=6;i++)if(m[i]!=L"0")missing=true;
        if(m[8]!=L"1"||m[9]!=L"1"||m[10]!=L"0"||m[11]!=L"1")missing=true;
        details=L"Mất sự kiện "+m[1]+L", mất bộ đệm "+m[2]+L", tràn hàng đợi "+m[3]+L", lỗi đọc "+m[4]+L", chưa ghép "+m[5]+L", cắt nhánh "+m[6]+L", loại nội bộ "+m[7]+L".";
        if(m[8]!=L"1")details+=L" Không xác minh được tiến trình gốc.";
        if(m[9]!=L"1")details+=L" Chưa xác minh đã tắt ETW.";
    }
    if(!s.network)details+=L" Thiếu nguồn mạng.";
    details+=L" Một số yêu cầu ghi bị chặn trước khi Windows phát sự kiện có thể không xuất hiện.";
    rows.push_back({L"Phiên",L"Giới hạn nguồn",L"Sổ đăng ký",L"",L"Chưa xác minh đủ yêu cầu bị từ chối",unclear,
        L"Bài thử ghi vào khóa chỉ cho đọc bị Windows từ chối nhưng không có sự kiện tương ứng. Đừng suy ra mọi yêu cầu đều thành công."});
    rows.push_back({L"Phiên",L"Chất lượng",now(),s.network?L"Tiến trình, tệp, sổ đăng ký, mạng":L"Tiến trình, tệp, sổ đăng ký",report.reason,unclear,details});
    Snapshot after;after.capture();before.compare(after,rows);before.annotate(after,rows);
    package.check(rows);
    std::set<W> indirect;
    for(const auto&r:rows)if(r.group==L"Gói MSI"&&indirect.size()<12&&lower(r.name)!=lower(input.path)&&plain(r.name))indirect.insert(r.name);
    for(const auto&path:indirect)Package(path).check(rows,false);
    for(auto&r:rows)if(input.msi&&r.group==proc&&r.action==L"Thoát"&&r.actor==buffer.root&&lower(leaf(r.name))==L"msiexec.exe"){
        r.reason=L"Mã trả về Windows Installer · "+msiResult(std::stoul(r.result));
    }
    if(!before.gaps.empty()||!after.gaps.empty())missing=true;
    reconcile(rows,initial);
    report.partial=missing;db.save(rows,0,true,missing,report.reason);
}
}
