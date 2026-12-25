// Native user-facing launcher. Only the fixed bundled MSI is eligible.
#include "../src/inspect.hpp"
#include <sddl.h>
#include <commctrl.h>
#pragma comment(lib,"comctl32")
#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
using namespace it;
struct Stage {
    fs::path directory,file;
    ~Stage(){
        if(!file.empty())DeleteFileW(file.c_str());
        if(!directory.empty())RemoveDirectoryW(directory.c_str());
    }
};
static int runSetup(HINSTANCE instance,bool quiet){
    PWSTR buffer=nullptr;
    if(FAILED(SHGetKnownFolderPath(FOLDERID_ProgramFilesX64,0,nullptr,&buffer)))return ERROR_PATH_NOT_FOUND;
    fs::path folder(buffer);CoTaskMemFree(buffer);
    if(!plain(folder.wstring())||!plain((folder/L"InstallTracker").wstring()))return ERROR_INVALID_NAME;
    if(!quiet){
        W body=L"Vị trí  ·  "+(folder/L"InstallTracker").wstring()+L"\n\nCài cho mọi tài khoản và thêm lối tắt vào menu Bắt đầu. Lịch sử riêng của mỗi người được giữ lại. Sau khi cài, mở InstallTracker từ menu Bắt đầu để chọn thành phần bản cũ cần giữ.\n\nĐóng InstallTracker trước khi tiếp tục. Gỡ ứng dụng qua Cài đặt Windows.";
        TASKDIALOGCONFIG t{sizeof(t)};
        t.hInstance=instance;t.pszMainIcon=MAKEINTRESOURCEW(101);t.pszWindowTitle=L"InstallTracker  ·  Bản thử nghiệm";
        t.pszMainInstruction=L"Cài đặt InstallTracker 0.3";t.pszContent=body.c_str();
        TASKDIALOG_BUTTON yes{100,L"Cài đặt"};t.dwCommonButtons=TDCBF_CANCEL_BUTTON;t.pButtons=&yes;t.cButtons=1;t.nDefaultButton=IDCANCEL;
        int pick=0;if(FAILED(TaskDialogIndirect(&t,&pick,nullptr,nullptr))||pick!=100)return ERROR_INSTALL_USEREXIT;
    }
    auto resource=FindResourceW(instance,MAKEINTRESOURCEW(201),RT_RCDATA);
    if(!resource)return ERROR_INVALID_DATA;
    auto bytes=SizeofResource(instance,resource);
    auto data=LockResource(LoadResource(instance,resource));
    if(!bytes||!data)return ERROR_INVALID_DATA;
    Stage stage;
    auto dir=folder/(L"InstallTracker-Setup-"+guid());
    PSECURITY_DESCRIPTOR sd=nullptr;
    if(!ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:P(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)",SDDL_REVISION_1,&sd,nullptr))
        return ERROR_ACCESS_DENIED;
    SECURITY_ATTRIBUTES attr{sizeof(attr),sd,FALSE};
    BOOL created=CreateDirectoryW(dir.c_str(),&attr);LocalFree(sd);
    if(!created)return ERROR_ACCESS_DENIED;
    stage.directory=dir;
    auto file=dir/L"InstallTracker.msi";
    Handle out(CreateFileW(file.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
    if(!out)return ERROR_OPEN_FAILED;
    stage.file=file;
    DWORD written=0;
    if(!WriteFile(out.h,data,bytes,&written,nullptr)||written!=bytes||!FlushFileBuffers(out.h))return ERROR_WRITE_FAULT;
    out.reset();
    MsiSetInternalUI(quiet?INSTALLUILEVEL_NONE:INSTALLUILEVEL_BASIC,nullptr);
    return MsiInstallProductW(file.c_str(),L"REBOOT=ReallySuppress");
}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,PWSTR args,int){
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    bool quiet=W(args)==L"/quiet";
    if(*args&&!quiet)return ERROR_INVALID_PARAMETER;
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    int rc=ERROR_INSTALL_FAILURE;
    try{rc=runSetup(h,quiet);}catch(...){}
    if(!quiet&&rc!=ERROR_INSTALL_USEREXIT){
        bool ok=rc==0||rc==ERROR_SUCCESS_REBOOT_REQUIRED;
        W msg=rc==0?L"Đã cài InstallTracker. Mở từ menu Bắt đầu bằng quyền người dùng thông thường.":
              ok?W(L"Đã cài. Windows yêu cầu khởi động lại để hoàn tất."):L"Không cài được. Mã Windows "+num(rc)+L". Hãy kiểm tra quyền, đóng bản đang chạy và kiểm tra dung lượng ổ đĩa.";
        MessageBoxW(nullptr,msg.c_str(),L"InstallTracker 0.3",MB_OK|(ok?MB_ICONINFORMATION:MB_ICONERROR));
    }
    CoUninitialize();return rc;
}
