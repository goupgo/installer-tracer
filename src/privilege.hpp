#pragma once
#include "win.hpp"
#include <shlobj.h>
#include <shlguid.h>
#include <shldisp.h>
#include <exdisp.h>
#include <servprov.h>
#include <wrl/client.h>
#pragma comment(lib,"oleaut32.lib")

namespace it {
namespace desktop_rights {
inline constexpr wchar_t marker[]=L"--it-user";
struct Value {
    VARIANT v{};
    Value()=default;
    explicit Value(const W&text){
        v.vt=VT_BSTR;v.bstrVal=SysAllocStringLen(text.data(),UINT(text.size()));
    }
    Value(const Value&)=delete;
    ~Value(){VariantClear(&v);}
};
inline bool isElevated(bool&active){
    HANDLE raw=nullptr;
    if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&raw))return false;
    Handle token(raw);
    TOKEN_ELEVATION info{};DWORD bytes=0;
    if(!GetTokenInformation(token.h,TokenElevation,&info,sizeof(info),&bytes))return false;
    active=info.TokenIsElevated!=0||IsUserAnAdmin()!=FALSE;
    return true;
}
inline bool fileArgument(const W&path){
    if(path.size()<4||path.size()>32000||!iswalpha(path[0])||path[1]!=L':'||path[2]!=L'\\'||
       path.find(L':',2)!=W::npos||path.find_first_of(L"\"\r\n")!=W::npos||path.find(L'\0')!=W::npos)return false;
    W ext=lower(fs::path(path).extension().wstring());
    return ext==L".exe"||ext==L".msi";
}
inline HRESULT verify(HRESULT hr){return FAILED(hr)?hr:E_NOINTERFACE;}

// Obtain the desktop user's own Explorer automation object, including when
// a different administrator supplied credentials. Never copy or modify tokens.
inline HRESULT shell(Microsoft::WRL::ComPtr<IShellDispatch2>&target){
    using Microsoft::WRL::ComPtr;
    ComPtr<IShellWindows> windows;
    HRESULT hr=CoCreateInstance(CLSID_ShellWindows,nullptr,CLSCTX_LOCAL_SERVER,IID_PPV_ARGS(windows.GetAddressOf()));
    if(FAILED(hr)||!windows)return verify(hr);
    ComPtr<IDispatch> desktop;
    VARIANT place{},root{};place.vt=VT_I4;place.lVal=CSIDL_DESKTOP;
    long hwnd=0;
    hr=windows->FindWindowSW(&place,&root,SWC_DESKTOP,&hwnd,SWFO_NEEDDISPATCH,desktop.GetAddressOf());
    if(FAILED(hr)||!desktop)return verify(hr);
    ComPtr<IServiceProvider> services;
    hr=desktop.As(&services);
    if(FAILED(hr)||!services)return verify(hr);
    ComPtr<IShellBrowser> browser;
    hr=services->QueryService(SID_STopLevelBrowser,IID_PPV_ARGS(browser.GetAddressOf()));
    if(FAILED(hr)||!browser)return verify(hr);
    ComPtr<IShellView> current;
    hr=browser->QueryActiveShellView(current.GetAddressOf());
    if(FAILED(hr)||!current)return verify(hr);
    ComPtr<IDispatch> background,app;
    hr=current->GetItemObject(SVGIO_BACKGROUND,IID_PPV_ARGS(background.GetAddressOf()));
    if(FAILED(hr)||!background)return verify(hr);
    ComPtr<IShellFolderViewDual> view;
    hr=background.As(&view);
    if(FAILED(hr)||!view)return verify(hr);
    hr=view->get_Application(app.GetAddressOf());
    if(FAILED(hr)||!app)return verify(hr);
    return app.As(&target);
}
}

// Called only for InstallTracker itself. The shell does not receive an
// arbitrary command to execute, and the picker never runs with admin rights.
inline HRESULT openFromDesktop(const W&program,const W&args){
    using namespace desktop_rights;
    if(!fileArgument(program)||!lower(program).ends_with(L".exe"))return E_INVALIDARG;
    Microsoft::WRL::ComPtr<IShellDispatch2> target;
    HRESULT hr=shell(target);
    if(FAILED(hr)||!target)return verify(hr);
    Value path(program),params(args),dir(fs::path(program).parent_path().wstring()),verb(L"open");
    if(!path.v.bstrVal||!params.v.bstrVal||!dir.v.bstrVal||!verb.v.bstrVal)return E_OUTOFMEMORY;
    VARIANT show{};show.vt=VT_I4;show.lVal=SW_SHOWNORMAL;
    return target->ShellExecute(path.v.bstrVal,params.v,dir.v,verb.v,show);
}

namespace desktop_rights {
enum class Launch {Run,Forward,Refuse,Invalid};
inline Launch route(bool elevated,bool forwarded,int fileCount){
    if(fileCount<0||fileCount>1)return Launch::Invalid;
    if(!elevated)return Launch::Run;
    return forwarded?Launch::Refuse:Launch::Forward;
}
}
// Run after dispatching the dedicated --collect and --probe roles, before
// opening any UI, history, HKCU data, or single-instance mutex. A relaunch
// marker prevents repeated prompts when Explorer itself runs elevated.
inline int desktopEntry(int&argc,wchar_t**&argv){
    using namespace desktop_rights;
    bool elevated=true;
    auto fail=[](PCWSTR msg){MessageBoxW(nullptr,msg,L"InstallTracker",MB_OK|MB_ICONWARNING);return 3;};
    if(!isElevated(elevated))return fail(L"Không xác minh được quyền của cửa sổ. Hãy mở lại từ Trình khám phá tệp.");
    bool marked=argc>1&&W(argv[1])==marker;
    int files=argc-1-int(marked);
    auto mode=route(elevated,marked,files);
    if(mode==Launch::Invalid)return fail(L"Chỉ nhận một tệp EXE hoặc MSI.");
    if(mode==Launch::Refuse)return fail(L"Windows vẫn mở cửa sổ với quyền quản trị. Hãy dùng tài khoản thông thường. Chương trình đã dừng để tránh truyền quyền cho bộ cài.");
    if(mode==Launch::Run){
        if(marked){
            if(files&&!fileArgument(argv[2]))return fail(L"Đường dẫn chuyển tiếp không hợp lệ. Hãy chọn lại tệp trong ứng dụng.");
            argv[1]=argv[2];argv[--argc]=nullptr;
        }
        return -1;
    }
    W args=marker;
    if(files){
        W path=fs::absolute(argv[1]).wstring();
        if(!fileArgument(path))return fail(L"Chỉ chuyển được đường dẫn EXE hoặc MSI trên máy. Hãy mở InstallTracker rồi chọn tệp.");
        args+=L" "+q(path);
    }
    if(openFromDesktop(exe(),args)!=S_OK)return fail(L"Không mở được giao diện qua Trình khám phá tệp. Hãy mở InstallTracker bằng cách nhấp đúp. Khi bắt đầu ghi, Windows sẽ hỏi quyền cho bộ ghi.");
    return 0;
}
}
