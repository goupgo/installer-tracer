#include "../src/win.hpp"
using namespace it;
static void writeFile(const fs::path&path){
    std::ofstream out(path,std::ios::binary);out<<"sample";out.close();
    if(!out)throw std::runtime_error("fixture write");
}
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int){
    int argc=0;auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    try{
        if(argc==1){
            W id=fs::path(exe()).stem().wstring();
            if(!validKey(id))return 2;
            auto output=fs::temp_directory_path()/(L"IT-Test-"+id);
            if(!fs::equivalent(output,fs::path(exe()).parent_path()))return 2;
            writeFile(output/L"engine.marker");return 0;
        }
        if(argc!=3||!validKey(argv[2]))return 2;
        W key=argv[2],mode=argv[1],folder=L"IT-Test-"+key;
        fs::path base=fs::temp_directory_path()/folder;
        if(!fs::is_directory(base)||!std::set<W>{L"main",L"B",L"C",L"noise",L"fast",L"child",L"linger"}.count(mode))return 3;
        writeFile(base/(mode+L".marker"));
        if(mode==L"linger"){Sleep(1800);writeFile(base/L"later.marker");}
        if(mode==L"main"){
            for(int i=0;i<10;i++){
                fs::path dir=base/(L"Nhóm "+num(i));
                fs::create_directory(dir);
                for(int j=0;j<10;j++)writeFile(dir/(L"sample"+num(i*10+j)+L".dat"));
                fs::remove(dir/(L"sample"+num(i*10)+L".dat"));
                if(i<5)fs::rename(dir/(L"sample"+num(i*10+1)+L".dat"),dir/(L"renamed"+num(i)+L".dat"));
            }
            W regPath=L"Software\\"+folder;
            HKEY h=nullptr;
            if(RegOpenKeyExW(HKEY_CURRENT_USER,regPath.c_str(),0,KEY_SET_VALUE,&h))return 5;
            for(DWORD i=0;i<25;i++){
                W name=i?L"Giá trị "+num(i):L"";
                if(RegSetValueExW(h,name.c_str(),0,REG_DWORD,(BYTE*)&i,4))return 6;
            }
            RegCloseKey(h);
            if(RegOpenKeyExW(HKEY_CURRENT_USER,regPath.c_str(),0,KEY_READ,&h))return 7;
            DWORD v=1;auto denied=RegSetValueExW(h,L"Denied",0,REG_DWORD,(BYTE*)&v,4);RegCloseKey(h);
            if(denied!=ERROR_ACCESS_DENIED)return 8;
            fs::copy_file(exe(),base/L"Child.exe");
            startExe((base/L"Child.exe").wstring(),L"B "+key,false,SW_HIDE);
        }else if(mode==L"B"){
            Sleep(350);startExe(exe(),L"C "+key,false,SW_HIDE);
        }else if(mode==L"fast")startExe(exe(),L"child "+key,false,SW_HIDE);
        return 0;
    }catch(...){return 9;}
}
