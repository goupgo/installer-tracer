// Only our synthetic test window's client area. Never capture the desktop.
#include "../src/app.cpp"
#include <iostream>
using namespace it;
static bool paintTest(HWND h,const char*name,int width,int height){
    SetWindowPos(h,nullptr,0,0,width,height,SWP_NOZORDER|SWP_NOACTIVATE);
    RedrawWindow(h,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);
    RECT rect{};GetClientRect(h,&rect);
    HDC dc=GetDC(h),mem=CreateCompatibleDC(dc);
    BITMAPINFO info{};auto &b=info.bmiHeader;b.biSize=sizeof(b);
    b.biWidth=rect.right;b.biHeight=-rect.bottom;b.biPlanes=1;b.biBitCount=32;b.biCompression=BI_RGB;
    void* pixels=nullptr;auto bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
    if(!bitmap||!pixels)return false;
    auto old=SelectObject(mem,bitmap);
    RECT blank{0,0,rect.right,rect.bottom};FillRect(mem,&blank,HBRUSH(GetStockObject(WHITE_BRUSH)));
    SendMessageW(h,WM_PRINT,(WPARAM)mem,PRF_CLIENT|PRF_ERASEBKGND|PRF_CHILDREN);
    GdiFlush();
    BITMAPFILEHEADER header{};header.bfType=0x4D42;header.bfOffBits=sizeof(header)+sizeof(b);header.bfSize=header.bfOffBits+rect.right*rect.bottom*4;
    std::ofstream os(name,std::ios::binary);os.write((char*)&header,sizeof(header));os.write((char*)&b,sizeof(b));os.write((char*)pixels,rect.right*rect.bottom*4);os.close();
    SelectObject(mem,old);DeleteObject(bitmap);DeleteDC(mem);ReleaseDC(h,dc);
    return bool(os);
}
int wmain(){
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    INITCOMMONCONTROLSEX controls{sizeof(controls),ICC_LISTVIEW_CLASSES|ICC_STANDARD_CLASSES};InitCommonControlsEx(&controls);
    App app;
    WNDCLASSW wc{};wc.lpfnWndProc=windowProc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=cls;
    if(!RegisterClassW(&wc))return 1;
    auto h=CreateWindowExW(0,cls,L"Test",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,0,0,1200,760,nullptr,nullptr,wc.hInstance,&app);
    if(!h)return 2;
    app.dir=L"D:\\InstallTracker";app.refresh();app.navigate(navHome);
    ShowWindow(h,SW_SHOWNOACTIVATE);UpdateWindow(h);
    if(!paintTest(h,"bin/home.bmp",1200,760))return 3;
    app.navigate(navTools);if(!paintTest(h,"bin/tools.bmp",930,595))return 4;
    app.report.rows={{L"Phiên",L"Tệp đã chọn",L"D:\\Test\\Example.exe",L"",L"Chưa ký",unclear},
        {proc,L"Mở",L"D:\\Test\\Example.exe",L"",L"Đã mở",direct},
        {file,L"Tạo",L"D:\\Example\\guide.txt",L"",ok,direct,L"Tệp minh họa",L"17",10000,0,1,L"Còn tồn tại",L"170",L"",0,234},
        {reg,L"Đặt giá trị",L"HKCU\\Software\\Example",L"Demo",ok,direct},
        {L"Phiên",L"Chất lượng",L"Đối chiếu",L"",L"Người dùng dừng",unclear,L"Số liệu giả lập để kiểm tra giao diện."}};
    app.report.partial=true;app.refresh();app.navigate(navReport);
    if(!paintTest(h,"bin/session.bmp",1200,760))return 5;
    DestroyWindow(h);
    std::cout<<"UI screenshots rendered using synthetic content"<<std::endl;return 0;
}
