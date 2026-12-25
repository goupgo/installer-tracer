#include "engine.hpp"
#include <commctrl.h>
#include <shobjidl.h>
#include <uxtheme.h>
#pragma comment(lib,"comctl32")
#pragma comment(lib,"gdi32")
#pragma comment(lib,"uxtheme")
#pragma comment(lib,"uuid")
#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#include "upgrade.hpp"
namespace it {
constexpr wchar_t cls[]=L"InstallTracker.Main.01";
constexpr UINT doneMsg=WM_APP+12;
enum ID{pick=101,track,normal,cancel,folder,addVerb,removeVerb,history,exportFile,rescan,erase,stopNow,more,hold,extend,query,table,detail,header,sub,status,location,scope,prior,maintain};
inline W getText(HWND h){
    W s(GetWindowTextLengthW(h)+1,0);s.resize(GetWindowTextW(h,s.data(),int(s.size())));return s;
}
inline void tell(HWND owner,const W&s,UINT flags=MB_ICONINFORMATION){
    MessageBoxW(owner,s.c_str(),L"InstallTracker",MB_OK|flags);
}
inline bool confirm(HWND owner,const W&s){
    return MessageBoxW(owner,s.c_str(),L"InstallTracker",MB_YESNO|MB_DEFBUTTON2|MB_ICONWARNING)==IDYES;
}
inline W dialog(HWND owner,bool dir,const fs::path&base={},bool logs=false,bool any=false){
    IFileOpenDialog* dlg=nullptr;
    if(FAILED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&dlg))))return {};
    FILEOPENDIALOGOPTIONS flags{};dlg->GetOptions(&flags);
    dlg->SetOptions(flags|FOS_FORCEFILESYSTEM|FOS_DONTADDTORECENT|(dir?FOS_PICKFOLDERS:FOS_FILEMUSTEXIST));
    COMDLG_FILTERSPEC types[]={ {L"Bộ cài Windows",L"*.exe;*.msi"},{L"Phiên InstallTracker",L"*.itdb"} };
    if(!dir&&!any)dlg->SetFileTypes(1,&types[logs?1:0]);
    IShellItem* item=nullptr;
    if(!base.empty()&&SUCCEEDED(SHCreateItemFromParsingName(base.c_str(),nullptr,IID_PPV_ARGS(&item)))){
        dlg->SetFolder(item);item->Release();item=nullptr;
    }
    W s;
    if(SUCCEEDED(dlg->Show(owner))&&SUCCEEDED(dlg->GetResult(&item))){
        PWSTR p=nullptr;if(SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH,&p))){s=p;CoTaskMemFree(p);}
        item->Release();
    }
    dlg->Release();return s;
}
}
#include "upgrade_ui.hpp"
namespace it {
struct App {
    HWND window=nullptr;
    HWND c[160]{};
    HFONT font=nullptr,bold=nullptr,title=nullptr;
    HBRUSH background=CreateSolidBrush(RGB(244,248,249));
    int dpi=96;
    fs::path dir;
    std::unique_ptr<Selection> target;
    Report report;
    std::vector<size_t> display;
    Control ctl;
    std::thread worker;
    bool recording=false;
    W error,interrupted;
    int px(int x)const{return MulDiv(x,dpi,96);}
    HFONT type(int height,int weight){
        return CreateFontW(-px(height),0,0,0,weight,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
    }
    HWND make(ID id,PCWSTR kind,PCWSTR label,DWORD style=0,HFONT custom=nullptr){
        HWND h=CreateWindowExW(0,kind,label,WS_CHILD|WS_VISIBLE|style,0,0,1,1,window,
            (HMENU)INT_PTR(id),GetModuleHandleW(nullptr),nullptr);
        if(!h)throw std::runtime_error("control");
        c[id]=h;SendMessageW(h,WM_SETFONT,(WPARAM)(custom?custom:font),TRUE);return h;
    }
    void place(ID id,int x,int y,int w,int h){MoveWindow(c[id],px(x),px(y),px(w),px(h),TRUE);}
    void layout(){
        RECT r{};GetClientRect(window,&r);int w=MulDiv(r.right,96,dpi),h=MulDiv(r.bottom,96,dpi);
        place(header,24,14,265,38);place(sub,295,23,w-510,24);place(maintain,w-202,12,178,35);
        place(pick,24,64,116,36);place(track,146,64,201,36);place(normal,353,64,171,36);place(cancel,530,64,84,36);
        place(history,625,64,112,36);place(folder,743,64,130,36);
        place(addVerb,879,64,118,36);place(removeVerb,1003,64,108,36);
        place(stopNow,24,64,190,36);place(more,222,64,180,36);place(hold,410,64,200,36);place(extend,618,64,210,36);
        place(status,26,114,w-52,102);place(location,26,220,w-260,24);place(prior,w-224,214,200,32);
        place(scope,24,255,174,230);place(query,207,256,w-675,29);
        place(rescan,w-456,252,113,36);place(exportFile,w-336,252,165,36);place(erase,w-164,252,140,36);
        place(table,24,300,w-48,h-436);place(detail,24,h-124,w-48,106);
    }
    void init(){
        dpi=GetDpiForWindow(window);font=type(15,400);bold=type(15,600);title=type(27,650);
        make(header,L"STATIC",L"InstallTracker",SS_NOPREFIX,title);
        make(sub,L"STATIC",L"Theo dõi cài đặt trên Windows    /    Bản thử nghiệm 0.2",SS_NOPREFIX,bold);
        make(location,L"STATIC",L"",SS_PATHELLIPSIS|SS_NOPREFIX);
        make(status,L"EDIT",L"",ES_MULTILINE|ES_READONLY|WS_VSCROLL|WS_TABSTOP);
        make(detail,L"EDIT",L"",ES_MULTILINE|ES_READONLY|WS_VSCROLL|WS_TABSTOP|WS_BORDER);
        for(auto &[id,text]:std::vector<std::pair<ID,W>>{
            {maintain,L"Nâng cấp 0.2…"},{prior,L"Tệp có sẵn cần so sánh…"},{pick,L"Chọn tệp…"},{track,L"Theo dõi và cài đặt"},{normal,L"Chạy bình thường"},{cancel,L"Hủy"},
            {folder,L"Thư mục lưu…"},{addVerb,L"Thêm menu"},{removeVerb,L"Gỡ menu"},
            {history,L"Lịch sử…"},{rescan,L"Quét lại"},{exportFile,L"Xuất báo cáo…"},{erase,L"Xóa phiên"},
            {stopNow,L"Dừng và lưu"},{more,L"Ghi thêm 60 giây"},{hold,L"Đến khi tôi dừng"},{extend,L"Gia hạn lên 120 phút"}})
            make(id,L"BUTTON",text.c_str(),WS_TABSTOP|(id==track?BS_DEFPUSHBUTTON:BS_PUSHBUTTON),id==track?bold:font);
        make(scope,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP);
        for(auto label:{L"Tất cả",L"Phiên",L"Tiến trình",L"Tệp",L"Sổ đăng ký",L"Mạng",L"Gói MSI",L"Sản phẩm",L"Cấu hình",L"Đối chiếu"})
            SendMessageW(c[scope],CB_ADDSTRING,0,(LPARAM)label);
        SendMessageW(c[scope],CB_SETCURSEL,0,0);
        make(query,L"EDIT",L"",WS_TABSTOP|WS_BORDER|ES_AUTOHSCROLL);
        SendMessageW(c[query],EM_SETCUEBANNER,FALSE,(LPARAM)L"Tìm đường dẫn, tiến trình, ổ đĩa, kết quả…");
        HWND list=make(table,WC_LISTVIEWW,L"",LVS_REPORT|LVS_SINGLESEL|LVS_SHOWSELALWAYS|LVS_OWNERDATA|WS_TABSTOP|WS_BORDER);
        SetWindowTheme(list,L"Explorer",nullptr);
        ListView_SetExtendedListViewStyle(list,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER|LVS_EX_LABELTIP);
        int col=0;
        for(auto &[label,width]:std::vector<std::pair<W,int>>{{L"Nhóm",122},{L"Thao tác",134},{L"Đối tượng",346},{L"Kết quả",155},{L"Cuối phiên",140},{L"Bằng chứng",120},{L"Lần",68},{L"Byte",105}}){
            LVCOLUMNW item{};item.mask=LVCF_TEXT|LVCF_WIDTH;item.pszText=label.data();item.cx=px(width);
            ListView_InsertColumn(list,col++,&item);
        }
        dir=home();privateFolder(dir,false);interrupted=findInterrupted(dir);layout();refresh();
    }
    void filter(){
        if(ctl.busy)return;
        W qtext=lower(getText(c[query])),category=getText(c[scope]);
        display.clear();
        for(size_t i=0;i<report.rows.size();++i){
            auto &r=report.rows[i];
            if(category!=L"Tất cả"&&!category.empty()&&category!=r.group)continue;
            if(!qtext.empty()){
                bool match=false;for(auto &value:r.fields())if(lower(value).find(qtext)!=W::npos){match=true;break;}
                if(!match)continue;
            }
            display.push_back(i);
        }
        ListView_SetItemCount(c[table],int(display.size()));InvalidateRect(c[table],nullptr,TRUE);
        SetWindowTextW(c[detail],(num(display.size())+L" dòng  ·  Chọn một dòng để xem bằng chứng. Thông tin quyền sở hữu có thể chưa đầy đủ.").c_str());
    }
    void notify(NMHDR*hdr){
        if(hdr->idFrom!=table||ctl.busy)return;
        if(hdr->code==LVN_GETDISPINFOW){
            auto &i=((NMLVDISPINFOW*)hdr)->item;
            if((i.mask&LVIF_TEXT)&&size_t(i.iItem)<display.size()&&unsigned(i.iSubItem)<8){
                auto &r=report.rows[display[i.iItem]];
                const W f[]={r.group,r.action,r.name,r.result,r.state,r.confidence,num(r.count),num(r.bytes)};
                lstrcpynW(i.pszText,f[i.iSubItem].c_str(),i.cchTextMax);
            }
        }else if(hdr->code==LVN_ITEMCHANGED){
            int i=ListView_GetNextItem(c[table],-1,LVNI_SELECTED);
            if(size_t(i)>=display.size())return;
            auto f=report.rows[display[i]].fields();W text;
            for(size_t j=0;j<f.size();j++)if(!f[j].empty()&&f[j]!=L"-1"){
                text+=titles[j]+L"  "+f[j]+L"     ";
                if(j==2||j==6||j==10)text+=L"\r\n";
            }
            SetWindowTextW(c[detail],text.c_str());
        }
    }
    void refresh(){
        bool busy=ctl.busy;
        for(int i=pick;i<=history;i++){
            ShowWindow(c[i],recording?SW_HIDE:SW_SHOW);
            EnableWindow(c[i],!busy);
        }
        for(int i=stopNow;i<=extend;i++)ShowWindow(c[i],recording?SW_SHOW:SW_HIDE);
        for(int i=exportFile;i<=erase;i++)EnableWindow(c[i],!busy&&!report.rows.empty());
        EnableWindow(c[maintain],!busy);EnableWindow(c[prior],!busy);EnableWindow(c[track],!busy&&!!target);EnableWindow(c[normal],!busy&&!!target);
        EnableWindow(c[cancel],!recording&&(busy||!!target));
        EnableWindow(c[extend],ctl.minutes<120);EnableWindow(c[stopNow],!ctl.stop);
        SetWindowTextW(c[location],(L"Lịch sử  ·  "+dir.wstring()+(ctl.compareFile.empty()?W(L"      |      Chỉ lưu cục bộ"):L"     |     So sánh "+ctl.compareFile)).c_str());
        if(busy){SetWindowTextW(c[status],ctl.read().c_str());return;}
        W text=L"Chọn một tệp EXE hoặc MSI để xem thông tin trước khi chạy.\r\nChỉ bộ ghi yêu cầu quyền quản trị. Bộ cài tự yêu cầu quyền theo quy tắc Windows.\r\nĐây là cài đặt thật. Hãy dùng máy ảo để thử phần mềm chưa tin cậy.";
        if(target)text=target->path+L"\r\n"+(target->msi?L"MSI":L"EXE")+L"   ·   "+num(target->size)+L" byte   ·   "+target->publisher+L"   ·   "+target->sign+
            L"\r\nSHA-256   "+target->hash+L"\r\nGhi tiêu chuẩn, tối đa 60 phút hoặc 512 MiB. Bộ ghi xin quyền riêng. Chữ ký hợp lệ không bảo đảm an toàn.";
        else if(!report.rows.empty())text=report.overview();
        if(!target&&report.rows.empty()&&!interrupted.empty())
            text+=L"\r\nCó phiên dang dở. Chọn Lịch sử để xem phần đã lưu  ·  "+interrupted;
        SetWindowTextW(c[status],text.c_str());filter();
    }
    void work(std::function<void()> task,bool capture=false){
        ctl.reset();ctl.busy=true;recording=capture;error.clear();
        ctl.say(L"Đang chuẩn bị…");display.clear();ListView_SetItemCount(c[table],0);
        SetWindowTextW(c[detail],L"");refresh();
        worker=std::thread([this,task=std::move(task)]{
            CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
            try{task();}
            catch(const std::exception&e){
                error=L"Không thể hoàn tất. Không tự chạy lại bộ cài.\r\nMã chẩn đoán  "+widen(e.what());
                if(recording){report.partial=true;report.reason=L"Gián đoạn";target.reset();}
            }
            CoUninitialize();PostMessageW(window,doneMsg,0,0);
        });
    }
    void select(const W&p){
        if(p.empty())return;
        work([this,p]{ctl.say(L"Đang tính SHA-256 và xác minh chữ ký ngoại tuyến…");
            target.reset();report={};auto file=std::make_unique<Selection>(p,&ctl.stop);
            if(!ctl.stop)target=std::move(file);});
    }
    void complete(){
        if(worker.joinable())worker.join();
        bool showError=!error.empty()&&(recording||!ctl.stop);
        if(recording)ctl.compareFile.clear();
        ctl.busy=false;recording=false;
        SendMessageW(c[scope],CB_SETCURSEL,0,0);SetWindowTextW(c[query],L"");refresh();
        if(showError)tell(window,error,MB_ICONERROR);
    }
    void command(int id,int code){
        if((id==scope&&code==CBN_SELCHANGE)||(id==query&&code==EN_CHANGE)){filter();return;}
        if(id==stopNow||(id==cancel&&ctl.busy)){ctl.stop=true;EnableWindow(c[stopNow],FALSE);return;}
        if(id==more){ctl.hold=false;ctl.extra=60;return;}
        if(id==hold){ctl.hold=true;return;}
        if(id==extend){ctl.minutes=120;EnableWindow(c[extend],FALSE);return;}
        if(ctl.busy)return;
        switch(id){
            case maintain:
                if(upgrade(window,dir,false)){
                    if(!report.path.empty()&&!fs::exists(report.path)){report={};filter();}
                    interrupted=findInterrupted(dir);refresh();
                }
                break;
            case pick:select(dialog(window,false));break;
            case prior:{
                if(!ctl.compareFile.empty()&&confirm(window,L"Bỏ tệp đối chiếu đang chọn?"))ctl.compareFile.clear();
                else {
                    auto p=dialog(window,false,{},false,true);
                    if(!p.empty()&&plain(p))ctl.compareFile=p;
                }
                refresh();break;
            }
            case track:
                if(target)work([this]{
                    report={};runCapture(window,ctl,report,*target,dir);target.reset();
                },true);
                break;
            case normal:
                if(target&&target->same()){startExe(target->path,L"");target.reset();refresh();}
                else tell(window,L"Tệp đã thay đổi. Hãy chọn lại.",MB_ICONWARNING);
                break;
            case cancel:target.reset();refresh();break;
            case folder:{
                auto p=dialog(window,true,dir);if(p.empty())break;
                fs::path next=fs::path(p)/L"InstallTracker";privateFolder(next,false);dir=next;refresh();break;
            }
            case addVerb:case removeVerb:
                menu(id==addVerb);
                tell(window,id==addVerb?L"Đã đăng ký cho tài khoản này. Nhấp chuột phải rồi chọn Hiển thị thêm tùy chọn.":L"Đã gỡ lệnh của InstallTracker.");break;
            case history:{
                W p=dialog(window,false,dir,true);
                if(!p.empty())work([this,p]{Report next;next.read(p);target.reset();report=std::move(next);});
                break;
            }
            case rescan:work([this]{
                ctl.say(L"Đang đối chiếu lại các đối tượng đã biết…");
                auto count=report.rescan();
                if(count){
                    auto dest=dir/(guid()+L".itdb");
                    Database copy(dest,true);
                    report.rows.push_back({L"Đối chiếu",L"Phiên gốc",report.path.filename().wstring(),L"",now(),unclear,L"Bản đối chiếu độc lập, giữ nguyên phiên đã lưu"});
                    copy.save(report.rows,0,true,report.partial,report.reason);report.path=dest;
                }
            });break;
            case exportFile:{
                int mode=MessageBoxW(window,L"Xuất bản chia sẻ đã che dữ liệu?\r\nCó = bản chia sẻ. Không = bản cục bộ có đường dẫn thật.\r\nBáo cáo tạo trên máy, không tự gửi.",L"Xuất báo cáo",MB_YESNOCANCEL|MB_ICONINFORMATION);
                if(mode==IDCANCEL)break;
                if(mode==IDYES){
                    Aliases preview;W example;
                    for(auto &row:report.rows){
                        auto masked=preview.hide(row);
                        example+=masked.group+L"    "+masked.action+L"    "+masked.name+L"    "+masked.result+L"\r\n";
                        if(preview.table.size()>=10||example.size()>=500)break;
                    }
                    if(!confirm(window,L"Xem trước một số dòng đã che dữ liệu\r\n\r\n"+example+L"\r\nLưu bản chia sẻ?"))break;
                }
                auto p=dialog(window,true,dir);if(p.empty())break;
                auto output=writeReports(p,report.rows,mode==IDYES,report.partial);
                tell(window,L"Đã lưu tại "+output.wstring()+L"\r\nHãy mở report.html và kiểm tra trước khi chia sẻ.");break;
            }
            case erase:{
                if(report.path.parent_path()!=dir||!plain(report.path.wstring()))throw std::runtime_error("scope");
                if(!confirm(window,L"Xóa lịch sử phiên này? Bộ cài, ứng dụng và báo cáo đã xuất vẫn được giữ."))break;
                Report check;check.read(report.path);
                if(!DeleteFileW(report.path.c_str()))throw std::runtime_error("delete");
                if(report.path.filename().wstring()==interrupted)interrupted.clear();
                report={};refresh();break;
            }
        }
    }
    ~App(){
        if(worker.joinable()){ctl.stop=true;worker.join();}
        for(auto f:{font,bold,title})if(f)DeleteObject(f);
        DeleteObject(background);
    }
};
// Forward only a file selection. No execution, elevation or monitoring is
// reachable from this message. WM_COPYDATA is not an authentication boundary.
constexpr ULONG_PTR selectFileId=0x49545331;
inline bool sameProgram(HWND w){
    DWORD pid=0;
    return w&&GetWindowThreadProcessId(w,&pid)&&pid!=GetCurrentProcessId()&&peer(pid);
}
inline bool forwardSelection(HWND old,const W&path){
    if(!sameProgram(old)||path.empty()||path.size()>=32768)return false;
    HWND sender=CreateWindowExW(0,L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,nullptr,GetModuleHandleW(nullptr),nullptr);
    if(!sender)return false;
    COPYDATASTRUCT data{selectFileId,DWORD((path.size()+1)*sizeof(wchar_t)),const_cast<wchar_t*>(path.c_str())};
    DWORD_PTR result=0;
    auto delivered=SendMessageTimeoutW(old,WM_COPYDATA,(WPARAM)sender,(LPARAM)&data,
        SMTO_ABORTIFHUNG|SMTO_BLOCK|SMTO_ERRORONEXIT,3000,&result);
    DestroyWindow(sender);
    return delivered&&result!=0;
}
inline bool receiveSelection(App&app,HWND sender,const COPYDATASTRUCT*data){
    if(!data||data->dwData!=selectFileId||!data->lpData||data->cbData<4||
       data->cbData>65536||data->cbData%sizeof(wchar_t)||!sameProgram(sender))return false;
    if(app.recording||app.ctl.busy)return true; // keep current work and focus only
    if(!IsWindowEnabled(app.window))return false;
    W path(static_cast<const wchar_t*>(data->lpData),data->cbData/sizeof(wchar_t));
    if(path.back()!=0)return false;
    path.pop_back();
    if(path.find(L'\0')!=W::npos||!plain(path))return false;
    auto ext=lower(fs::path(path).extension().wstring());
    if(ext!=L".exe"&&ext!=L".msi")return false;
    app.select(path);
    return true;
}
static LRESULT CALLBACK windowProc(HWND h,UINT msg,WPARAM w,LPARAM l){
    auto app=(App*)GetWindowLongPtrW(h,GWLP_USERDATA);
    try{
        if(msg==WM_CREATE){
            app=(App*)((CREATESTRUCTW*)l)->lpCreateParams;app->window=h;
            SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)app);app->init();SetTimer(h,1,350,nullptr);return 0;
        }
        if(!app)return DefWindowProcW(h,msg,w,l);
        switch(msg){
            case WM_COPYDATA:
                try{return receiveSelection(*app,(HWND)w,reinterpret_cast<const COPYDATASTRUCT*>(l));}
                catch(...){return FALSE;}
            case WM_GETMINMAXINFO:((MINMAXINFO*)l)->ptMinTrackSize={app->px(1150),app->px(660)};return 0;
            case WM_SIZE:if(w!=SIZE_MINIMIZED&&app->c[table])app->layout();return 0;
            case WM_COMMAND:app->command(LOWORD(w),HIWORD(w));return 0;
            case WM_NOTIFY:app->notify((NMHDR*)l);return 0;
            case WM_TIMER:
                if(app->ctl.busy){
                    W text=app->ctl.read();
                    if(text!=getText(app->c[status]))SetWindowTextW(app->c[status],text.c_str());
                }
                return 0;
            case doneMsg:app->complete();return 0;
            case WM_CTLCOLORSTATIC:{
                HDC dc=(HDC)w;SetBkColor(dc,RGB(244,248,249));SetTextColor(dc,(HWND)l==app->c[header]?RGB(0,105,91):RGB(29,54,63));return (LRESULT)app->background;
            }
            case WM_CLOSE:
                if(app->ctl.busy){
                    if(app->recording&&!confirm(h,L"Dừng theo dõi và lưu? Chọn Không để thu nhỏ và tiếp tục ghi.")){ShowWindow(h,SW_MINIMIZE);return 0;}
                    app->ctl.stop=true;return 0;
                }
                DestroyWindow(h);return 0;
            case WM_DESTROY:PostQuitMessage(0);return 0;
        }
    }catch(const std::exception&e){
        tell(h,L"Không thể thực hiện thao tác. Kiểm tra đường dẫn hoặc quyền truy cập.\r\n"+widen(e.what()),MB_ICONERROR);
        if(msg==WM_CREATE)return -1;
    }
    return DefWindowProcW(h,msg,w,l);
}
inline int ui(int argc,wchar_t**argv){
    if(argc>2){tell(nullptr,L"Chỉ nhận một tệp EXE hoặc MSI.");return 2;}
    if(IsUserAnAdmin()){tell(nullptr,L"Hãy mở InstallTracker ở quyền người dùng thông thường. Chỉ bộ ghi cần quyền quản trị.",MB_ICONWARNING);return 3;}
    Handle mutex(CreateMutexW(nullptr,FALSE,(L"Local\\InstallTracker."+userSid()).c_str()));
    if(!mutex||GetLastError()==ERROR_ALREADY_EXISTS){
        HWND old=nullptr;
        for(int i=0;i<40&&!old;i++){
            old=FindWindowW(cls,nullptr);
            if(!old)Sleep(25);
        }
        if(!sameProgram(old)){
            tell(nullptr,L"Hãy đóng phiên bản đang mở rồi thử lại bằng cùng một bản InstallTracker.",MB_ICONWARNING);
            return 4;
        }
        if(IsIconic(old))ShowWindowAsync(old,SW_RESTORE);
        SetForegroundWindow(old);
        if(argc==2&&!forwardSelection(old,fs::absolute(argv[1]).wstring())){
            tell(nullptr,L"Chưa chuyển được đường dẫn. Hãy dùng Chọn tệp trong cửa sổ đang mở.",MB_ICONWARNING);
            return 4;
        }
        return 0;
    }
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_SYSTEM_AWARE);
    INITCOMMONCONTROLSEX ic{sizeof(ic),ICC_LISTVIEW_CLASSES|ICC_STANDARD_CLASSES};InitCommonControlsEx(&ic);
    App app;app.dpi=GetDpiForSystem();
    WNDCLASSW wc{};wc.lpfnWndProc=windowProc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=cls;
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hbrBackground=app.background;wc.hIcon=LoadIconW(nullptr,IDI_APPLICATION);
    if(!RegisterClassW(&wc))return 5;
    HWND h=CreateWindowExW(0,cls,L"InstallTracker  ·  Theo dõi cài đặt",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,
        CW_USEDEFAULT,CW_USEDEFAULT,app.px(1190),app.px(760),nullptr,nullptr,wc.hInstance,&app);
    if(!h)return 6;
    ShowWindow(h,SW_SHOW);UpdateWindow(h);
    if(argc==2)app.select(argv[1]);
    else try{if(upgrade(h,app.dir,true)){app.interrupted=findInterrupted(app.dir);app.refresh();}}
    catch(...){tell(h,L"Không thể kiểm tra bản cũ. Có thể chọn Nâng cấp để kiểm tra thủ công.");}
    MSG msg{};
    while(GetMessageW(&msg,nullptr,0,0)>0)if(!IsDialogMessageW(h,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}
    return 0;
}
}
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int){
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    int argc=0;auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);if(!argv)return 1;
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    int result=1;try{int mode=it::special(argc,argv);result=mode<0?it::ui(argc,argv):mode;}catch(...){result=20;}
    CoUninitialize();LocalFree(argv);return result;
}
