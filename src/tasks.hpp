#pragma once
#include "win.hpp"
#include <taskschd.h>
#include <wrl/client.h>
#include <future>
#pragma comment(lib,"taskschd.lib")
#pragma comment(lib,"oleaut32.lib")

namespace it {
// Collector only. Read Task Scheduler 2.0 via its public local COM interface.
// No task definition, credentials, command line, principal or arguments leave
// this process. Compare transient digests and report paths of changes only.
struct TaskInventory {
    using Digest=std::array<BYTE,32>;
    struct Ordinal {
        bool operator()(const W&a,const W&b)const{
            return CompareStringOrdinal(a.c_str(),-1,b.c_str(),-1,TRUE)==CSTR_LESS_THAN;
        }
    };
    std::map<W,Digest,Ordinal> tasks;
    U folders=0,failures=0,denied=0;
    HRESULT first=S_OK;
    W stage;
    bool complete()const{return folders>0&&!failures;}
    void miss(PCWSTR where,HRESULT hr){
        if(!failures){stage=where;first=hr;}
        ++failures;
        if(hr==E_ACCESSDENIED||hr==HRESULT_FROM_WIN32(ERROR_PRIVILEGE_NOT_HELD))++denied;
    }
    W summary()const{
        W s=num(tasks.size())+L" tác vụ trong "+num(folders)+L" thư mục";
        if(failures){
            wchar_t code[16]{};swprintf_s(code,L"0x%08lX",static_cast<unsigned long>(first));
            s+=L", "+num(failures)+L" lỗi ("+num(denied)+L" do quyền truy cập). Lỗi đầu khi "+stage+L" ("+code+L")";
            if(first==HRESULT_FROM_WIN32(ERROR_TIMEOUT))s+=L" · hết thời gian";
            else if(first==HRESULT_FROM_WIN32(ERROR_SERVICE_DISABLED))s+=L" · dịch vụ đã tắt";
            else if(first==HRESULT_FROM_WIN32(RPC_S_SERVER_UNAVAILABLE))s+=L" · không kết nối được dịch vụ";
        }else if(!folders)s+=L", chưa kiểm tra";
        return s;
    }
};

namespace task_detail {
using Microsoft::WRL::ComPtr;
struct Text {
    BSTR ptr=nullptr;
    ~Text(){
        if(ptr){SecureZeroMemory(ptr,SysStringByteLen(ptr));SysFreeString(ptr);}
    }
};
inline VARIANT indexOf(long i){
    VARIANT index{};index.vt=VT_I4;index.lVal=i;return index;
}
inline HRESULT valid(HRESULT hr){return FAILED(hr)?hr:E_UNEXPECTED;}
struct Scanner {
    TaskInventory result;
    Clock::time_point deadline;
    unsigned visited=0;
    bool stop=false;
    bool outOfTime(){
        if(!stop&&Clock::now()>=deadline){
            result.miss(L"đọc danh sách",HRESULT_FROM_WIN32(ERROR_TIMEOUT));stop=true;
        }
        return stop;
    }
    void inspect(IRegisteredTask*task){
        Text path,xml;
        HRESULT hr=task->get_Path(&path.ptr);
        if(FAILED(hr)||!path.ptr){result.miss(L"đọc tên tác vụ",valid(hr));return;}
        auto n=SysStringLen(path.ptr);
        if(!n||n>1024||wcslen(path.ptr)!=n){result.miss(L"kiểm tra tên tác vụ",E_INVALIDARG);return;}
        hr=task->get_Xml(&xml.ptr);
        if(FAILED(hr)||!xml.ptr){result.miss(L"đọc cấu hình tác vụ",valid(hr));return;}
        const auto bytes=SysStringByteLen(xml.ptr);
        if(!bytes||bytes>1024*1024){result.miss(L"kiểm tra kích thước tác vụ",E_INVALIDARG);return;}
        TaskInventory::Digest digest{};
        if(BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,reinterpret_cast<BYTE*>(xml.ptr),bytes,
                      digest.data(),ULONG(digest.size()))<0){result.miss(L"tính mã đối chiếu",E_FAIL);return;}
        if(!result.tasks.emplace(W(path.ptr,n),digest).second)result.miss(L"đọc tác vụ trùng tên",E_UNEXPECTED);
    }
    void list(ITaskFolder*node){
        ComPtr<IRegisteredTaskCollection> entries;
        HRESULT hr=node->GetTasks(TASK_ENUM_HIDDEN,entries.GetAddressOf());
        if(FAILED(hr)||!entries){result.miss(L"liệt kê tác vụ",valid(hr));return;}
        LONG count=0;hr=entries->get_Count(&count);
        if(FAILED(hr)||count<0){result.miss(L"đếm tác vụ",valid(hr));return;}
        for(LONG i=1;i<=count&&!outOfTime();++i){
            if(++visited>4096){result.miss(L"vượt giới hạn 4.096 tác vụ",HRESULT_FROM_WIN32(ERROR_MORE_DATA));stop=true;return;}
            ComPtr<IRegisteredTask> entry;
            hr=entries->get_Item(indexOf(i),entry.GetAddressOf());
            if(FAILED(hr)||!entry){result.miss(L"mở tác vụ",valid(hr));continue;}
            inspect(entry.Get());
        }
    }
    void walk(ITaskFolder*node,unsigned depth){
        if(outOfTime())return;
        if(result.folders>=512||depth>32){result.miss(L"vượt giới hạn cây thư mục",HRESULT_FROM_WIN32(ERROR_MORE_DATA));stop=true;return;}
        ++result.folders;
        list(node);
        if(outOfTime())return;
        ComPtr<ITaskFolderCollection> children;
        HRESULT hr=node->GetFolders(0,children.GetAddressOf());
        if(FAILED(hr)||!children){result.miss(L"liệt kê thư mục",valid(hr));return;}
        LONG count=0;hr=children->get_Count(&count);
        if(FAILED(hr)||count<0||count>512){result.miss(L"đếm thư mục",valid(hr));return;}
        for(LONG i=1;i<=count&&!outOfTime();++i){
            ComPtr<ITaskFolder> child;
            hr=children->get_Item(indexOf(i),child.GetAddressOf());
            if(FAILED(hr)||!child){result.miss(L"mở thư mục con",valid(hr));continue;}
            walk(child.Get(),depth+1);
        }
    }
    void read(){
        HRESULT hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
        if(FAILED(hr)){result.miss(L"khởi tạo COM",hr);return;}
        struct End{~End(){CoUninitialize();}} end;
        ComPtr<ITaskService> service;
        hr=CoCreateInstance(CLSID_TaskScheduler,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(service.GetAddressOf()));
        if(FAILED(hr)||!service){result.miss(L"mở bộ lập lịch",valid(hr));return;}
        VARIANT empty{};
        hr=service->Connect(empty,empty,empty,empty);
        if(FAILED(hr)){result.miss(L"kết nối bộ lập lịch cục bộ",hr);return;}
        ComPtr<ITaskFolder> root;
        Text path;path.ptr=SysAllocString(L"\\");
        if(!path.ptr){result.miss(L"cấp phát đường dẫn",E_OUTOFMEMORY);return;}
        hr=service->GetFolder(path.ptr,root.GetAddressOf());
        if(FAILED(hr)||!root){result.miss(L"mở thư mục gốc",valid(hr));return;}
        walk(root.Get(),0);
    }
};
}

