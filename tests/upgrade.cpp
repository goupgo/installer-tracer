#include "../src/app.cpp"
#include <iostream>
using namespace it;
static void check(bool ok,const char*name){if(!ok)throw std::runtime_error(name);}
static bool cancelled=false;
static void CALLBACK cancelTest(HWND,UINT,UINT_PTR id,DWORD){
    auto w=FindWindowW(L"#32770",L"InstallTracker 0.3  ·  Nâng cấp và giữ thành phần");
    if(!w)return;
    KillTimer(nullptr,id);
    HWND list=GetDlgItem(w,11);
    cancelled=list&&ListView_GetItemCount(list)==1&&!ListView_GetCheckState(list,0)&&
        SendDlgItemMessageW(w,12,BM_GETCHECK,0,0)==BST_CHECKED;
    PostMessageW(w,WM_COMMAND,IDCANCEL,0);
}
int wmain(){
 try{
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    INITCOMMONCONTROLSEX controls{sizeof(controls),ICC_LISTVIEW_CLASSES|ICC_STANDARD_CLASSES};InitCommonControlsEx(&controls);
    auto root=fs::temp_directory_path()/guid(),dir=root/L"InstallTracker",bak=root/L"backup";
    privateFolder(root,true);privateFolder(dir,true);privateFolder(bak,true);
    auto session=[&](W version,bool complete){
        auto path=dir/(guid()+L".itdb"); Database db(path,true);
        Row row{L"Phiên",L"Tệp đã chọn",L"example.exe",L"",L"",unclear,L"Test · InstallTracker "+version+L" · 2026"};
        db.save({row},0,complete,false,L"Done");return path;
    };
    auto old=session(L"0.2",true),current=session(L"0.3",true),open=session(L"0.1",false);
    auto unknown=dir/L"personal.txt";std::ofstream(unknown)<<"preserve";
    std::ofstream(dir/(guid()+L".itdb"))<<"not a database";
    std::ofstream(dir/L"InstallTracker.exe")<<"unknown executable";
    check(oldVersion(dir).empty(),"unknown build");
    auto missing=(root/L"Temporary"/L"InstallTracker.exe").wstring();
    auto recover=upgradePlan({},dir,missing);
    check(orphanMenu(missing)&&!orphanMenu(unknown.wstring())&&!orphanMenu((dir/L"InstallTracker.exe").wstring()),"stale command recognition");
    check(recover.size()==2&&recover[0].kind==Part::Verb&&recover[1].path==old,"recover temporary menu");
    std::cout<<"UPGRADE missing archive executable can be re-linked explicitly"<<std::endl;
    auto rows=upgradePlan({},dir,L"");
    std::cout<<"UPGRADE eligible="<<rows.size()<<std::endl;
    check(rows.size()==1&&rows[0].path==old,"history filter");
    UpgradeDialog ui{rows,L""};
    check(SetTimer(nullptr,0,100,cancelTest)!=0,"timer");
    ui.show(nullptr);
    check(cancelled&&!ui.applied&&fs::exists(old),"cancel");
    std::cout<<"UPGRADE native dialog defaults and cancel passed"<<std::endl;
    auto changed=inspectOld(unknown,Part::Package);
    std::ofstream(unknown)<<"modified";
    check(!discard(changed,bak)&&fs::exists(unknown),"content changed");
    check(!discard(inspectOld(dir,Part::Empty),{}),"nonempty folder");
    auto linked=root/L"alias";
    fs::create_hard_link(unknown,linked);check(!verifiedOpen(unknown),"hard link");fs::remove(linked);
    auto empty=root/L"empty";fs::create_directory(empty);
    check(discard(inspectOld(empty,Part::Empty),{})&&!fs::exists(empty),"empty folder");
    check(discard(rows.front(),bak)&&!fs::exists(old),"delete selected");
    check(inspectOld(bak/old.filename(),Part::History).hash==rows.front().hash,"backup hash");
    check(fs::exists(current)&&fs::exists(open)&&fs::exists(unknown),"preserved");
    Report restored;restored.read(bak/old.filename());check(restored.rows.size()==1,"restore");
    std::cout<<"UPGRADE verified backup, history recovery, changed files, empty folders, links and protected sessions passed"<<std::endl;
    fs::remove_all(root);
    return 0;
 }catch(const std::exception&e){std::cerr<<"UPGRADE failure "<<e.what()<<std::endl;return 1;}
}
