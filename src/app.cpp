#include "engine.hpp"
#include "privilege.hpp"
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
enum ID{pick=101,track,normal,cancel,folder,addVerb,removeVerb,history,exportFile,rescan,erase,stopNow,more,hold,extend,query,table,detail,header,sub,status,location,scope,prior,maintain,navHome,navLog,navReport,navTools,recent,openRecent,resetFolder,relocateTool};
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
#include "relocate.hpp"
#include "desktop_history.hpp"
#include "desktop_paint.hpp"
namespace it {
struct App {
    HWND window=nullptr;
    HWND c[160]{};
    HFONT font=nullptr,bold=nullptr,title=nullptr,captionFont=nullptr,headline=nullptr;
    HBRUSH background=nullptr;
    HIMAGELIST rowHeight=nullptr;
    Colors color;
    int dpi=96,width=1100,height=690,margin=28,top=130,bar=64,bottom=40,hero=190,rowStep=84;
    ID page=navHome;
    fs::path dir;
    std::unique_ptr<Selection> target;
    Report report;
    std::vector<size_t> display;
    std::vector<Recent> sessions;
    Control ctl;
    std::thread worker;
    bool recording=false,fallback=false,limited=false,ready=false,missingMenu=false;
    W error,interrupted;
    int px(int x)const{return MulDiv(x,dpi,96);}
    HFONT type(int height,int weight){
        return CreateFontW(-px(height),0,0,0,weight,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
    }
    void changeFonts(int next){
        int previousDpi=dpi;dpi=next;
        auto old={font,bold,title,captionFont,headline};
        font=type(14,400);bold=type(15,600);title=type(25,600);captionFont=type(13,400);headline=type(19,600);
        for(auto control:c)if(control)SendMessageW(control,WM_SETFONT,(WPARAM)font,TRUE);
        for(auto f:old)if(f)DeleteObject(f);
        auto prev=rowHeight;
        rowHeight=ImageList_Create(1,px(32),ILC_COLOR32,1,0);
        for(int id:{table,recent})if(c[id])ListView_SetImageList(c[id],rowHeight,LVSIL_SMALL);
        if(prev)ImageList_Destroy(prev);
        if(c[table]&&previousDpi!=dpi){
            for(int i=0;i<8;i++){
                int oldWidth=ListView_GetColumnWidth(c[table],i);
                ListView_SetColumnWidth(c[table],i,MulDiv(oldWidth,dpi,previousDpi));
            }
        }
    }
    HWND make(ID id,PCWSTR kind,PCWSTR label,DWORD style=0){
        HWND h=CreateWindowExW(0,kind,label,WS_CHILD|style,0,0,1,1,window,
            (HMENU)INT_PTR(id),GetModuleHandleW(nullptr),nullptr);
        if(!h)throw std::runtime_error("control");
        c[id]=h;SendMessageW(h,WM_SETFONT,(WPARAM)font,TRUE);return h;
    }
    void button(DRAWITEMSTRUCT&b){
        int i=int(b.CtlID);bool nav=i>=navHome&&i<=navTools;
        bool active=i==page,pressed=b.itemState&ODS_SELECTED,off=b.itemState&ODS_DISABLED;
        POINT point{};GetCursorPos(&point);ScreenToClient(b.hwndItem,&point);
        bool hover=PtInRect(&b.rcItem,point)&&!off;
        bool primary=i==track||i==stopNow||i==openRecent||(i==pick&&!(GetWindowLongPtrW(c[track],GWL_STYLE)&WS_VISIBLE));
        auto&k=color;Drawing g{b.hDC,dpi};
        auto bg=nav?k.navy:(i==pick&&primary?k.paper:
             i==folder||i==resetFolder||i==maintain||i==addVerb||i==removeVerb||i==relocateTool||
             i==track||i==normal||i==cancel||i==more||i==hold||i==extend?k.paper:k.canvas);
        g.fill(b.rcItem,bg);
        COLORREF surface=nav?(active||hover?k.tab:k.navy):off?k.canvas:pressed?k.ink:primary?k.teal:hover?k.mint:k.paper;
        COLORREF fg=off?(nav?k.mutedNav:k.disabled):nav?(active?k.onDark:k.mutedNav):primary||pressed?k.paper:i==erase?k.rust:hover?k.teal:k.ink;
        g.round(b.rcItem,surface,nav||primary?surface:hover?k.teal:k.line,7);
        RECT r=b.rcItem;
        if(nav&&active){r.left+=px(16);r.right-=px(16);r.top=r.bottom-px(3);g.fill(r,k.highlight);}
        r=b.rcItem;
        auto old=SelectObject(b.hDC,primary?bold:font);SetTextColor(b.hDC,fg);SetBkMode(b.hDC,TRANSPARENT);
        auto label=getText(b.hwndItem);
        DrawTextW(b.hDC,label.c_str(),-1,&r,DT_VCENTER|DT_CENTER|DT_SINGLELINE|DT_NOPREFIX|DT_END_ELLIPSIS);
        SelectObject(b.hDC,old);
        if(b.itemState&ODS_FOCUS){InflateRect(&r,-px(4),-px(4));DrawFocusRect(b.hDC,&r);}
    }
    void render(HDC dc){
        auto&k=color;Drawing g{dc,dpi};auto w=width,h=height,m=margin;
        int span=w-2*m;
        g.box(0,0,w+1,h+1,k.canvas);
        g.box(0,0,w+1,bar,k.navy);
        auto icon=(HICON)LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(101),IMAGE_ICON,px(34),px(34),LR_SHARED);
        if(icon)DrawIconEx(dc,px(m),px((bar-34)/2),icon,px(34),px(34),0,nullptr,DI_NORMAL);
        g.text(L"InstallTracker",headline,k.onDark,m+43,0,148,bar);
        if(w>=900)g.text(L"Bản thử nghiệm 0.3",captionFont,k.mutedNav,w-m-165,0,165,bar,DT_RIGHT);
        bool busy=ctl.busy,selected=!busy&&!!target,view=page==navReport&&!busy&&!report.rows.empty();
        W name=busy?(recording?L"Theo dõi trực tiếp":L"Đang xử lý"):
            page==navTools?L"Công cụ và thiết lập":page==navLog?L"Lịch sử theo dõi":
            view?L"Báo cáo phiên":selected?L"Kiểm tra bộ cài":L"Theo dõi cài đặt";
        if(view&&!report.rows.front().name.empty()&&report.rows.front().group==L"Phiên")
            name=leaf(report.rows.front().name);
        g.text(name,title,k.ink,m,bar,(view?span-355:span-315),top-bar);
        if(busy){
            g.panel(m,top,span,h-top-bottom-4,k.paper,k.line);
            g.text(recording?L"Trạng thái bộ ghi":L"Trạng thái",headline,k.teal,m+22,top+14,span-44,32);
            g.text(recording?L"Dừng ghi vẫn để bộ cài tiếp tục chạy. Bạn có thể thu nhỏ cửa sổ này.":L"Vui lòng đợi trong khi ứng dụng xử lý dữ liệu.",font,k.subtle,m+22,h-bottom-51,span-44,32);
        }else if(page==navTools){
            W menuText=missingMenu?L"Lệnh cũ trỏ đến tệp đã mất. Chọn Sửa menu.":L"Thêm lệnh “Cài đặt và theo dõi” cho EXE và MSI.";
            const W labels[]={L"Thư mục lịch sử",L"Menu chuột phải",L"Nâng cấp InstallTracker",L"Vị trí Discord · Thử nghiệm"};
            const W notes[]={dir.wstring(),menuText,L"Chọn tệp cũ để dọn hoặc giữ lại lịch sử.",L"Chuyển chương trình hoặc dữ liệu sang ổ khác."};
            for(int i=0;i<4;i++){
                int y=top+i*rowStep,mid=y+(rowStep-8)/2;
                g.panel(m,y,span,rowStep-8,k.paper,k.line);
                g.text(labels[i],bold,k.ink,m+18,mid-22,span-309,21);
                g.text(notes[i],font,k.subtle,m+18,mid+1,span-309,21);
            }
        }else if(view){
            g.panel(m,top,span,76,k.paper,k.line);
            int split=m+std::clamp(span/5,135,205);
            g.text(L"Chất lượng ghi",captionFont,k.subtle,m+16,top+10,split-m-20,22);
            g.text(report.partial?L"Ghi một phần":L"Đã lưu",bold,report.partial?k.rust:k.teal,m+16,top+32,split-m-20,28);
            g.box(split,top+12,1,52,k.line);
            g.panel(m,top+87,154,34,k.paper,k.line,6);
            g.panel(m+166,top+87,span-166,34,k.paper,k.line,6);
            g.panel(m,h-bottom-proofHeight(),span,proofHeight()-4,k.paper,k.line,8);
        }else{
            int t=top;
            if(page==navHome){
                g.panel(m,t,span,hero,k.paper,k.line);
                if(!selected){
                    int center=t+hero/2;
                    g.panel(m+24,center-32,64,64,k.mint,k.mint,17);
                    g.upload(m+41,center-15,k.teal);
                    g.text(L"Thả bộ cài vào đây",headline,k.ink,m+110,center-42,span-315,32);
                    g.text(L"Chọn một tệp EXE hoặc MSI để xem thông tin trước khi chạy.",font,k.subtle,m+110,center-7,span-314,22);
                    g.text(L"Việc chọn tệp chưa bắt đầu cài đặt.",captionFont,k.teal,m+110,center+19,span-314,22);
                }else{
                    g.text(leaf(target->path),headline,k.ink,m+18,t+9,span-36,31);
                    g.text(L"Cài đặt thật trên máy. Bộ ghi xin quyền quản trị riêng.",captionFont,k.subtle,m+20,t+hero-50,span-468,30);
                }
                t+=hero+8;
                g.text(L"Phiên gần đây",headline,k.ink,m,t,span-196,43);
                t+=43;
            }
            int available=h-bottom-t-3;
            g.panel(m,t,span,available,k.paper,k.line);
            if(sessions.empty()){
                int center=t+available/2;
                g.text(limited?L"Chưa đọc được lịch sử":L"Chưa có phiên trong thư mục này",bold,k.ink,m+12,center-(available>72?26:11),span-24,22,DT_CENTER);
                if(available>72)g.text(L"Mở tệp .itdb đã lưu hoặc bắt đầu theo dõi một bộ cài.",font,k.subtle,m+14,center+2,span-28,22,DT_CENTER);
            }
        }
        W foot;
        if(fallback)foot=L"Không truy cập được nơi lưu cũ. Đang dùng thư mục mặc định.";
        else if(missingMenu&&!view)foot=L"Sửa menu cũ trong Công cụ";
        else if(view)foot=num(display.size())+L" / "+num(report.rows.size())+L" dòng";
        else if(!interrupted.empty())foot=L"Có phiên gián đoạn";
        else if(limited)foot=L"Chỉ hiện một phần lịch sử";
        else foot=L"Lưu trên máy";
        int fw=fallback?450:missingMenu?240:limited?188:170;
        g.text(foot,captionFont,fallback||missingMenu||limited||!interrupted.empty()?k.rust:k.teal,m,h-bottom,fw,bottom);
        g.text(dir.wstring(),captionFont,k.subtle,m+fw,h-bottom,span-fw,bottom,DT_RIGHT);
    }
    int proofHeight()const{return std::clamp(height/7,72,126);}
    void layout(){
        if(!ready)return;
        RECT r{};GetClientRect(window,&r);
        width=MulDiv(r.right,96,dpi);height=MulDiv(r.bottom,96,dpi);
        int w=width,h=height;
        bool compact=h<570;
        margin=w<920?16:28;bar=compact?50:62;top=bar+(compact?54:72);bottom=compact?29:38;
        auto m=margin,t=top,span=w-m*2;
        bool busy=ctl.busy,selected=!busy&&!!target;
        hero=selected?(compact?184:202):std::clamp(h/4,114,188);
        rowStep=std::clamp((h-t-bottom)/4,60,99);
        std::array<bool,160> visible{};
        auto place=[&](ID id,int x,int y,int cx,int cy){
            visible[id]=true;
            SetWindowPos(c[id],nullptr,px(x),px(y),px(std::max(1,cx)),px(std::max(1,cy)),SWP_NOACTIVATE|SWP_NOZORDER|SWP_SHOWWINDOW);
        };
        int navW=w<870?95:117;
        for(int id=navHome;id<=navTools;id++)place(ID(id),m+193+(id-navHome)*navW,(bar-36)/2,navW-5,36);
        int actions=bar+(top-bar-34)/2;
        if(busy){
            if(!recording)place(status,m+22,t+50,span-44,h-bottom-t-110);
            if(recording){
                place(stopNow,w-m-156,actions,156,34);
                int base=h-bottom-104;
                place(more,m+21,base,148,37);place(hold,m+180,base,161,37);place(extend,m+352,base,196,37);
                place(status,m+22,t+50,span-44,base-t-59);
            }
            else place(cancel,w-m-107,actions,107,34);
        }else if(page==navTools){
            int right=w-m-18;
            for(int i=0;i<4;i++){
                int y=t+i*rowStep+(rowStep-8-34)/2;
                if(i==0){place(resetFolder,right-254,y,114,34);place(folder,right-132,y,132,34);}
                if(i==1){place(removeVerb,right-254,y,114,34);place(addVerb,right-132,y,132,34);}
                if(i==2)place(maintain,right-168,y,168,34);
                if(i==3)place(relocateTool,right-168,y,168,34);
            }
        }else if(page==navReport){
            place(rescan,w-m-339,actions,96,34);place(exportFile,w-m-234,actions,129,34);place(erase,w-m-96,actions,96,34);
            int split=m+std::clamp(span/5,135,205);
            place(status,split+15,t+8,w-m-split-25,60);
            place(scope,m+2,t+91,150,254);place(query,m+177,t+93,span-192,24);
            place(table,m,t+132,span,h-bottom-proofHeight()-t-142);
            place(detail,m+14,h-bottom-proofHeight()+7,span-28,proofHeight()-18);
        }else{
            if(page==navHome){
                place(prior,w-m-219,actions,219,34);
                if(!selected)place(pick,w-m-185,t+hero/2-21,159,42);
                else {
                    place(pick,w-m-323,actions,96,34);
                    place(status,m+18,t+43,span-36,hero-103);
                    place(track,w-m-197,t+hero-53,175,36);place(normal,w-m-353,t+hero-53,146,36);place(cancel,w-m-441,t+hero-53,78,36);
                }
                t+=hero+8;
                place(history,w-m-157,t+4,157,34);t+=43;
            }else{
                place(history,w-m-303,actions,157,34);place(openRecent,w-m-136,actions,136,34);
            }
            if(!sessions.empty()){
                place(recent,m+9,t+6,span-18,h-bottom-t-15);
                int cols[]={std::max(194,span-498),192,136,123};
                for(int i=0;i<4;i++)ListView_SetColumnWidth(c[recent],i,px(cols[i]));
            }
        }
        for(int id=pick;id<=relocateTool;id++)if(c[id]&&!visible[id])ShowWindow(c[id],SW_HIDE);
        InvalidateRect(window,nullptr,FALSE);
        for(int i=navHome;i<=navTools;i++)InvalidateRect(c[i],nullptr,TRUE);
    }
    void init(){
        color.setup();background=CreateSolidBrush(color.paper);
        changeFonts(int(GetDpiForWindow(window)));
        for(auto &[id,text]:std::vector<std::pair<ID,W>>{
            {navHome,L"Theo dõi"},{navLog,L"Lịch sử"},{navReport,L"Báo cáo"},{navTools,L"Công cụ"},
            {pick,L"Chọn bộ cài…"},{prior,L"Chọn tệp để so sánh…"},{track,L"Theo dõi và cài đặt"},{normal,L"Chạy bình thường"},{cancel,L"Hủy"},
            {history,L"Mở lịch sử…"},{openRecent,L"Mở phiên"},
            {rescan,L"Quét lại"},{exportFile,L"Xuất báo cáo…"},{erase,L"Xóa phiên"},
            {stopNow,L"Dừng và lưu"},{more,L"Ghi thêm 60 giây"},{hold,L"Đến khi tôi dừng"},{extend,L"Gia hạn lên 120 phút"},
            {folder,L"Đổi thư mục…"},{resetFolder,L"Mặc định"},{addVerb,L"Thêm menu"},{removeVerb,L"Gỡ menu"},
            {maintain,L"Quản lý bản cũ…"},{relocateTool,L"Chuyển Discord…"}}){
            auto button=make(id,L"BUTTON",text.c_str(),WS_TABSTOP|BS_OWNERDRAW);
            SetWindowSubclass(button,hoverButton,1,0);
        }
        make(status,L"EDIT",L"",ES_MULTILINE|ES_READONLY|WS_VSCROLL|WS_TABSTOP);
        make(scope,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP);
        for(auto label:{L"Tất cả",L"Phiên",L"Tiến trình",L"Tệp",L"Sổ đăng ký",L"Mạng",L"Gói MSI",L"Sản phẩm",L"Cấu hình",L"Đối chiếu"})
            SendMessageW(c[scope],CB_ADDSTRING,0,(LPARAM)label);
        SendMessageW(c[scope],CB_SETCURSEL,0,0);
        make(query,L"EDIT",L"",WS_TABSTOP|ES_AUTOHSCROLL);
        SendMessageW(c[query],EM_SETCUEBANNER,TRUE,(LPARAM)L"Tìm đường dẫn, tiến trình, kết quả hoặc bằng chứng   (Ctrl + F)");
        auto createList=[&](ID id,bool virtualList,std::vector<std::pair<W,int>> cols){
            auto list=make(id,WC_LISTVIEWW,L"",LVS_REPORT|LVS_SINGLESEL|LVS_SHOWSELALWAYS|LVS_SHAREIMAGELISTS|WS_TABSTOP|(virtualList?LVS_OWNERDATA:0));
            SetWindowTheme(list,L"Explorer",nullptr);
            ListView_SetExtendedListViewStyle(list,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER|LVS_EX_LABELTIP);
            ListView_SetImageList(list,rowHeight,LVSIL_SMALL);
            ListView_SetTextColor(list,color.ink);ListView_SetTextBkColor(list,color.paper);ListView_SetBkColor(list,color.paper);
            int i=0;
            for(auto &[label,width]:cols){
                LVCOLUMNW item{};item.mask=LVCF_TEXT|LVCF_WIDTH;item.pszText=label.data();item.cx=px(width);
                ListView_InsertColumn(list,i,&item);++i;
            }
        };
        createList(table,true,{{L"Nhóm",110},{L"Thao tác",125},{L"Đối tượng",326},{L"Kết quả",158},{L"Cuối phiên",135},{L"Bằng chứng",120},{L"Lần",66},{L"Byte",100}});
        createList(recent,false,{{L"Bộ cài",300},{L"Bắt đầu · giờ máy",192},{L"Trạng thái",136},{L"Dung lượng",123}});
        make(detail,L"EDIT",L"",ES_MULTILINE|ES_READONLY|WS_VSCROLL|WS_TABSTOP);
        dir=savedFolder(fallback);privateFolder(dir,false);
        ready=true;DragAcceptFiles(window,TRUE);updateMenuState();reload();refresh();
    }
    void updateMenuState(){
        try{missingMenu=orphanMenu(priorMenu());}catch(...){missingMenu=false;}
        SetWindowTextW(c[addVerb],missingMenu?L"Sửa menu":L"Thêm menu");
    }
    void reload(){
        sessions=recentIndex(dir,interrupted,limited);
        displayRecent();
    }
    void displayRecent(){
        HWND h=c[recent];ListView_DeleteAllItems(h);
        int i=0;
        for(auto &rec:sessions){
            LVITEMW item{};item.mask=LVIF_TEXT;item.iItem=i;item.pszText=rec.app.data();
            if(ListView_InsertItem(h,&item)!=i)throw std::runtime_error("index");
            ListView_SetItemText(h,i,1,rec.time.data());ListView_SetItemText(h,i,2,rec.state.data());
            ListView_SetItemText(h,i,3,rec.size.data());++i;
        }
        if(i)ListView_SetItemState(h,0,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);
        EnableWindow(c[openRecent],i>0);
    }
    void navigate(ID next){
        if(ctl.busy||(next==navReport&&report.rows.empty()))return;
        if(next==navLog)reload();
        page=next;layout();
        if(GetFocus()&&!IsWindowVisible(GetFocus()))SetFocus(c[next]);
    }
    void openSaved(const fs::path&p){
        if(p.empty()||ctl.busy)return;
        work([this,p]{ctl.say(L"Đang mở dữ liệu cục bộ…");Report next;next.read(p);target.reset();report=std::move(next);});
    }
    void drop(HDROP h){
        struct DragGuard {HDROP drop;~DragGuard(){DragFinish(drop);}} guard{h};
        if(ctl.busy||recording||!IsWindowEnabled(window))return;
        if(DragQueryFileW(h,0xffffffff,nullptr,0)!=1){tell(window,L"Thả một bộ cài EXE hoặc MSI mỗi lần.");return;}
        W path(32768,0);
        auto n=DragQueryFileW(h,0,path.data(),UINT(path.size()));
        if(!n||n>=path.size()-1)return;path.resize(n);
        select(path);
    }
    void filter(){
        if(ctl.busy)return;
        W qtext=lower(getText(c[query])),category=getText(c[scope]);
        display.clear();InvalidateRect(window,nullptr,FALSE);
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
        if(hdr->idFrom==recent&&!ctl.busy){
            if(hdr->code==LVN_ITEMCHANGED)EnableWindow(c[openRecent],ListView_GetNextItem(c[recent],-1,LVNI_SELECTED)>=0);
            if((hdr->code==NM_DBLCLK&&reinterpret_cast<NMITEMACTIVATE*>(hdr)->iItem>=0)||hdr->code==NM_RETURN)PostMessageW(window,WM_COMMAND,openRecent,0);
            return;
        }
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
        for(int i=navHome;i<=navTools;i++)EnableWindow(c[i],!busy&&(i!=navReport||!report.rows.empty()));
        EnableWindow(c[track],!busy&&!!target);EnableWindow(c[normal],!busy&&!!target);
        EnableWindow(c[extend],ctl.minutes<120);EnableWindow(c[stopNow],!ctl.stop);
        EnableWindow(c[cancel],!recording);
        if(busy){SetWindowTextW(c[status],ctl.read().c_str());layout();return;}
        SetWindowTextW(c[pick],target?L"Đổi tệp…":L"Chọn bộ cài…");
        SetWindowTextW(c[prior],ctl.compareFile.empty()?L"Chọn tệp để so sánh…":(L"So sánh · "+leaf(ctl.compareFile)).c_str());
        W text;
        if(target){
            text=target->path+L"\r\n"+(target->msi?L"MSI":L"EXE")+L"   ·   "+readableBytes(target->size)+
                L"   ·   "+target->publisher+L"   ·   "+target->sign+L"\r\nSHA-256   "+target->hash+
                L"\r\nGhi tiêu chuẩn · 60 phút hoặc 512 MiB. Chữ ký hợp lệ không bảo đảm an toàn.";
            if(!ctl.compareFile.empty())text+=L"\r\nTệp cần so sánh · "+ctl.compareFile;
        }else if(!report.rows.empty())text=report.overview();
        if(page==navReport&&report.rows.empty())page=navHome;
        SetWindowTextW(c[status],text.c_str());filter();layout();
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
        if(p.empty()||ctl.busy)return;
        auto ext=lower(fs::path(p).extension().wstring());
        if((ext!=L".exe"&&ext!=L".msi")||!plain(p)){
            tell(window,L"Chỉ chọn một bộ cài EXE hoặc MSI trên ổ cục bộ, ngoài thư mục liên kết.");return;
        }
        page=navHome;
        work([this,p]{ctl.say(L"Đang tính SHA-256 và xác minh chữ ký ngoại tuyến…");
            target.reset();report={};auto file=std::make_unique<Selection>(p,&ctl.stop);
            if(!ctl.stop)target=std::move(file);});
    }
    void complete(){
        if(worker.joinable())worker.join();
        bool showError=!error.empty()&&(recording||!ctl.stop);
        if(recording)ctl.compareFile.clear();
        ctl.busy=false;recording=false;
        reload();page=!report.rows.empty()&&!target?navReport:navHome;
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
            case navHome:case navLog:case navReport:case navTools:navigate(ID(id));break;
            case openRecent:{
                int index=ListView_GetNextItem(c[recent],-1,LVNI_SELECTED);
                if((page==navHome||page==navLog)&&size_t(index)<sessions.size())openSaved(sessions[index].path);
                break;
            }
            case relocateTool:relocate(window);break;
            case resetFolder:chooseFolder(home());fallback=false;dir=home();reload();refresh();break;
            case maintain:
                if(upgrade(window,dir,false)){
                    if(!report.path.empty()&&!fs::exists(report.path)){report={};filter();}
                    updateMenuState();reload();refresh();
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
                if(page==navHome&&target)work([this]{
                    report={};runCapture(window,ctl,report,*target,dir);target.reset();
                },true);
                break;
            case normal:
                if(page==navHome&&target&&target->same()){startExe(target->path,L"");target.reset();refresh();}
                else tell(window,L"Tệp đã thay đổi. Hãy chọn lại.",MB_ICONWARNING);
                break;
            case cancel:target.reset();refresh();break;
            case folder:{
                auto p=dialog(window,true,dir);if(p.empty())break;
                fs::path next(p);
                if(next.filename()!=L"InstallTracker")next/=L"InstallTracker";
                chooseFolder(next);dir=next;fallback=false;reload();refresh();break;
            }
            case addVerb:case removeVerb:
                if(id==addVerb&&migration::contains(fs::temp_directory_path(),fs::path(exe()))&&
                    !confirm(window,L"Chương trình đang nằm trong thư mục tạm. Lệnh chuột phải có thể hỏng khi đóng trình giải nén. Nên giải nén vào thư mục cố định hoặc dùng bộ cài. Vẫn đăng ký từ đây?"))break;
                menu(id==addVerb);updateMenuState();InvalidateRect(window,nullptr,FALSE);
                tell(window,id==addVerb?L"Đã đăng ký cho tài khoản này. Nhấp chuột phải rồi chọn Hiển thị thêm tùy chọn.":L"Đã gỡ lệnh của InstallTracker.");break;
            case history:{
                W p=dialog(window,false,dir,true);
                openSaved(p);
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
                report={};reload();page=navLog;refresh();break;
            }
        }
    }
    ~App(){
        if(worker.joinable()){ctl.stop=true;worker.join();}
        if(rowHeight)ImageList_Destroy(rowHeight);
        for(auto f:{font,bold,title,captionFont,headline})if(f)DeleteObject(f);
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
            case WM_GETMINMAXINFO:((MINMAXINFO*)l)->ptMinTrackSize={app->px(778),app->px(479)};return 0;
            case WM_DROPFILES:app->drop((HDROP)w);return 0;
            case WM_DRAWITEM:if(w&&l){app->button(*reinterpret_cast<DRAWITEMSTRUCT*>(l));return TRUE;}break;
            case WM_DPICHANGED:{
                if(!app->ready)break;
                auto s=(RECT*)l;
                app->changeFonts(HIWORD(w));
                SetWindowPos(h,nullptr,s->left,s->top,s->right-s->left,s->bottom-s->top,SWP_NOACTIVATE|SWP_NOZORDER);
                app->layout();return 0;
            }
            case WM_ERASEBKGND:return 1;
            case WM_PRINTCLIENT:if(app->ready){app->render((HDC)w);return 0;}break;
            case WM_PAINT:{
                PAINTSTRUCT paint{};auto dc=BeginPaint(h,&paint);
                if(app->ready)app->render(dc);
                EndPaint(h,&paint);return 0;
            }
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
            case WM_CTLCOLOREDIT:case WM_CTLCOLORSTATIC:{
                HDC dc=(HDC)w;SetBkColor(dc,app->color.paper);SetTextColor(dc,app->color.ink);return (LRESULT)app->background;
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
    int handoff=desktopEntry(argc,argv);if(handoff>=0)return handoff;
    if(argc>2){tell(nullptr,L"Chỉ nhận một tệp EXE hoặc MSI.");return 2;}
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

    INITCOMMONCONTROLSEX ic{sizeof(ic),ICC_LISTVIEW_CLASSES|ICC_STANDARD_CLASSES};InitCommonControlsEx(&ic);
    App app;app.dpi=GetDpiForSystem();
    WNDCLASSW wc{};wc.lpfnWndProc=windowProc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=cls;
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(wc.hInstance,MAKEINTRESOURCEW(101));
    if(!RegisterClassW(&wc))return 5;
    RECT workArea{};SystemParametersInfoW(SPI_GETWORKAREA,0,&workArea,0);
    int availW=workArea.right-workArea.left,availH=workArea.bottom-workArea.top;
    int winW=std::min(app.px(1200),availW),winH=std::min(app.px(760),availH);
    HWND h=CreateWindowExW(0,cls,L"InstallTracker  ·  Theo dõi cài đặt",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,
        workArea.left+(availW-winW)/2,workArea.top+(availH-winH)/2,winW,winH,nullptr,nullptr,wc.hInstance,&app);
    if(!h)return 6;
    ShowWindow(h,SW_SHOW);UpdateWindow(h);
    if(argc==2)app.select(argv[1]);
    else try{if(upgrade(h,app.dir,true)){app.updateMenuState();app.reload();app.refresh();}}
    catch(...){tell(h,L"Không thể kiểm tra bản cũ. Chọn Công cụ → Quản lý bản cũ để kiểm tra thủ công.");}
    MSG msg{};
    while(GetMessageW(&msg,nullptr,0,0)>0){
        if(msg.message==WM_KEYDOWN&&!app.ctl.busy&&IsWindowEnabled(h)&&(GetKeyState(VK_CONTROL)&0x8000)){
            if(msg.wParam=='O'){PostMessageW(h,WM_COMMAND,pick,0);continue;}
            if(msg.wParam=='F'&&app.page==navReport){SetFocus(app.c[query]);continue;}
            if(msg.wParam>='1'&&msg.wParam<='4'){PostMessageW(h,WM_COMMAND,navHome+(msg.wParam-'1'),0);continue;}
        }
        if(msg.message==WM_KEYDOWN&&msg.wParam==VK_RETURN&&GetFocus()==app.c[recent]){
            PostMessageW(h,WM_COMMAND,openRecent,0);continue;
        }
        if(!IsDialogMessageW(h,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}
    }
    return 0;
}
}
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    int argc=0;auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);if(!argv)return 1;
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    int result=1;try{int mode=it::special(argc,argv);result=mode<0?it::ui(argc,argv):mode;}catch(...){result=20;}
    CoUninitialize();LocalFree(argv);return result;
}
