#pragma once
namespace it {
struct UpgradeDialog {
    std::vector<Candidate> rows;
    W registered;
    HWND list{},note{},backup{};
    bool applied=false;
    static INT_PTR CALLBACK proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
        auto self=reinterpret_cast<UpgradeDialog*>(GetWindowLongPtrW(w,DWLP_USER));
        try{
            if(msg==WM_INITDIALOG){
                self=reinterpret_cast<UpgradeDialog*>(lp);
                SetWindowLongPtrW(w,DWLP_USER,lp);
                self->init(w);return TRUE;
            }
            if(msg==WM_CLOSE||(msg==WM_COMMAND&&LOWORD(wp)==IDCANCEL)){EndDialog(w,0);return TRUE;}
            if(self&&msg==WM_COMMAND&&LOWORD(wp)==IDOK){self->commit(w);return TRUE;}
        }catch(...){tell(w,L"Không thể tiếp tục. Kiểm tra lại các tệp và lệnh chuột phải trước khi thử lại.",MB_ICONWARNING);EndDialog(w,0);return TRUE;}
        return FALSE;
    }
    void init(HWND w){
        SetWindowTextW(w,L"InstallTracker 0.3  ·  Nâng cấp và giữ thành phần");
        auto add=[&](PCWSTR type,PCWSTR text,DWORD style,int id,int x,int y,int width,int height){
            RECT r{x,y,x+width,y+height};MapDialogRect(w,&r);
            HWND h=CreateWindowExW(0,type,text,WS_CHILD|WS_VISIBLE|style,r.left,r.top,r.right-r.left,r.bottom-r.top,w,
                (HMENU)INT_PTR(id),GetModuleHandleW(nullptr),nullptr);
            if(!h)throw std::runtime_error("control");
            SendMessageW(h,WM_SETFONT,(WPARAM)GetStockObject(DEFAULT_GUI_FONT),TRUE);return h;
        };
        add(L"STATIC",L"Chỉ chọn mục muốn xóa hoặc chuyển. Bỏ trống để giữ nguyên. Kéo ngang để xem đường dẫn.",0,10,10,8,441,14);
        list=add(WC_LISTVIEWW,L"",WS_BORDER|LVS_REPORT|WS_TABSTOP|LVS_SHOWSELALWAYS,11,10,26,440,136);
        ListView_SetExtendedListViewStyle(list,LVS_EX_CHECKBOXES|LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER);
        SetWindowTheme(list,L"Explorer",nullptr);
        int i=0;
        for(W label:{L"Thao tác",L"Tệp hoặc thư mục",L"KiB",L"Nhóm / phiên",L"Đường dẫn hiện tại"}){
            LVCOLUMNW col{};col.mask=LVCF_WIDTH|LVCF_TEXT;col.pszText=label.data();col.cx=120;
            ListView_InsertColumn(list,i++,&col);
        }
        i=0;
        for(auto&r:rows){
            W action=r.kind==Part::Verb?L"Chuyển menu":r.kind==Part::Empty?L"Xóa nếu trống":L"Xóa";
            LVITEMW entry{};entry.mask=LVIF_TEXT;entry.iItem=i;entry.pszText=action.data();
            if(ListView_InsertItem(list,&entry)!=i)throw std::runtime_error("list");
            int j=1;
            for(W value:{r.path.filename().wstring(),num((r.size+1023)/1024),r.label,r.path.wstring()}){
                ListView_SetItemText(list,i,j,value.data());++j;
            }
            ++i;
        }
        for(i=0;i<5;i++)ListView_SetColumnWidth(list,i,LVSCW_AUTOSIZE_USEHEADER);
        backup=add(L"BUTTON",L"Sao lưu và kiểm tra từng tệp trước khi xóa (khuyến nghị)",BS_AUTOCHECKBOX|WS_TABSTOP,12,10,166,440,16);
        SendMessageW(backup,BM_SETCHECK,BST_CHECKED,0);
        note=add(L"STATIC",L"Chỉ liệt kê tệp đã xác minh của bản 0.1, 0.1.1 và 0.2. Báo cáo xuất, tệp lạ và ứng dụng khác luôn được giữ.",SS_NOPREFIX,13,10,185,440,24);
        add(L"BUTTON",L"Giữ nguyên",WS_TABSTOP|BS_DEFPUSHBUTTON,IDCANCEL,244,213,90,21);
        add(L"BUTTON",L"Xem trước…",WS_TABSTOP,IDOK,342,213,108,21);
    }
    void commit(HWND w){
        bool migrate=false,files=false;
        std::vector<const Candidate*> chosen;U total=0;
        W preview;
        for(int i=0;i<int(rows.size());++i)if(ListView_GetCheckState(list,i)){
            auto&r=rows[i];
            if(r.kind==Part::Verb)migrate=true;
            else{
                chosen.push_back(&r);total+=r.size;files|=r.kind!=Part::Empty;
                preview+=(r.kind==Part::Empty?L"\r\nNếu trống · ":L"\r\nXóa · ")+r.path.wstring();
            }
        }
        if(!migrate&&chosen.empty()){tell(w,L"Chưa chọn thay đổi nào.");return;}
        if(chosen.size()>12){tell(w,L"Mỗi lần chọn tối đa 12 mục để kiểm tra trong phần xem trước.");return;}
        if(priorMenu()!=registered){tell(w,L"Menu đã thay đổi. Hãy mở lại cửa sổ nâng cấp.");return;}
        for(auto r:chosen)if(r->kind==Part::Package&&r->path.filename()==L"InstallTracker.exe"&&
           !registered.empty()&&!orphanMenu(registered)&&fs::equivalent(registered,r->path)&&!migrate){
            tell(w,L"Menu đang dùng tệp này. Hãy chọn Chuyển menu hoặc giữ tệp chạy cũ.");return;
        }
        fs::path dest;
        if(files&&SendMessageW(backup,BM_GETCHECK,0,0)==BST_CHECKED)dest=home()/(L"Backup-"+guid());
        if(migrate)preview=L"Chuyển menu sang "+exe()+L"\r\n"+preview;
        if(files)preview+=dest.empty()?W(L"\r\n\r\nXÓA VĨNH VIỄN, không qua Thùng rác."):L"\r\n\r\nBản sao tại "+dest.wstring();
        if(!confirm(w,L"Áp dụng các thay đổi sau?  ·  "+num(total)+L" byte đã chọn\r\n"+preview))return;
        if(!dest.empty())privateFolder(dest,true);
        if(migrate){menu(true);if(priorMenu()!=exe())throw std::runtime_error("menu");}
        W skipped;U removed=0;
        for(bool dirs:{false,true})for(auto r:chosen)if((r->kind==Part::Empty)==dirs){
            try{if(discard(*r,dest)){++removed;continue;}}catch(...){}
            skipped+=L"\r\n"+r->path.wstring();
        }
        applied=true;
        W summary=L"Đã xóa "+num(removed)+L" / "+num(chosen.size())+L" mục.";
        if(migrate)summary+=L"\r\nĐã chuyển menu sang bản mới.";
        if(!dest.empty())summary+=L"\r\nBản sao tại "+dest.wstring();
        if(!skipped.empty())summary+=L"\r\nGiữ lại do thay đổi, đang dùng hoặc chưa trống"+skipped;
        tell(w,summary);EndDialog(w,1);
    }
    void show(HWND owner){
        struct {DLGTEMPLATE d;WORD menuName,windowClass,title;} t{};
        t.d.style=WS_POPUP|WS_CAPTION|WS_SYSMENU|DS_MODALFRAME|DS_CENTER;
        t.d.cx=460;t.d.cy=243;
        if(DialogBoxIndirectParamW(GetModuleHandleW(nullptr),&t.d,owner,proc,(LPARAM)this)==-1)throw std::runtime_error("dialog");
    }
};
inline bool upgrade(HWND owner,const fs::path&logs,bool startup){
    W registered=priorMenu();fs::path base;
    if(!registered.empty()&&plain(registered)&&fs::is_regular_file(registered)&&!fs::equivalent(registered,exe())){
        auto candidate=fs::path(registered).parent_path();
        if(!oldVersion(candidate).empty())base=candidate;
    }
    if(startup){
        if(base.empty()||!confirm(owner,L"Phát hiện InstallTracker cũ tại "+base.wstring()+L"\r\nXem tùy chọn giữ thành phần và chuyển menu sang 0.3?"))return false;
    }else{
        int pick=MessageBoxW(owner,L"Có · Chọn thư mục chứa InstallTracker.exe bản 0.1, 0.1.1 hoặc 0.2.\r\nKhông · Chỉ xem lịch sử cũ trong thư mục lưu đang chọn.\r\nHủy · Giữ nguyên.",
            L"Nâng cấp InstallTracker",MB_YESNOCANCEL|MB_ICONQUESTION);
        if(pick==IDCANCEL)return false;
        if(pick==IDYES){base=dialog(owner,true,base);if(base.empty())return false;}
        else base.clear();
    }
    if(!base.empty()&&oldVersion(base).empty()){tell(owner,L"Hãy chọn thư mục khác chứa bản cũ nguyên gốc.");return false;}
    UpgradeDialog ui{upgradePlan(base,logs,registered),registered};
    if(ui.rows.empty()){tell(owner,L"Không có mục cũ đủ điều kiện trong phạm vi đã chọn.");return false;}
    ui.show(owner);return ui.applied;
}
}