// A slow or unavailable local RPC service must not stall the collector.
// A timed-out worker owns all its state and exits after the outstanding call,
// or when the short-lived helper exits. It never accesses the pipe or GUI.
inline TaskInventory taskSnapshot(std::chrono::milliseconds budget){
    auto until=Clock::now()+budget;
    TaskInventory failure;
    if(budget.count()>0)try{
        std::packaged_task<TaskInventory()> scan([until]{
            task_detail::Scanner s{{},until};
            s.read();
            return std::move(s.result);
        });
        auto data=scan.get_future();
        std::thread worker(std::move(scan));
        if(data.wait_until(until)==std::future_status::ready){
            worker.join();
            return data.get();
        }
        worker.detach();
    }catch(...){failure.miss(L"chuẩn bị đối chiếu tác vụ",E_FAIL);return failure;}
    failure.miss(L"đọc danh sách",HRESULT_FROM_WIN32(ERROR_TIMEOUT));return failure;
}
inline std::vector<Row> taskChanges(const TaskInventory&before,const TaskInventory&after){
    std::vector<Row> rows;bool limit=false;
    auto record=[&](PCWSTR operation,const W&path){
        if(rows.size()>=256){limit=true;return;}
        rows.push_back({L"Cấu hình",operation,path,L"Tác vụ theo lịch",L"Đã đối chiếu",unclear,
            L"Chênh lệch giữa hai lần đọc lịch tác vụ. Chưa xác định chương trình gây thay đổi."});
    };
    for(const auto&[name,hash]:after.tasks){
        auto was=before.tasks.find(name);
        if(was!=before.tasks.end()){
            if(was->second!=hash)record(L"Sửa tác vụ",name);
        }else if(before.complete())record(L"Thêm tác vụ",name);
    }
    if(after.complete())for(const auto&[name,hash]:before.tasks)if(!after.tasks.count(name))record(L"Xóa tác vụ",name);
    W notes=L"Trước khi cài · "+before.summary()+L". Sau khi dừng · "+after.summary()+
        L". Đọc cả tác vụ ẩn trong phạm vi tài khoản được Windows cho phép.";
    if(limit)notes+=L" Chỉ hiển thị 256 thay đổi đầu.";
    bool partial=limit||!before.complete()||!after.complete();
    rows.push_back({L"Cấu hình",partial?L"Thiếu dữ liệu":L"Kiểm tra tác vụ",L"Tác vụ theo lịch",L"",
        partial?L"Chưa đối chiếu đủ":num(rows.size())+L" thay đổi",unclear,notes});
    return rows;
}
}
