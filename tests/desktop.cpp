// Built separately from the application. Only for a disposable Windows VM.
#include "../src/app.cpp"
#include <iostream>
using namespace it;
static void requireTest(bool condition,const char*what){if(!condition)throw std::runtime_error(what);}
static void testMenu(){
    W name=L"Software\\IT-Menu-"+guid();HKEY hive=nullptr;
    requireTest(!RegCreateKeyExW(HKEY_CURRENT_USER,name.c_str(),0,nullptr,0,KEY_ALL_ACCESS,nullptr,&hive,nullptr),"test hive");
    requireTest(!RegOverridePredefKey(HKEY_CURRENT_USER,hive),"override");
    W path=L"Software\\Classes\\exefile\\shell";
    putString(HKEY_CURRENT_USER,path,L"",L"open");
    auto temp=fs::temp_directory_path()/guid();
    privateFolder(temp,true);auto store=temp/L"InstallTracker";chooseFolder(store);
    bool fallback=false;
    requireTest(savedFolder(fallback)==store&&!fallback,"saved location");
    auto dbPath=store/(guid()+L".itdb");
    {
        Database db(dbPath,true);
        Row start{L"Phiên",L"Tệp đã chọn",L"Sample.exe",L"",L"",unclear,L"Test · InstallTracker 0.3 · 2026-02-10 08:23:11 UTC"};
        db.save({start},0,true,true,L"Người dùng dừng");
    }
    W interrupted;bool limited=false;
    auto rec=recentIndex(store,interrupted,limited);
    requireTest(rec.size()==1&&rec.front().app==L"Sample.exe"&&rec.front().state==L"Ghi một phần"&&rec.front().time!=L"—","recent index");
    fs::remove_all(temp);
    requireTest(savedFolder(fallback)==home()&&fallback,"offline folder");
    std::cout<<"Visible saved history and missing-folder fallback passed"<<std::endl;
    menu(true);menu(true);
    requireTest(Key(HKEY_CURRENT_USER,path+L"\\InstallTracker.Watch\\command").stringValue(L"")==q(exe())+L" \"%1\"","verb");
    menu(false);
    requireTest(Key(HKEY_CURRENT_USER,path).stringValue(L"")==L"open"&&!Key(HKEY_CURRENT_USER,path+L"\\InstallTracker.Watch").h,"default action");
    RegOverridePredefKey(HKEY_CURRENT_USER,nullptr);RegCloseKey(hive);RegDeleteTreeW(HKEY_CURRENT_USER,name.c_str());
    std::cout<<"T15 isolated menu registration and removal passed\n";
}
static void testUI(){
    INITCOMMONCONTROLSEX cc{sizeof(cc),ICC_LISTVIEW_CLASSES|ICC_STANDARD_CLASSES};InitCommonControlsEx(&cc);
    App app;
    app.window=CreateWindowExW(0,L"STATIC",L"Test",WS_OVERLAPPEDWINDOW,0,0,1190,760,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    requireTest(!!app.window,"test window");
    app.init();app.report.rows.push_back({file,L"Tạo",L"example.exe",L"",ok,direct});app.refresh();
    requireTest(app.display.size()==1&&ListView_GetItemCount(app.c[table])==1,"list");
    SetWindowTextW(app.c[query],L"no match");app.filter();requireTest(app.display.empty(),"filter");
    for(int dpi:{96,120,144}){
        app.changeFonts(dpi);
        RECT outer{0,0,app.px(790),app.px(460)};
        AdjustWindowRectEx(&outer,WS_OVERLAPPEDWINDOW,FALSE,0);
        SetWindowPos(app.window,nullptr,0,0,outer.right-outer.left,outer.bottom-outer.top,SWP_NOZORDER|SWP_NOMOVE);
        for(auto page:{navHome,navLog,navReport,navTools}){
            app.navigate(page);
            RECT bounds{};GetClientRect(app.window,&bounds);
            std::vector<RECT> controls;
            for(HWND h:app.c)if(h&&(GetWindowLongPtrW(h,GWL_STYLE)&WS_VISIBLE)){
                RECT r{};GetWindowRect(h,&r);MapWindowPoints(nullptr,app.window,(POINT*)&r,2);
                requireTest(r.left>=0&&r.right<=bounds.right&&r.top>=0&&r.bottom<=bounds.bottom&&
                    r.right>r.left&&r.bottom>r.top,"control bounds");
                RECT intersection{};
                for(auto prior:controls)requireTest(!IntersectRect(&intersection,&r,&prior),"control overlap");
                controls.push_back(r);
            }
            requireTest(controls.size()>=5,"navigation or page actions missing");
        }
    }
    std::cout<<"Responsive pages at 100/125/150 percent logical sizes passed"<<std::endl;
    DestroyWindow(app.window);std::cout<<"T15 native controls and filtering passed\n";
}
int wmain(int argc,wchar_t**argv){
    try{
        int role=special(argc,argv);if(role>=0)return role;
        CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
        W key=guid();auto dir=fs::temp_directory_path()/(L"IT-Test-"+key),input=dir/(key+L".exe");
        privateFolder(dir,true);
        struct Cleanup {fs::path dir;~Cleanup(){std::error_code ec;fs::remove_all(dir,ec);}} cleanup{dir};
        fs::copy_file(fs::path(exe()).parent_path()/L"fixture.exe",input);
        auto link=fs::path(exe()).parent_path()/(key+L".exe");fs::create_hard_link(exe(),link);bool refused=false;
        try{Selection self(link.wstring());}catch(...){refused=true;}
        fs::remove(link);requireTest(refused,"self by hard link");
        Selection selected(input.wstring());
        requireTest(!DeleteFileW(input.c_str())&&selected.same(),"replacement prevention");
        auto data=dir/L"file.txt",alias=dir/L"copy.txt";std::ofstream(data)<<"bytes";
        fs::create_hard_link(data,alias);
        std::vector<Row> sample={{file,L"Tạo",data.wstring(),L"",ok,direct},{file,L"Tạo",alias.wstring(),L"",ok,direct}};
        reconcile(sample);auto totals=volumes(sample);
        requireTest(totals.size()==1&&totals.begin()->second.delta==5,"volume");
        std::cout<<"T08 hard links, T10 locked selection, T19 self by alias passed\n";
        fs::resize_file(data,5u<<20);
        std::map<W,Observation> before{{lower(data.wstring()),observe(data.wstring())}};
        fs::resize_file(data,8u<<20);
        std::vector<Row> growing={{file,L"Ghi",data.wstring(),L"",ok,direct}};
        reconcile(growing,before);requireTest(volumes(growing).begin()->second.delta==3u<<20,"5 to 8 MiB");
        std::cout<<"T08 5 to 8 MiB real file delta 3 MiB passed\n";
        std::vector<Row> cycle={{file,L"Đổi tên",L"A",L"B",ok,direct},{file,L"Đổi tên",L"B",L"A",ok,direct}};
        reconcile(cycle);
        requireTest(cycle[0].state.starts_with(L"Chu trình")&&cycle[1].after<0,"cycle");
        auto loop=dir/L"loop";
        if(CreateSymbolicLinkW(loop.c_str(),dir.c_str(),SYMBOLIC_LINK_FLAG_DIRECTORY)){
            requireTest(!plain((loop/L"file.txt").wstring()),"reparse scope");
            RemoveDirectoryW(loop.c_str());
            std::cout<<"T20 directory reparse cycle and rename cycle passed\n";
        }else std::cout<<"T20 directory reparse creation unavailable, rename cycle passed\n";
        testMenu();testUI();
        Control ctl;Report report;
        std::jthread stopper([&](std::stop_token end){
            auto maxWait=Clock::now()+45s;
            while(!end.stop_requested()&&Clock::now()<maxWait&&!fs::exists(dir/L"engine.marker"))Sleep(25);
            Sleep(650);ctl.stop=true;
        });
        runCapture(nullptr,ctl,report,selected,dir);
        stopper.request_stop();
        Report saved;saved.read(report.path);
        bool marker=false,self=false;
        for(auto&r:saved.rows)if(r.group==file){
            if(leaf(r.name)==L"engine.marker"&&r.state==L"Còn tồn tại"&&r.result==ok)marker=true;
            if(r.name.find(report.path.stem().wstring())!=W::npos)self=true;
        }
        std::cout<<"T19 engine and SQLite replay rows="<<saved.rows.size()<<" marker="<<marker<<" self="<<self<<std::endl;
        requireTest(saved.rows.size()==report.rows.size()&&saved.partial&&marker&&!self,"end-to-end report");
        Trace::Props props{};Trace::prepare(props);
        requireTest(ControlTraceW(0,traceName,&props.p,EVENT_TRACE_CONTROL_QUERY)==ERROR_WMI_INSTANCE_NOT_FOUND,"orphan ETW");
        std::cout<<"Desktop engine checks passed"<<std::endl;return 0;
    }catch(const std::exception&e){std::cerr<<"Desktop exception "<<e.what()<<std::endl;return 1;}
}
