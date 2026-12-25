// Pure routing/coverage checks plus one read-only query on a disposable Windows VM.
// Interactive UAC and the Explorer desktop require a real, signed-in test account.
#include "../src/privilege.hpp"
#include "../src/tasks.hpp"
#include "../src/report.hpp"
#include <iostream>
using namespace it;
static void expect(bool ok,const char*action){
    if(!ok)throw std::runtime_error(action);
}
static void checkDesktop(){
    using namespace desktop_rights;
    bool elevated=false;
    expect(isElevated(elevated),"read token elevation");
    expect(route(false,false,0)==Launch::Run&&route(false,true,1)==Launch::Run,"ordinary desktop");
    expect(route(true,false,0)==Launch::Forward&&route(true,false,1)==Launch::Forward,"forward only");
    expect(route(true,true,1)==Launch::Refuse&&route(true,true,0)==Launch::Refuse,"no relaunch loop");
    expect(route(false,true,2)==Launch::Invalid&&route(true,false,2)==Launch::Invalid,"excess arguments");
    expect(fileArgument(L"C:\\Bộ cài (1).EXE")&&fileArgument(L"D:\\Test.msi"),"unicode");
    expect(!fileArgument(L"\\\\server\\file.exe")&&!fileArgument(L"C:\\app.exe:other.exe")&&
           !fileArgument(L"--collect")&&!fileArgument(L"C:\\abc\" test.exe")&&!fileArgument(L"C:\\a.cmd"),"argument guard");
    expect(openFromDesktop(L"",L"")==E_INVALIDARG,"invalid shell target");
    std::cout<<"PRIVILEGE routing, allowlist, relaunch guard passed; token elevated="<<elevated<<std::endl;
}
static void checkScheduler(){
    TaskInventory a,b;
    a.folders=b.folders=1;
    a.tasks[L"\\private\\same"]={1};
    b.tasks[L"\\PRIVATE\\same"]={1};
    a.tasks[L"\\private\\changed"]={2};
    b.tasks[L"\\private\\changed"]={3};
    a.tasks[L"\\private\\deleted"]={0};
    b.tasks[L"\\private\\added"]={0};
    auto rows=taskChanges(a,b);
    expect(rows.size()==4,"expected 3 changes and 1 coverage row");
    for(auto name:{L"Sửa tác vụ",L"Thêm tác vụ",L"Xóa tác vụ",L"Kiểm tra tác vụ"}){
        expect(std::count_if(rows.begin(),rows.end(),[&](const Row&r){return r.action==name;})==1,"change types");
    }
    Export share(rows,true,false);
    expect(share.document.find(L"private")==W::npos&&share.page.find(L"private")==W::npos,"task path redaction");
    a.miss(L"đọc danh sách",E_ACCESSDENIED);
    b.miss(L"đọc danh sách",HRESULT_FROM_WIN32(ERROR_TIMEOUT));
    rows=taskChanges(a,b);
    expect(rows.size()==2&&rows.front().action==L"Sửa tác vụ"&&rows.back().action==L"Thiếu dữ liệu","incomplete scans cannot infer additions/deletions");
    expect(rows.back().reason.find(L"0x80070005")!=W::npos&&rows.back().reason.find(L"hết thời gian")!=W::npos,"access and timeout distinction");
    expect(taskSnapshot(0ms).first==HRESULT_FROM_WIN32(ERROR_TIMEOUT),"zero time budget");
    TaskInventory empty,large;
    empty.folders=large.folders=1;
    for(int i=0;i<300;++i)large.tasks[L"\\sample"+num(i)]={0};
    rows=taskChanges(empty,large);
    expect(rows.size()==257&&rows.back().action==L"Thiếu dữ liệu","bounded changes");
    std::cout<<"PRIVILEGE task differences, omissions, reasons and redaction passed"<<std::endl;
    auto start=Clock::now();
    auto local=taskSnapshot(2500ms);
    auto elapsed=std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-start);
    std::cout<<"PRIVILEGE scheduler folders="<<local.folders<<" read="<<local.tasks.size()
             <<" errors="<<local.failures<<" denied="<<local.denied<<" firstHRESULT=0x"<<std::hex
             <<static_cast<unsigned long>(local.first)<<std::dec<<" durationMs="<<elapsed.count()<<std::endl;
    expect(elapsed<4000ms,"task snapshot deadline");
    expect(local.folders&&!local.tasks.empty(),"scheduler service did not return any tasks");
    expect(taskChanges(local,local).size()==1,"stable comparison");
}
int wmain(){
    try{checkDesktop();checkScheduler();return 0;}
    catch(const std::exception&e){std::cerr<<"PRIVILEGE test failed "<<e.what()<<std::endl;return 1;}
}
