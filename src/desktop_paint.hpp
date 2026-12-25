#pragma once
namespace it {
struct Colors {
    COLORREF navy=RGB(17,43,54),paper=RGB(255,255,255),canvas=RGB(242,246,247),line=RGB(213,225,228),
        ink=RGB(16,45,55),subtle=RGB(75,100,111),teal=RGB(5,113,101),mint=RGB(221,246,239),
        tab=RGB(30,66,78),onDark=RGB(246,255,255),mutedNav=RGB(193,215,222),highlight=RGB(104,224,193),
        rust=RGB(162,60,23),warnBg=RGB(255,240,224),disabled=RGB(105,123,130);
    void setup(){
        HIGHCONTRASTW hc{sizeof(hc)};
        if(SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0)&&(hc.dwFlags&HCF_HIGHCONTRASTON)){
            paper=canvas=navy=GetSysColor(COLOR_WINDOW);line=ink=subtle=mutedNav=rust=teal=GetSysColor(COLOR_WINDOWTEXT);
            mint=warnBg=GetSysColor(COLOR_WINDOW);disabled=GetSysColor(COLOR_GRAYTEXT);
            onDark=GetSysColor(COLOR_WINDOWTEXT);tab=GetSysColor(COLOR_WINDOW);highlight=GetSysColor(COLOR_HIGHLIGHT);
        }
    }
};
struct Drawing {
    HDC dc;int dpi;
    int px(int n)const{return MulDiv(n,dpi,96);}
    RECT bounds(int x,int y,int w,int h)const{return {px(x),px(y),px(x+w),px(y+h)};}
    void fill(RECT r,COLORREF color){
        SetDCBrushColor(dc,color);FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
    }
    void box(int x,int y,int w,int h,COLORREF color){fill(bounds(x,y,w,h),color);}
    void round(RECT r,COLORREF color,COLORREF edge,int radius){
        auto b=SelectObject(dc,GetStockObject(DC_BRUSH)),p=SelectObject(dc,GetStockObject(DC_PEN));
        SetDCBrushColor(dc,color);SetDCPenColor(dc,edge);
        RoundRect(dc,r.left,r.top,r.right,r.bottom,px(radius*2),px(radius*2));
        SelectObject(dc,p);SelectObject(dc,b);
    }
    void panel(int x,int y,int w,int h,COLORREF color,COLORREF edge,int radius=10){
        round(bounds(x,y,w,h),color,edge,radius);
    }
    void text(const W&s,HFONT face,COLORREF color,int x,int y,int w,int h,UINT align=DT_LEFT){
        if(w<=0||h<=0)return;
        auto r=bounds(x,y,w,h);
        auto old=SelectObject(dc,face);SetTextColor(dc,color);SetBkMode(dc,TRANSPARENT);
        DrawTextW(dc,s.c_str(),int(s.size()),&r,align|DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|DT_END_ELLIPSIS);
        SelectObject(dc,old);
    }
    void upload(int x,int y,COLORREF color){
        HPEN pen=CreatePen(PS_SOLID,px(2),color);
        auto old=SelectObject(dc,pen);
        auto trace=[&](std::initializer_list<POINT> points){
            bool first=true;
            for(auto v:points){
                if(first)MoveToEx(dc,px(x+int(v.x)),px(y+int(v.y)),nullptr);
                else LineTo(dc,px(x+int(v.x)),px(y+int(v.y)));
                first=false;
            }
        };
        trace({{0,18},{0,27},{30,27},{30,18}});
        trace({{7,11},{15,3},{23,11}});
        trace({{15,3},{15,21}});
        SelectObject(dc,old);DeleteObject(pen);
    }
};
// Use system buttons for keyboard / access-key behavior and assistive technology.
// Custom drawing changes the surface, not the control's behavior.
inline LRESULT CALLBACK hoverButton(HWND h,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR){
    if(msg==WM_MOUSEMOVE){
        TRACKMOUSEEVENT evt{sizeof(evt),TME_LEAVE,h,0};
        TrackMouseEvent(&evt);InvalidateRect(h,nullptr,FALSE);
    }
    if(msg==WM_MOUSELEAVE||msg==WM_ENABLE)InvalidateRect(h,nullptr,FALSE);
    if(msg==WM_SETCURSOR&&IsWindowEnabled(h)){
        SetCursor(LoadCursorW(nullptr,IDC_HAND));return TRUE;
    }
    if(msg==WM_NCDESTROY)RemoveWindowSubclass(h,hoverButton,1);
    return DefSubclassProc(h,msg,w,l);
}
}
