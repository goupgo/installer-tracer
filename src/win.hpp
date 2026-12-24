#pragma once
#ifndef UNICODE
#define UNICODE
#define _UNICODE
#endif
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <shellapi.h>
#include <sddl.h>
#include <objbase.h>
#include <evntrace.h>
#include <evntcons.h>
#include <tdh.h>
#include <bcrypt.h>
#include <atomic>
#include <thread>
#include <mutex>
#include <memory>
#include <filesystem>
#include <fstream>
#include "model.hpp"
#pragma comment(lib,"advapi32")
#pragma comment(lib,"tdh")
#pragma comment(lib,"ws2_32")
#pragma comment(lib,"bcrypt")
#pragma comment(lib,"shell32")
#pragma comment(lib,"ole32")
#pragma comment(lib,"user32")
#pragma comment(lib,"uuid")
namespace it {
inline bool validKey(const W&s){return s.size()==36&&s.find_first_not_of(L"abcdefABCDEF0123456789-")==W::npos;}
namespace fs=std::filesystem;
struct Handle {
    HANDLE h=nullptr;
    Handle()=default;
    explicit Handle(HANDLE p):h(p){}
    Handle(const Handle&)=delete;
    Handle(Handle&&o)noexcept:h(std::exchange(o.h,nullptr)){}
    Handle& operator=(Handle&&o)noexcept{if(this!=&o){reset();h=std::exchange(o.h,nullptr);}return *this;}
    ~Handle(){reset();}
    void reset(){if(*this)CloseHandle(h);h=nullptr;}
    explicit operator bool()const{return h && h!=INVALID_HANDLE_VALUE;}
};
inline W guid(){
    GUID id{};wchar_t b[40]{};
    if(FAILED(CoCreateGuid(&id))||!StringFromGUID2(id,b,40))throw std::runtime_error("GUID");
    return W(b+1,36);
}
inline W exe(){
    W s(32768,0);DWORD n=GetModuleFileNameW(nullptr,s.data(),DWORD(s.size()));
    if(!n||n>=s.size())throw std::runtime_error("path");s.resize(n);return s;
}
inline W q(const W&s){return L"\""+s+L"\"";}
inline U birthOf(HANDLE h){
    FILETIME a{},b{},c{},d{};
    return GetProcessTimes(h,&a,&b,&c,&d)?(U(a.dwHighDateTime)<<32)|a.dwLowDateTime:0;
}
inline U ticks(){LARGE_INTEGER i;QueryPerformanceCounter(&i);return i.QuadPart;}
inline U freq(){LARGE_INTEGER i;QueryPerformanceFrequency(&i);return i.QuadPart;}
inline W nativePath(const W&name){
    if(name.starts_with(L"\\??\\"))return name.substr(4);
    if(!name.starts_with(L"\\Device\\"))return name;
    static const auto drives=[]{
        std::vector<std::pair<W,W>> drives;
        for(wchar_t c=L'A';c<=L'Z';++c){
            wchar_t dev[4096]{};W drive=W(1,c)+L":";
            if(QueryDosDeviceW(drive.c_str(),dev,4096))drives.emplace_back(W(dev)+L"\\",drive+L"\\");
        }
        return drives;
    }();
    for(auto &[dev,dir]:drives)if(name.starts_with(dev))return dir+name.substr(dev.size());
    return name;
}
inline bool peer(DWORD pid){
    DWORD x=0,y=0;
    if(!ProcessIdToSessionId(pid,&x)||!ProcessIdToSessionId(GetCurrentProcessId(),&y)||x!=y)return false;
    Handle p(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid));W name(32768,0);DWORD n=DWORD(name.size());
    if(!p||!QueryFullProcessImageNameW(p.h,0,name.data(),&n))return false;
    name.resize(n);std::error_code ec;return fs::equivalent(exe(),name,ec)&&!ec;
}
inline W pipeName(const W&key){return L"\\\\.\\pipe\\InstallTracker."+key;}
inline Handle server(const W&key){
    PSECURITY_DESCRIPTOR sd=nullptr;
    if(!ConvertStringSecurityDescriptorToSecurityDescriptorW(
        L"D:P(A;;GA;;;OW)(A;;GA;;;BA)",SDDL_REVISION_1,&sd,nullptr))return {};
    SECURITY_ATTRIBUTES sa{sizeof(sa),sd,FALSE};
    Handle h(CreateNamedPipeW(pipeName(key).c_str(),PIPE_ACCESS_DUPLEX|FILE_FLAG_FIRST_PIPE_INSTANCE,
        PIPE_TYPE_MESSAGE|PIPE_READMODE_MESSAGE|PIPE_NOWAIT|PIPE_REJECT_REMOTE_CLIENTS,1,65536,1<<20,0,&sa));
    LocalFree(sd);return h;
}
using Message=std::vector<W>;
inline W pack(const Message&m){
    W s;
    for(const auto &v:m){
        if(v.size()>60000)throw std::runtime_error("oversize");
        s.push_back(wchar_t(v.size()));s+=v;
    }
    return s;
}
inline Message unpack(const W&s){
    Message m;
    for(size_t i=0;i<s.size();){
        auto n=size_t(s[i++]);if(i+n>s.size()||m.size()>=24)throw std::runtime_error("packet");
        m.emplace_back(s.substr(i,n));i+=n;
    }
    if(m.empty())throw std::runtime_error("packet");
    return m;
}
inline bool sendMsg(HANDLE pipe,const Message&m,int wait=2000){
    W s=pack(m);if(s.size()>60000)return false;
    auto until=Clock::now()+std::chrono::milliseconds(wait);
    do{
        DWORD n=0;
        if(WriteFile(pipe,s.data(),DWORD(s.size()*2),&n,nullptr)){
            if(n==s.size()*2)return true;
            if(n!=0)return false;
        }else if(GetLastError()!=ERROR_NO_DATA && GetLastError()!=ERROR_PIPE_BUSY)return false;
        Sleep(2);
    }while(Clock::now()<until);
    return false;
}
inline int readMsg(HANDLE pipe,Message &msg){
    DWORD n=0;
    if(!PeekNamedPipe(pipe,nullptr,0,nullptr,nullptr,&n))return -1;
    if(!n)return 0;
    if(n%2||n>120000)return -1;
    W s(n/2,0);DWORD got=0;
    if(!ReadFile(pipe,s.data(),n,&got,nullptr)||got!=n)return -1;
    msg=unpack(s);return 1;
}
inline Handle startExe(const W&path,const W&params,bool elevated=false,int show=SW_SHOWNORMAL){
    SHELLEXECUTEINFOW x{sizeof(x)};
    W dir=fs::path(path).parent_path().wstring();
    x.fMask=SEE_MASK_NOCLOSEPROCESS|SEE_MASK_NOASYNC|SEE_MASK_FLAG_NO_UI;
    x.lpFile=path.c_str();x.lpDirectory=dir.c_str();x.lpParameters=params.empty()?nullptr:params.c_str();
    x.lpVerb=elevated?L"runas":nullptr;x.nShow=show;
    if(!ShellExecuteExW(&x))throw std::runtime_error("ShellExecute "+std::to_string(GetLastError()));
    return Handle(x.hProcess);
}
inline int probe(const W&key){
    W name=L"IT-Probe-"+key;
    wchar_t path[32768]{};
    if(!GetTempPathW(32768,path))return 2;
    Handle f(CreateFileW((W(path)+name).c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,
        FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,nullptr));
    if(!f)return 3;
    DWORD wrote=0;if(!WriteFile(f.h,"X",1,&wrote,nullptr))return 4;
    HKEY h=nullptr;DWORD created=0;
    W sub=L"Software\\"+name;
    if(RegCreateKeyExW(HKEY_CURRENT_USER,sub.c_str(),0,nullptr,REG_OPTION_VOLATILE,KEY_SET_VALUE,nullptr,&h,&created))return 5;
    bool good=created==REG_CREATED_NEW_KEY && !RegSetValueExW(h,name.c_str(),0,REG_DWORD,(BYTE*)&created,4);
    RegCloseKey(h);
    if(created==REG_CREATED_NEW_KEY)RegDeleteKeyW(HKEY_CURRENT_USER,sub.c_str());
    return good?0:6;
}
}
