#pragma once
#include <winioctl.h>
#include <tlhelp32.h>
namespace it::migration {
struct Problem {W message;};
inline void require(bool good,const W&what){if(!good)throw Problem{what};}
inline void offline(){
    Handle snap(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0));
    PROCESSENTRY32W e{};e.dwSize=sizeof(e);
    require(snap&&Process32FirstW(snap.h,&e),L"Không đọc được danh sách tiến trình.");
    do{
        W name=lower(e.szExeFile);
        if(name==L"discord.exe"||name==L"discordsetup.exe"||name==L"discordsystemhelper.exe"||name==L"update.exe")
            throw Problem{L"Đang có "+name+L". Hãy thoát Discord từ khay hệ thống và chờ quá trình cập nhật kết thúc. Công cụ không đóng ứng dụng."};
    }while(Process32NextW(snap.h,&e));
}
inline bool suitable(const fs::path&p){
    wchar_t format[64]{};
    return localPath(p.wstring())&&GetDriveTypeW(p.root_path().c_str())==DRIVE_FIXED&&
        GetVolumeInformationW(p.root_path().c_str(),nullptr,0,nullptr,nullptr,nullptr,format,64)&&!_wcsicmp(format,L"NTFS");
}
inline bool contains(const fs::path&base,const fs::path&other){
    auto a=lower(base.lexically_normal().wstring()),b=lower(other.lexically_normal().wstring());
    if(!a.ends_with(L"\\"))a+=L"\\";
    if(!b.ends_with(L"\\"))b+=L"\\";
    return b.starts_with(a);
}
inline W directoryId(const fs::path&p,bool raw=false){
    Handle h(CreateFileW(p.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
        nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|(raw?FILE_FLAG_OPEN_REPARSE_POINT:0),nullptr));
    return h?identity(h.h):W();
}
inline void junction(const fs::path&link,const fs::path&to){
    require(suitable(link)&&suitable(to)&&plain(to.wstring())&&plain(link.parent_path().wstring())&&
        fs::is_directory(to)&&!contains(link,to)&&!contains(to,link)&&to.wstring().size()<245,L"Đường dẫn điểm nối không hợp lệ.");
    privateFolder(link,true);
    try{
        W text=to.wstring(),nt=L"\\??\\"+text;
        struct Mount {DWORD tag;WORD length,reserved,subOffset,subLength,printOffset,printLength;wchar_t data[540];} m{};
        m.tag=IO_REPARSE_TAG_MOUNT_POINT;m.subLength=WORD(nt.size()*2);m.printOffset=m.subLength+2;
        m.printLength=WORD(text.size()*2);m.length=8+m.printOffset+m.printLength+2;
        memcpy(m.data,nt.data(),m.subLength);
        memcpy(m.data+nt.size()+1,text.data(),m.printLength);
        Handle h(CreateFileW(link.c_str(),GENERIC_WRITE,0,nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
        DWORD bytes=0;
        require(h&&DeviceIoControl(h.h,FSCTL_SET_REPARSE_POINT,&m,m.length+8,nullptr,0,&bytes,nullptr),L"Windows không cho tạo điểm nối.");
        h.reset();
        require(fs::equivalent(link,to),L"Không xác minh được điểm nối.");
    }catch(...){RemoveDirectoryW(link.c_str());throw;}
}
inline bool hasDirectoryJunction(const fs::path&src){
    WIN32_FIND_DATAW data{};HANDLE h=FindFirstFileW(src.c_str(),&data);
    if(h==INVALID_HANDLE_VALUE)return false;
    FindClose(h);return (data.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)&&data.dwReserved0==IO_REPARSE_TAG_MOUNT_POINT;
}
inline fs::path actual(const fs::path&src){
    Handle h(CreateFileW(src.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                      nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS,nullptr));
    W s(4096,0);DWORD n=h?GetFinalPathNameByHandleW(h.h,s.data(),DWORD(s.size()),FILE_NAME_NORMALIZED):0;
    require(n&&n<s.size()&&s.starts_with(L"\\\\?\\"),L"Ổ đích chưa sẵn sàng hoặc liên kết hỏng.");
    s.resize(n);return s.substr(4);
}
struct Inventory {
    std::map<W,W> entries;
    U bytes=0;
};
using Progress=std::function<void(const W&,U)>;
inline Inventory inventory(const fs::path&base,const fs::path&dest,const Progress&progress){
    require(plain(base.wstring())&&fs::is_directory(base),L"Không thể đọc thư mục gốc.");
    Inventory set;
    for(const auto&e:fs::recursive_directory_iterator(base)){
        auto path=e.path();auto relative=path.lexically_relative(base);
        auto a=GetFileAttributesW(path.c_str());
        require(set.entries.size()<100000&&relative.native().size()<250&&a!=INVALID_FILE_ATTRIBUTES&&
            !(a&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_ENCRYPTED))&&plain(path.wstring()),
            L"Phát hiện liên kết, tệp ngoại tuyến, mã hóa hoặc vượt giới hạn. Đã dừng.");
        if(progress&&set.entries.size()%24==0)progress(base.filename().wstring(),set.entries.size());
        fs::path out=dest/relative;
        if(!dest.empty())require(plain(out.wstring())&&!fs::exists(out),L"Đích đã thay đổi.");
        W digest=L"dir";
        if(e.is_directory()){
            if(!dest.empty())require(fs::create_directory(out),L"Không tạo được thư mục.");
        }else{
            auto handle=verifiedOpen(path);
            require(bool(handle)&&e.is_regular_file(),L"Tệp đang được dùng hoặc có nhiều liên kết. Hãy đóng Discord.");
            U size=fs::file_size(path);
            require(size<=(16ull<<30)-set.bytes,L"Vượt giới hạn 16 GiB mỗi thư mục.");
            set.bytes+=size;digest=sha256(handle.h);
            if(!dest.empty())require(CopyFileW(path.c_str(),out.c_str(),TRUE)!=0,L"Lỗi sao chép. Bản gốc vẫn được giữ.");
        }
        set.entries.emplace(relative.wstring(),digest);
    }
    return set;
}
struct Plan {
    fs::path src,dest,origin,stage,saved;
    W id,originId;
    bool undo=false;
};
inline Plan plan(const fs::path&src,const fs::path&parent,const W&tag){
    Plan p;p.src=src;p.undo=hasDirectoryJunction(src);
    require(suitable(src)&&plain(src.parent_path().wstring())&&fs::is_directory(src),L"Không có thư mục Discord hợp lệ trên ổ NTFS.");
    p.id=directoryId(src,true);require(!p.id.empty(),L"Không nhận diện được thư mục Discord.");
    p.origin=p.undo?actual(src):src;
    require(plain(p.origin.wstring())&&suitable(p.origin),L"Thư mục chứa liên kết lồng nhau hoặc đã ngoại tuyến.");
    p.originId=directoryId(p.origin);
    require(!p.originId.empty(),L"Không xác nhận được thư mục nguồn.");
    if(p.undo){
        require(p.origin.filename()==tag&&!contains(src,p.origin)&&!contains(p.origin,src),L"Đây không phải đích chuyển được hỗ trợ.");
        p.dest=src.parent_path()/(L"IT-Restore-"+guid());
        p.stage=p.dest;
    }else{
        require(suitable(parent)&&plain(parent.wstring())&&fs::is_directory(parent)&&!contains(src,parent),
                L"Chọn một thư mục có sẵn trên ổ NTFS nội bộ, bên ngoài thư mục Discord.");
        auto resolved=actual(parent);
        for(fs::path cursor=resolved;;cursor=cursor.parent_path()){
            auto id=directoryId(cursor);
            require(!id.empty()&&id!=p.originId&&id!=directoryId(known(FOLDERID_LocalAppData)/L"Discord")&&
                id!=directoryId(known(FOLDERID_RoamingAppData)/L"discord"),L"Đích nằm trong thư mục nguồn hoặc không đọc được.");
            if(cursor==cursor.root_path())break;
        }
        p.dest=resolved/tag;
        require(!fs::exists(p.dest)&&plain(p.dest.wstring()),L"Đích đã tồn tại. Chọn thư mục cha khác để tránh ghi đè.");
        p.stage=src.parent_path()/(L"IT-Link-"+guid());
    }
    p.saved=src.parent_path()/(L"Discord-"+W(p.undo?L"Link-":L"Backup-")+guid());
    return p;
}
inline void execute(const Plan&p,const Progress&progress={}){
    offline();
    require(directoryId(p.src,true)==p.id&&!fs::exists(p.dest)&&plain(p.dest.wstring()),L"Nguồn hoặc đích đã thay đổi.");
    privateFolder(p.dest,true);
    auto destId=directoryId(p.dest,true);
    require(!destId.empty()&&p.originId==directoryId(p.src)&&p.originId==directoryId(p.origin),L"Đường dẫn đã thay đổi.");
    auto copy=inventory(p.origin,p.dest,progress);
    require(!copy.entries.empty()&&inventory(p.dest,{},progress).entries==copy.entries,L"Bản sao không khớp hoặc rỗng. Giữ nguyên bản gốc.");
    if(!p.undo)junction(p.stage,p.dest);
    auto staged=directoryId(p.stage,true);
    try{
        offline();
        require(!staged.empty()&&directoryId(p.src,true)==p.id&&directoryId(p.src)==p.originId&&directoryId(p.origin)==p.originId&&
            inventory(p.origin,{},progress).entries==copy.entries,L"Nguồn đã thay đổi trong lúc sao chép.");
        require(directoryId(p.dest,true)==destId&&inventory(p.dest,{},progress).entries==copy.entries&&
            directoryId(p.stage,true)==staged&&directoryId(p.stage)==destId,L"Đích mới đã thay đổi.");
        offline();
        require(MoveFileW(p.src.c_str(),p.saved.c_str())!=0,L"Không đổi được tên thư mục gốc. Đóng Discord rồi thử lại.");
        try{
            require(directoryId(p.saved,true)==p.id&&directoryId(p.stage,true)==staged&&
                MoveFileW(p.stage.c_str(),p.src.c_str())!=0,L"Không kích hoạt được đích mới.");
            require(directoryId(p.src,true)==staged&&hasDirectoryJunction(p.src)!=p.undo&&
                (p.undo||fs::equivalent(p.src,p.dest)),L"Không xác minh được vị trí sau khi chuyển.");
        }catch(...){
            if(directoryId(p.src,true)==staged)MoveFileW(p.src.c_str(),p.stage.c_str());
            if(!MoveFileW(p.saved.c_str(),p.src.c_str()))throw Problem{L"Không thể tự khôi phục tên. Đóng Discord và kiểm tra "+p.saved.wstring()+L" trước khi mở lại."};
            throw;
        }
        if(p.undo&&hasDirectoryJunction(p.saved)&&directoryId(p.saved,true)==p.id)RemoveDirectoryW(p.saved.c_str());
    }catch(...){if(!p.undo&&hasDirectoryJunction(p.stage)&&directoryId(p.stage,true)==staged)RemoveDirectoryW(p.stage.c_str());throw;}
}
}
namespace it {
inline void relocate(HWND owner){
    using namespace migration;
    fs::path attempted;
    try{
        TASKDIALOG_BUTTON choices[]={
            {101,L"Chương trình và bộ cập nhật\\n%LocalAppData%\\\\Discord"},
            {102,L"Dữ liệu tài khoản và bộ nhớ đệm\\n%AppData%\\\\discord"}
        };
        TASKDIALOGCONFIG t{sizeof(t)};
        t.hwndParent=owner;t.dwFlags=TDF_USE_COMMAND_LINKS|TDF_ALLOW_DIALOG_CANCELLATION;
        t.pszWindowTitle=L"InstallTracker  ·  Thử nghiệm";t.pszMainInstruction=L"Chọn phần Discord cần chuyển";
        t.pszContent=L"Thoát Discord từ khay hệ thống và chờ cập nhật kết thúc. Chọn lại phần đã chuyển để chép dữ liệu mới nhất về vị trí ban đầu.";
        t.dwCommonButtons=TDCBF_CANCEL_BUTTON;t.pButtons=choices;t.cButtons=2;t.nDefaultButton=IDCANCEL;
        int which=0;
        require(SUCCEEDED(TaskDialogIndirect(&t,&which,nullptr,nullptr)),L"Không mở được hộp chọn thư mục.");
        if(which!=101&&which!=102)return;
        offline();
        bool local=which==101;
        auto src=known(local?FOLDERID_LocalAppData:FOLDERID_RoamingAppData)/(local?L"Discord":L"discord");
        fs::path parent;
        if(!hasDirectoryJunction(src)){
            parent=dialog(owner,true);if(parent.empty())return;
            require(!contains(known(FOLDERID_LocalAppData)/L"Discord",parent)&&!contains(known(FOLDERID_RoamingAppData)/L"discord",parent),
                    L"Chọn đích bên ngoài cả hai thư mục Discord.");
        }
        auto p=plan(src,parent,local?L"Discord-Application":L"Discord-UserData");
        W note=p.undo?L"Chép dữ liệu hiện tại về vị trí ban đầu. Giữ nguyên bản trên ổ đích.":L"Windows sẽ dùng điểm nối để mở dữ liệu trên ổ mới. Sau khi chuyển, bản cũ vẫn chiếm dung lượng. Chỉ dọn bản sao khi đã kiểm tra Discord. Cập nhật Discord có thể thay đổi điểm nối.";
        if(!confirm(owner,note+L"\r\n\r\nTừ  ·  "+p.origin.wstring()+L"\r\nĐến  ·  "+(p.undo?p.src:p.dest).wstring()+L"\r\nBản giữ lại  ·  "+(p.undo?p.origin:p.saved).wstring()+L"\r\n\r\nChỉ dùng ổ nội bộ riêng tư, luôn trực tuyến. Tiếp tục?"))return;
        attempted=p.dest;
        struct Busy {
            IProgressDialog *dlg=nullptr;
            ~Busy(){if(dlg){dlg->StopProgressDialog();dlg->Release();}}
        };
        {
            Busy progress;
            if(SUCCEEDED(CoCreateInstance(CLSID_ProgressDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&progress.dlg)))){
                progress.dlg->SetTitle(L"Discord · Sao chép và xác minh");
                progress.dlg->StartProgressDialog(owner,nullptr,PROGDLG_MODAL|PROGDLG_NOPROGRESSBAR,nullptr);
            }
            execute(p,[&](const W&folder,U count){
                if(progress.dlg){
                    progress.dlg->SetLine(1,(folder+L" · "+num(count)+L" mục").c_str(),TRUE,nullptr);
                    require(!progress.dlg->HasUserCancelled(),L"Đã hủy trước khi chuyển.");
                }
            });
        }
        tell(owner,L"Đã kiểm tra bản sao và chuyển vị trí. Mở lại Discord để kiểm tra.\r\nBản giữ lại  ·  "+(p.undo?p.origin:p.saved).wstring());
    }catch(const Problem&e){
        tell(owner,e.message+(attempted.empty()?W():L"\r\nKiểm tra bản sao có thể còn tại "+attempted.wstring()),MB_ICONWARNING);
    }catch(...){tell(owner,L"Không hoàn tất được. Kiểm tra dung lượng, quyền và tệp đang dùng. Không xóa bản gốc.\r\n"+attempted.wstring(),MB_ICONWARNING);}
}
}
