#pragma once
#include "win.hpp"
#include <wincrypt.h>
#include <wintrust.h>
#include <softpub.h>
#include <msi.h>
#include <msiquery.h>
#include <shlobj.h>
#pragma comment(lib,"wintrust")
#pragma comment(lib,"crypt32")
#pragma comment(lib,"msi")
namespace it {
inline std::string utf8(const W&s){
    int n=WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),nullptr,0,nullptr,nullptr);
    std::string v(n,0);if(n)WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),v.data(),n,nullptr,nullptr);
    return v;
}
inline W now(){
    SYSTEMTIME t{};GetSystemTime(&t);
    wchar_t s[50]{};swprintf_s(s,L"%04u-%02u-%02u %02u:%02u:%02u UTC",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond);return s;
}
inline W hexOf(const BYTE*b,size_t n){
    static constexpr wchar_t hex[]=L"0123456789abcdef";W s;s.reserve(n*2);
    for(size_t i=0;i<n;i++){s+=hex[b[i]>>4];s+=hex[b[i]&15];}return s;
}
inline W sha256(HANDLE h,const std::atomic<bool>*cancel=nullptr){
    struct Hash {BCRYPT_HASH_HANDLE h{};~Hash(){if(h)BCryptDestroyHash(h);}} hash;
    if(BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE,&hash.h,nullptr,0,nullptr,0,0)<0)throw std::runtime_error("hash");
    std::vector<BYTE> buf(256*1024);DWORD n=0;BYTE out[32]{};
    LARGE_INTEGER length{},offset{};
    if(!GetFileSizeEx(h,&length)||!SetFilePointerEx(h,offset,nullptr,FILE_BEGIN))throw std::runtime_error("length");
    for(auto left=length.QuadPart;left>0;left-=n){
        if((cancel&&*cancel)||!ReadFile(h,buf.data(),DWORD(std::min<LONGLONG>(left,buf.size())),&n,nullptr)||!n||
            BCryptHashData(hash.h,buf.data(),n,0)<0)throw std::runtime_error("read");
    }
    if(BCryptFinishHash(hash.h,out,32,0)<0)throw std::runtime_error("hash");
    return hexOf(out,32);
}
inline W identity(HANDLE h){
    FILE_ID_INFO f{};if(!GetFileInformationByHandleEx(h,FileIdInfo,&f,sizeof(f)))return {};
    return num(f.VolumeSerialNumber)+L"/"+hexOf(f.FileId.Identifier,16);
}
struct Selection {
    W path,id,hash,sign,publisher;
    U size=0;bool msi=false;Handle lock;
    void verify(){
        WINTRUST_FILE_INFO f{};f.cbStruct=sizeof(f);f.pcwszFilePath=path.c_str();f.hFile=lock.h;
        WINTRUST_DATA w{};w.cbStruct=sizeof(w);w.dwUIChoice=WTD_UI_NONE;w.fdwRevocationChecks=WTD_REVOKE_WHOLECHAIN;
        w.dwUnionChoice=WTD_CHOICE_FILE;w.pFile=&f;w.dwStateAction=WTD_STATEACTION_VERIFY;
        w.dwProvFlags=WTD_CACHE_ONLY_URL_RETRIEVAL|WTD_REVOCATION_CHECK_CHAIN_EXCLUDE_ROOT;
        GUID action=WINTRUST_ACTION_GENERIC_VERIFY_V2;
        auto result=WinVerifyTrust(reinterpret_cast<HWND>(INVALID_HANDLE_VALUE),&action,&w);
        if(result==ERROR_SUCCESS)sign=L"Đã xác minh ngoại tuyến";
        else if(result==TRUST_E_NOSIGNATURE)sign=L"Chưa ký";
        else if(result==CRYPT_E_REVOCATION_OFFLINE||result==CERT_E_REVOCATION_FAILURE||result==CRYPT_E_NO_REVOCATION_CHECK)sign=L"Không đủ dữ liệu ngoại tuyến";
        else sign=L"Xác minh lỗi "+num(D(result));
        auto data=WTHelperProvDataFromStateData(w.hWVTStateData);
        if(data){
            auto signer=WTHelperGetProvSignerFromChain(data,0,FALSE,0);
            if(signer&&signer->csCertChain&&signer->pasCertChain->pCert){
                wchar_t buf[512]{};
                CertGetNameStringW(signer->pasCertChain->pCert,CERT_NAME_SIMPLE_DISPLAY_TYPE,0,nullptr,buf,512);
                publisher=buf;
            }
        }
        w.dwStateAction=WTD_STATEACTION_CLOSE;WinVerifyTrust(reinterpret_cast<HWND>(INVALID_HANDLE_VALUE),&action,&w);
        if(publisher.empty())publisher=L"Chưa rõ";
    }
    explicit Selection(const W&input,const std::atomic<bool>*cancel=nullptr){
        path=fs::absolute(input).wstring();W ext=lower(fs::path(path).extension().wstring());
        msi=ext==L".msi";
        std::error_code ec;
        if((!msi&&ext!=L".exe")||fs::equivalent(path,exe(),ec)||ec)throw std::runtime_error("invalid target");
        lock=Handle(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_SEQUENTIAL_SCAN,nullptr));
        LARGE_INTEGER len{};
        if(!lock||!GetFileSizeEx(lock.h,&len)||(id=identity(lock.h)).empty())throw std::runtime_error("identity");
        size=len.QuadPart;hash=sha256(lock.h,cancel);verify();
    }
    bool same()const{
        Handle h(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr));
        return h&&identity(h.h)==id;
    }
};
inline bool localPath(const W&path){
    if(path.size()<3||!iswalpha(path[0])||path[1]!=L':'||path[2]!=L'\\'||path.find(L':',2)!=W::npos)return false;
    auto kind=GetDriveTypeW(path.substr(0,3).c_str());
    return kind==DRIVE_FIXED||kind==DRIVE_REMOVABLE||kind==DRIVE_RAMDISK;
}
inline bool plain(const W&path){
    if(!localPath(path))return false;
    size_t pos=3;
    for(int depth=0;depth<128;depth++){
        auto next=path.find(L'\\',pos);
        W component=path.substr(pos,next-pos);
        if(component==L".."||component==L".")return false;
        auto attr=GetFileAttributesW(path.substr(0,next).c_str());
        if(attr==INVALID_FILE_ATTRIBUTES){
            auto err=GetLastError();return err==ERROR_FILE_NOT_FOUND||err==ERROR_PATH_NOT_FOUND;
        }
        if(attr&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE))return false;
        if(next==W::npos)return true;
        pos=next+1;
    }
    return false;
}
struct Observation {W state=L"Chưa xác minh",id;std::int64_t size=-1;U modified=0;};
inline Observation observe(const W&path){
    if(!plain(path))return {};
    Handle h(CreateFileW(path.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_BACKUP_SEMANTICS,nullptr));
    if(!h){
        auto err=GetLastError();
        if(err==ERROR_FILE_NOT_FOUND||err==ERROR_PATH_NOT_FOUND)return {L"Đã mất",{},0};
        return {};
    }
    BY_HANDLE_FILE_INFORMATION i{};
    if(!GetFileInformationByHandle(h.h,&i)||i.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)return {};
    if(i.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)return {L"Thư mục",identity(h.h)};
    return {L"Còn tồn tại",identity(h.h),(std::int64_t(i.nFileSizeHigh)<<32)|i.nFileSizeLow,(U(i.ftLastWriteTime.dwHighDateTime)<<32)|i.ftLastWriteTime.dwLowDateTime};
}
inline void reconcile(std::vector<Row>&rows,const std::map<W,Observation>&initial={}){
    std::set<W> created;
    std::map<W,W> redirects;
    std::map<W,Observation> cache;
    for(auto &r:rows){
        if(r.group!=file||r.result!=ok)continue;
        if(r.action==L"Tạo")created.insert(r.name);
        if(r.action==L"Đổi tên"&&!r.other.empty()){
            redirects[r.name]=r.other;
            if(created.count(r.name))created.insert(r.other);
        }
    }
    for(auto &r:rows){
        if(r.group!=file)continue;
        W path=r.name;std::set<W> unique;
        while(redirects.count(path)&&unique.size()<64&&unique.insert(path).second)path=redirects[path];
        if(redirects.count(path)){r.state=L"Chu trình tên, chưa xác minh";continue;}
        if(!cache.count(path))cache[path]=observe(path);
        const auto &o=cache.at(path);r.after=o.size;r.state=o.state;
        r.identity=o.id.empty()?path:o.id;
        auto prior=initial.find(lower(r.name));
        if(prior!=initial.end()&&prior->second.size>=0&&prior->second.id==o.id)r.before=prior->second.size;
        else if(created.count(path))r.before=0;
    }
}
}
