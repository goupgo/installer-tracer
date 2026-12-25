#pragma once
#include "../src/engine.hpp"
#include <iostream>
namespace it::testing {
inline void check(UINT code,const char*op){
    if(code!=ERROR_SUCCESS)throw std::runtime_error(std::string(op)+" "+std::to_string(code));
}
inline void buildMsi(const fs::path&path,const W&key,const W&product,const W&common=L""){
    MsiHandle db;
    check(MsiOpenDatabaseW(path.c_str(),MSIDBOPEN_CREATE,&db.h),"MsiOpenDatabase");
    auto run=[&](const W&sql){
        MsiHandle view;
        check(MsiDatabaseOpenViewW(db.h,sql.c_str(),&view.h),"MSI view");
        check(MsiViewExecute(view.h,0),"MSI statement");MsiViewClose(view.h);
    };
    run(L"CREATE TABLE `Property` (`Property` CHAR(72) NOT NULL, `Value` CHAR(0) NOT NULL LOCALIZABLE PRIMARY KEY `Property`)");
    for(auto &[name,value]:std::vector<std::pair<W,W>>{{L"ProductCode",product},{L"ProductName",L"InstallTracker Test "+key},
        {L"Manufacturer",L"InstallTracker Tests"},{L"ProductLanguage",L"1033"},{L"ProductVersion",L"1.0.0"},{L"UpgradeCode",L"{"+guid()+L"}"}}){
        run(L"INSERT INTO `Property` (`Property`,`Value`) VALUES ('"+name+L"','"+value+L"')");
    }
    run(L"CREATE TABLE `Directory` (`Directory` CHAR(72) NOT NULL, `Directory_Parent` CHAR(72), `DefaultDir` CHAR(255) NOT NULL LOCALIZABLE PRIMARY KEY `Directory`)");
    run(L"INSERT INTO `Directory` (`Directory`,`DefaultDir`) VALUES ('TARGETDIR','SourceDir')");
    run(L"INSERT INTO `Directory` (`Directory`,`Directory_Parent`,`DefaultDir`) VALUES ('TempFolder','TARGETDIR','.')");
    run(L"INSERT INTO `Directory` (`Directory`,`Directory_Parent`,`DefaultDir`) VALUES ('APP','TempFolder','ITTEST~1|IT-Msi-"+key+L":.')");
    run(L"CREATE TABLE `Feature` (`Feature` CHAR(38) NOT NULL, `Feature_Parent` CHAR(38), `Title` CHAR(64) LOCALIZABLE, `Description` CHAR(255) LOCALIZABLE, `Display` SHORT, `Level` SHORT NOT NULL, `Directory_` CHAR(72), `Attributes` SHORT NOT NULL PRIMARY KEY `Feature`)");
    run(L"INSERT INTO `Feature` (`Feature`,`Level`,`Attributes`) VALUES ('Test',1,0)");
    run(L"CREATE TABLE `Component` (`Component` CHAR(72) NOT NULL, `ComponentId` CHAR(38), `Directory_` CHAR(72) NOT NULL, `Attributes` SHORT NOT NULL, `Condition` CHAR(255), `KeyPath` CHAR(72) PRIMARY KEY `Component`)");
    run(L"CREATE TABLE `FeatureComponents` (`Feature_` CHAR(38) NOT NULL, `Component_` CHAR(72) NOT NULL PRIMARY KEY `Feature_`,`Component_`)");
    for(W id:{L"Payload",L"Setting"}){
        W component=(id==L"Payload"&&!common.empty())?common:guid();
        CharUpperBuffW(component.data(),DWORD(component.size()));
        run(L"INSERT INTO `Component` (`Component`,`ComponentId`,`Directory_`,`Attributes`,`KeyPath`) VALUES ('"+id+L"','{"+component+L"}','APP',"+(id==L"Payload"?L"0":L"4")+L",'"+id+L"')");
        run(L"INSERT INTO `FeatureComponents` (`Feature_`,`Component_`) VALUES ('Test','"+id+L"')");
    }
    run(L"CREATE TABLE `File` (`File` CHAR(72) NOT NULL, `Component_` CHAR(72) NOT NULL, `FileName` CHAR(255) NOT NULL LOCALIZABLE, `FileSize` LONG NOT NULL, `Version` CHAR(72), `Language` CHAR(20), `Attributes` SHORT, `Sequence` SHORT NOT NULL PRIMARY KEY `File`)");
    run(L"INSERT INTO `File` (`File`,`Component_`,`FileName`,`FileSize`,`Attributes`,`Sequence`) VALUES ('Payload','Payload','ITPROOF.TXT',6,8192,1)");
    run(L"CREATE TABLE `Registry` (`Registry` CHAR(72) NOT NULL, `Root` SHORT NOT NULL, `Key` CHAR(255) NOT NULL LOCALIZABLE, `Name` CHAR(255) LOCALIZABLE, `Value` CHAR(0) LOCALIZABLE, `Component_` CHAR(72) NOT NULL PRIMARY KEY `Registry`)");
    run(L"INSERT INTO `Registry` (`Registry`,`Root`,`Key`,`Name`,`Value`,`Component_`) VALUES ('Setting',1,'Software\\IT-Msi-"+key+L"','Proof','OK','Setting')");
    run(L"CREATE TABLE `Shortcut` (`Shortcut` CHAR(72) NOT NULL, `Directory_` CHAR(72) NOT NULL, `Name` CHAR(128) NOT NULL LOCALIZABLE, `Component_` CHAR(72) NOT NULL, `Target` CHAR(72) NOT NULL, `Arguments` CHAR(255), `Description` CHAR(255) LOCALIZABLE, `Hotkey` SHORT, `Icon_` CHAR(72), `IconIndex` SHORT, `ShowCmd` SHORT, `WkDir` CHAR(72) PRIMARY KEY `Shortcut`)");
    run(L"INSERT INTO `Shortcut` (`Shortcut`,`Directory_`,`Name`,`Component_`,`Target`) VALUES ('ProofLink','APP','Proof','Payload','[#Payload]')");
    run(L"CREATE TABLE `Media` (`DiskId` SHORT NOT NULL, `LastSequence` SHORT NOT NULL, `DiskPrompt` CHAR(64) LOCALIZABLE, `Cabinet` CHAR(255), `VolumeLabel` CHAR(32), `Source` CHAR(72) PRIMARY KEY `DiskId`)");
    run(L"INSERT INTO `Media` (`DiskId`,`LastSequence`) VALUES (1,1)");
    run(L"CREATE TABLE `InstallExecuteSequence` (`Action` CHAR(72) NOT NULL, `Condition` CHAR(255), `Sequence` SHORT PRIMARY KEY `Action`)");
    int order=100;
    for(W action:{L"CostInitialize",L"FileCost",L"CostFinalize",L"InstallValidate",L"InstallInitialize",L"ProcessComponents",
        L"UnpublishFeatures",L"RemoveShortcuts",L"RemoveRegistryValues",L"RemoveFiles",L"RemoveFolders",L"InstallFiles",L"CreateShortcuts",
        L"WriteRegistryValues",L"RegisterUser",L"RegisterProduct",L"PublishFeatures",L"PublishProduct",L"InstallFinalize"}){
        run(L"INSERT INTO `InstallExecuteSequence` (`Action`,`Sequence`) VALUES ('"+action+L"',"+num(order)+L")");order+=100;
    }
    MsiHandle summary;
    check(MsiGetSummaryInformationW(db.h,nullptr,8,&summary.h),"MSI summary");
    W code=L"{"+guid()+L"}";
    for(auto &[id,value]:std::vector<std::pair<UINT,W>>{{2,L"Installation Database"},{7,L"Intel;1033"},{9,code}}){
        check(MsiSummaryInfoSetPropertyW(summary.h,id,VT_LPSTR,0,nullptr,value.c_str()),"MSI property");
    }
    check(MsiSummaryInfoSetPropertyW(summary.h,14,VT_I4,200,nullptr,nullptr),"MSI version");
    check(MsiSummaryInfoSetPropertyW(summary.h,15,VT_I4,0,nullptr,nullptr),"MSI flags");
    check(MsiSummaryInfoPersist(summary.h),"MSI persist");check(MsiDatabaseCommit(db.h),"MSI commit");
}
inline int sharedTest(){
    W key=guid(),shared=guid(),a=L"{"+guid()+L"}",b=L"{"+guid()+L"}";
    CharUpperBuffW(a.data(),DWORD(a.size()));CharUpperBuffW(b.data(),DWORD(b.size()));
    auto temp=fs::temp_directory_path(),base=temp/(L"IT-Test-"+key),dest=temp/(L"IT-Msi-"+key);
    if(!fs::create_directory(base)||fs::exists(dest))return 1;
    MsiSetInternalUI(INSTALLUILEVEL_NONE,nullptr);
    struct Cleanup {
        W a,b;fs::path src,target;
        ~Cleanup(){
            for(auto&p:{a,b})if(MsiQueryProductStateW(p.c_str())==INSTALLSTATE_DEFAULT)
                MsiConfigureProductW(p.c_str(),INSTALLLEVEL_DEFAULT,INSTALLSTATE_ABSENT);
            std::error_code ec;fs::remove_all(src,ec);fs::remove_all(target,ec);
        }
    } cleanup{a,b,base,dest};
    std::ofstream(base/L"ITPROOF.TXT",std::ios::binary)<<"sample";
    auto pa=base/L"A.msi",pb=base/L"B.msi";
    buildMsi(pa,key,a,shared);buildMsi(pb,key,b,shared);
    Package first(pa.wstring());
    check(MsiInstallProductW(pa.c_str(),L"REBOOT=ReallySuppress"),"install A");
    check(MsiInstallProductW(pb.c_str(),L"REBOOT=ReallySuppress"),"install B");
    Report report;first.check(report.rows);reconcile(report.rows);
    bool sharedSeen=false;
    for(auto&r:report.rows)if(r.group==file&&r.reason.starts_with(L"Dùng chung"))sharedSeen=true;
    check(MsiConfigureProductW(a.c_str(),INSTALLLEVEL_DEFAULT,INSTALLSTATE_ABSENT),"remove A");
    report.rescan();bool retained=false;
    for(auto&r:report.rows)if(r.group==L"Đối chiếu"&&r.result==L"Có thể dùng chung")retained=true;
    bool present=fs::exists(dest/L"ITPROOF.TXT")&&MsiQueryProductStateW(b.c_str())==INSTALLSTATE_DEFAULT;
    std::cout<<"T07 shared before="<<sharedSeen<<" retained="<<retained<<" B installed and file present="<<present<<std::endl;
    check(MsiConfigureProductW(b.c_str(),INSTALLLEVEL_DEFAULT,INSTALLSTATE_ABSENT),"remove B");
    return sharedSeen&&retained&&present?0:1;
}
inline int msiTest(bool chain=false){
    W key=guid(),product=L"{"+guid()+L"}";CharUpperBuffW(product.data(),DWORD(product.size()));
    auto temp=fs::temp_directory_path(),base=temp/(L"IT-Test-"+key),dest=temp/(L"IT-Msi-"+key),msi=base/L"proof.msi";
    if(!fs::create_directory(base)||fs::exists(dest))return 2;
    MsiSetInternalUI(INSTALLUILEVEL_NONE,nullptr);
    struct Cleanup {
        fs::path dir,dest;W id;
        ~Cleanup(){
            if(MsiQueryProductStateW(id.c_str())==INSTALLSTATE_DEFAULT)MsiConfigureProductW(id.c_str(),INSTALLLEVEL_DEFAULT,INSTALLSTATE_ABSENT);
            std::error_code ec;fs::remove_all(dir,ec);fs::remove_all(dest,ec);
        }
    } cleanup{base,dest,product};
    std::ofstream(base/L"ITPROOF.TXT",std::ios::binary)<<"sample";
    buildMsi(msi,key,product);
    Package pkg(msi.wstring());
    if(pkg.product!=product||pkg.before==INSTALLSTATE_DEFAULT)throw std::runtime_error("product identity");
    Report report;Session s([&](Row r){report.rows.push_back(std::move(r));});
    s.prepare();
    wchar_t system[1024]{};GetSystemDirectoryW(system,1024);
    if(chain)s.launch((fs::path(exe()).parent_path()/L"fixture.exe").wstring(),L"stageA "+key);
    else s.launch(W(system)+L"\\msiexec.exe",L"/i "+q(msi.wstring())+L" /qn /norestart");
    auto end=Clock::now()+60s;
    while(Clock::now()<end&&WaitForSingleObject(s.target.h,20)==WAIT_TIMEOUT)s.pump();
    if(chain){
        while(Clock::now()<end&&!fs::exists(dest/L"user.ini")){s.pump();Sleep(25);}
    }
    s.stop();
    if(chain){
        std::set<W> stages;bool config=false,service=false,msiSeen=false;
        for(auto&r:report.rows){
            if(r.group==proc&&lower(leaf(r.name))==L"msiexec.exe")service=true;
            if(r.group==L"Gói MSI"&&lower(leaf(r.name))==L"proof.msi")msiSeen=true;
            if(r.group!=file||r.result!=ok)continue;
            if(leaf(r.name)==L"user.ini")config=true;
            if(r.name.ends_with(L".marker"))stages.insert(leaf(r.name));
        }
        bool early=!fs::exists(base/L"app-closed.marker");
        std::cout<<"T03 stages "<<stages.size()<<" msiexec "<<service<<" config "<<config<<" closed while app alive "<<early<<" observed MSI "<<msiSeen<<std::endl;
        while(Clock::now()<end&&!fs::exists(base/L"app-closed.marker"))Sleep(25);
        if(!service||!early||!config||stages.size()!=4||!fs::exists(base/L"app-closed.marker"))return 12;
    }
    DWORD rc=0;GetExitCodeProcess(s.target.h,&rc);
    std::cout<<"T04 install code "<<rc<<std::endl;
    check(rc,"installation");
    pkg.check(report.rows);reconcile(report.rows);
    bool matched=false;
    for(auto &r:report.rows)if(r.action==L"Thành phần MSI"&&lower(leaf(r.name))==L"itproof.txt")matched=true;
    bool files=fs::exists(dest/L"ITPROOF.TXT")&&fs::exists(dest/L"Proof.lnk");
    bool registry=Key(HKEY_CURRENT_USER,L"Software\\IT-Msi-"+key).stringValue(L"Proof")==L"OK";
    std::cout<<"T04 component "<<matched<<" payload and shortcut "<<files<<" registry "<<registry<<std::endl;
    if(!files||!registry||!matched)return 7;
    check(MsiConfigureProductW(product.c_str(),INSTALLLEVEL_DEFAULT,INSTALLSTATE_ABSENT),"uninstall");
    report.rescan();bool missing=false;
    for(auto &r:report.rows)if(r.group==L"Đối chiếu"&&lower(leaf(r.name))==L"itproof.txt"&&r.result==L"Đã mất")missing=true;
    if(!missing||fs::exists(dest/L"ITPROOF.TXT")||MsiQueryProductStateW(product.c_str())==INSTALLSTATE_DEFAULT)return 8;
    if(chain){
        bool leftover=false;
        for(auto&r:report.rows)if(r.group==L"Đối chiếu"&&leaf(r.name)==L"user.ini"&&r.result==L"Còn tồn tại")leftover=true;
        if(!leftover||!fs::exists(dest/L"user.ini"))return 13;
        std::cout<<"T04 known user.ini left after MSI removal passed\n";
    }
    std::cout<<"T04 MSI install, uninstall and known component rescan passed"<<std::endl;
    return 0;
}
}
