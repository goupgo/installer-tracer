#pragma once
#include "store.hpp"
namespace it {
struct Key {
    HKEY h=nullptr;
    Key(HKEY root,const W&path,REGSAM mask=KEY_READ){if(RegOpenKeyExW(root,path.c_str(),0,mask,&h))h=nullptr;}
    ~Key(){if(h)RegCloseKey(h);}
    Key(const Key&)=delete;
    W stringValue(const W&name)const{
        if(!h)return {};
        W s(32768,0);DWORD n=DWORD(s.size()*2),type=0;
        if(RegQueryValueExW(h,name.c_str(),nullptr,&type,(BYTE*)s.data(),&n)||(type!=REG_SZ&&type!=REG_EXPAND_SZ)||n%2)return {};
        s.resize(n/2);if(!s.empty()&&s.back()==0)s.pop_back();return s;
    }
};
inline void putString(HKEY root,const W&key,const W&name,const W&value){
    HKEY h=nullptr;
    if(RegCreateKeyExW(root,key.c_str(),0,nullptr,0,KEY_SET_VALUE,nullptr,&h,nullptr))throw std::runtime_error("registry");
    auto rc=RegSetValueExW(h,name.c_str(),0,REG_SZ,(BYTE*)value.c_str(),DWORD(value.size()*2+2));
    RegCloseKey(h);if(rc)throw std::runtime_error("registry");
}
inline void menu(bool add){
    for(W cls:{L"exefile",L"Msi.Package"}){
        W path=L"Software\\Classes\\"+cls+L"\\shell\\InstallTracker.Watch";
        W command=path+L"\\command",stamp=L"InstallTracker.01";
        Key key(HKEY_CURRENT_USER,path);Key cmd(HKEY_CURRENT_USER,command);
        W owner=key.stringValue(L"InstallTracker.Owner");
        W oldExe=key.stringValue(L"InstallTracker.Path");
        auto invocation=[](const W&p){return q(p)+L" \"%1\"";};
        if(key.h&&(owner!=stamp||oldExe.empty()||cmd.stringValue(L"")!=invocation(oldExe)))throw std::runtime_error("foreign verb");
        if(add){
            putString(HKEY_CURRENT_USER,path,L"InstallTracker.Owner",stamp);
            putString(HKEY_CURRENT_USER,path,L"InstallTracker.Path",exe());
            putString(HKEY_CURRENT_USER,path,L"",L"Cài đặt và theo dõi");
            putString(HKEY_CURRENT_USER,path,L"MultiSelectModel",L"Single");
            putString(HKEY_CURRENT_USER,path,L"Icon",q(exe())+L",0");
            putString(HKEY_CURRENT_USER,command,L"",invocation(exe()));
        }else if(key.h){
            DWORD children=0,values=0,cc=0,cv=0;
            if(RegQueryInfoKeyW(key.h,nullptr,nullptr,nullptr,&children,nullptr,nullptr,&values,nullptr,nullptr,nullptr,nullptr)||
               RegQueryInfoKeyW(cmd.h,nullptr,nullptr,nullptr,&cc,nullptr,nullptr,&cv,nullptr,nullptr,nullptr,nullptr)||
               children!=1||values!=5||cc||cv!=1||
               key.stringValue(L"")!=L"Cài đặt và theo dõi"||key.stringValue(L"MultiSelectModel")!=L"Single"||
               key.stringValue(L"Icon")!=q(oldExe)+L",0")throw std::runtime_error("changed verb");
            if(RegDeleteKeyW(HKEY_CURRENT_USER,command.c_str())||RegDeleteKeyW(HKEY_CURRENT_USER,path.c_str()))throw std::runtime_error("menu");
        }
    }
    SHChangeNotify(SHCNE_ASSOCCHANGED,SHCNF_IDLIST,nullptr,nullptr);
}
inline W fingerprint(const BYTE*data,DWORD length){
    BYTE digest[32]{};
    if(BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,const_cast<BYTE*>(data),length,digest,32)<0)throw std::runtime_error("digest");
    return hexOf(digest,32);
}
struct Setting { W group,label,value; };
struct Snapshot {
    std::map<W,Setting> items;
    std::set<W> gaps;
    // Only exact, known key paths may supply a before/after value classification.
    std::map<W,W> fingerprints;
    std::set<W> completeKeys;
    void annotate(const Snapshot&after,std::vector<Row>&rows)const{
        for(auto&r:rows){
            if(r.group!=reg||r.action!=L"Đặt giá trị"||r.result!=ok)continue;
            W key=lower(r.name),id=key+L"\n"+lower(r.other);
            if(!completeKeys.count(key)||!after.completeKeys.count(key)||!after.fingerprints.count(id))continue;
            auto prior=fingerprints.find(id);
            r.state=prior==fingerprints.end()?L"Mới so với đầu phiên":prior->second==after.fingerprints.at(id)?
                L"Không đổi so với đầu phiên":L"Đã đổi so với đầu phiên";
            r.reason+=L". Đối chiếu hai mốc, không suy ra giá trị cũ tại từng lần ghi.";
        }
    }
    W start,finish;
    void scan(HKEY root,W path,REGSAM view,int kind){
        W prefix=(root==HKEY_CURRENT_USER?W(L"HKCU"):W(L"HKLM"))+(view==KEY_WOW64_32KEY?L" [32]\\":L" [64]\\")+path;
        W absolute;
        if(kind==0&&view!=KEY_WOW64_32KEY){
            absolute=lower((root==HKEY_CURRENT_USER?L"\\Registry\\User\\"+userSid()+L"\\":W(L"\\Registry\\Machine\\"))+path);
        }
        HKEY raw=nullptr;
        auto rc=RegOpenKeyExW(root,path.c_str(),0,KEY_READ|view,&raw);
        if(rc==ERROR_FILE_NOT_FOUND||rc==ERROR_PATH_NOT_FOUND)return;
        if(rc){gaps.insert(prefix);return;}
        struct AutoClose {HKEY h;~AutoClose(){RegCloseKey(h);}} closer{raw};
        if(kind==3){
            Key k(root,path,KEY_READ|view);W val=k.stringValue(L"Path");
            size_t pos=0;unsigned index=0;
            while(pos<val.size()){
                auto end=val.find(L';',pos);auto item=val.substr(pos,end-pos);
                if(!item.empty())items[prefix+L"\\Path\\"+item]={L"Cấu hình",prefix+L"\\Path · "+item,num(index)};
                if(end==W::npos)break;
                pos=end+1;index++;
            }
            return;
        }
        std::vector<BYTE> buf(65536);W name(16384,0);
        for(DWORD i=0;i<16384;i++){
            DWORD n=DWORD(name.size()),len=DWORD(buf.size()),type=0;
            LONG code=kind==0?RegEnumValueW(raw,i,name.data(),&n,nullptr,&type,buf.data(),&len):
                RegEnumKeyExW(raw,i,name.data(),&n,nullptr,nullptr,nullptr,nullptr);
            if(code==ERROR_NO_MORE_ITEMS){if(!absolute.empty()&&!gaps.count(prefix))completeKeys.insert(absolute);break;}
            if(code){gaps.insert(prefix);continue;}
            W child=name.substr(0,n),id=prefix+L"\\"+child;
            if(kind==0){
                items[id]={L"Cấu hình",id,num(type)+L"/"+fingerprint(buf.data(),len)};
                if(!absolute.empty())fingerprints[absolute+L"\n"+lower(child)]=items[id].value;
            }
            else {
                Key k(raw,child,KEY_READ|view);
                if(!k.h){gaps.insert(prefix);continue;}
                if(kind==1){
                    W product=k.stringValue(L"DisplayName");
                    if(!product.empty())items[id]={L"Sản phẩm",product+L" · "+k.stringValue(L"DisplayVersion")+L" · "+k.stringValue(L"Publisher"),id};
                }else{
                    W data=k.stringValue(L"ImagePath")+L"|"+k.stringValue(L"Path");
                    DWORD startType=0,startSize=4;RegQueryValueExW(k.h,L"Start",nullptr,nullptr,(BYTE*)&startType,&startSize);
                    items[id]={L"Cấu hình",id,num(startType)+L"/"+fingerprint((BYTE*)data.data(),DWORD(data.size()*2))};
                }
            }
            if(i==16383)gaps.insert(prefix);
        }
    }
    void capture(){
        start=now();
        W current=L"Software\\Microsoft\\Windows\\CurrentVersion\\";
        for(auto root:{HKEY_CURRENT_USER,HKEY_LOCAL_MACHINE}){
            for(REGSAM view:{KEY_WOW64_64KEY,KEY_WOW64_32KEY}){
                for(W tail:{L"Run",L"RunOnce",L"Uninstall"})scan(root,current+tail,view,tail==L"Uninstall"?1:0);
            }
        }
        scan(HKEY_CURRENT_USER,L"Environment",0,3);
        scan(HKEY_LOCAL_MACHINE,L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Environment",0,3);
        scan(HKEY_LOCAL_MACHINE,L"SYSTEM\\CurrentControlSet\\Services",0,2);
        scan(HKEY_LOCAL_MACHINE,L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Schedule\\TaskCache\\Tasks",0,2);
        scan(HKEY_LOCAL_MACHINE,L"SYSTEM\\CurrentControlSet\\Services\\SharedAccess\\Parameters\\FirewallPolicy\\FirewallRules",0,0);
        for(auto folder:{FOLDERID_Startup,FOLDERID_CommonStartup}){
            try{
                auto dir=known(folder);
                if(!plain(dir.wstring()))throw std::runtime_error("scope");
                for(auto &entry:fs::directory_iterator(dir)){
                    W p=entry.path().wstring();auto o=observe(p);
                    items[p]={L"Cấu hình",p,o.id+num(o.modified)};
                }
            }catch(...){gaps.insert(L"Thư mục khởi động");}
        }
        finish=now();
    }
    void compare(const Snapshot&next,std::vector<Row>&rows)const{
        std::set<W> unavailable=gaps;unavailable.insert(next.gaps.begin(),next.gaps.end());
        for(auto &key:unavailable)rows.push_back({L"Cấu hình",L"Thiếu dữ liệu",key,L"",L"Không đọc được",unclear});
        auto readable=[&](const W&k){for(auto &s:unavailable)if(k.starts_with(s))return false;return true;};
        for(auto &[key,s]:next.items){
            auto old=items.find(key);
            if(old!=items.end()&&old->second.label==s.label&&old->second.value==s.value)continue;
            if(!readable(key))continue;
            rows.push_back({s.group,old==items.end()?L"Thêm":L"Sửa",s.label,key,L"Đã đối chiếu",unclear,
                L"Chênh lệch trước và sau, chưa xác minh tác nhân. "+start+L" → "+next.finish});
        }
        for(auto &[key,s]:items)if(!next.items.count(key)&&readable(key))
            rows.push_back({s.group,L"Xóa",s.label,key,L"Đã đối chiếu",unclear,L"Không còn ở lần đọc sau"});
    }
};
struct MsiHandle {
    MSIHANDLE h=0;
    ~MsiHandle(){if(h)MsiCloseHandle(h);}
};
inline std::vector<W> msiColumn(const W&path,const W&sql){
    std::vector<W> out;MsiHandle db,query;
    if(!plain(path)||MsiOpenDatabaseW(path.c_str(),MSIDBOPEN_READONLY,&db.h)!=ERROR_SUCCESS||
       MsiDatabaseOpenViewW(db.h,sql.c_str(),&query.h)!=ERROR_SUCCESS||MsiViewExecute(query.h,0)!=ERROR_SUCCESS)return out;
    for(int i=0;i<8192;i++){
        MsiHandle row;
        if(MsiViewFetch(query.h,&row.h)!=ERROR_SUCCESS)break;
        wchar_t value[512]{};DWORD n=512;
        if(!MsiRecordGetStringW(row.h,1,value,&n)&&n)out.emplace_back(value,n);
    }
    MsiViewClose(query.h);return out;
}
struct Package {
    W path,product;
    INSTALLSTATE before=INSTALLSTATE_UNKNOWN;
    explicit Package(const W&p):path(p){
        if(lower(fs::path(p).extension().wstring())!=L".msi")return;
        auto ids=msiColumn(p,L"SELECT `Value` FROM `Property` WHERE `Property`='ProductCode'");
        if(ids.size()==1&&ids[0].size()==38){
            GUID g{};if(FAILED(CLSIDFromString(ids[0].c_str(),&g)))return;
            product=ids.front();before=MsiQueryProductStateW(product.c_str());
        }
    }
    void check(std::vector<Row>&rows,bool knownBefore=true)const{
        if(product.empty())return;
        auto state=MsiQueryProductStateW(product.c_str());
        bool installed=state==INSTALLSTATE_DEFAULT;
        wchar_t title[512]{};DWORD n=512;MsiGetProductInfoW(product.c_str(),INSTALLPROPERTY_PRODUCTNAME,title,&n);
        W initial=!knownBefore?L"Chưa biết trạng thái đầu":before==INSTALLSTATE_DEFAULT?L"Có từ trước":
            before==INSTALLSTATE_UNKNOWN?L"Trước phiên chưa đăng ký":L"Đã có dấu vết trước phiên";
        rows.push_back({L"Sản phẩm",L"Kiểm tra MSI",title,product,installed?L"Đã đăng ký":L"Chưa xác minh",linked,initial+L" · Đối chiếu mã sản phẩm với Windows Installer"});
        if(!installed)return;
        auto components=msiColumn(path,L"SELECT `ComponentId` FROM `Component`");
        for(auto&c:components){
            wchar_t dest[32768]{};DWORD size=32768;
            if(MsiGetComponentPathW(product.c_str(),c.c_str(),dest,&size)!=INSTALLSTATE_LOCAL)continue;
            wchar_t client[39]{};bool shared=false;
            // MSI enumeration must start at zero on the same thread. Client order is undefined.
            for(DWORD index=0;index<256;++index){
                if(MsiEnumClientsW(c.c_str(),index,client)!=ERROR_SUCCESS)break;
                if(_wcsicmp(client,product.c_str())!=0){shared=true;break;}
            }
            Row row{localPath(dest)?file:reg,L"Thành phần MSI",dest,c,L"Đã đăng ký",linked,
                (shared?W(L"Dùng chung · "):W(L"Chưa rõ quyền sở hữu · "))+product};
            rows.push_back(std::move(row));
        }
    }
};
}
