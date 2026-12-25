#include "../src/report.hpp"
#include <cassert>
#include <iostream>
using namespace it;
int main(){
    std::vector<Row> rows;
    Router r(7,71,[&](Row v){rows.push_back(v);});
    std::vector<Event> events={
        {Start,8,7,0,3,81,0,0,0,L"B.exe"},
        {Start,7,0,0,2,71,0,0,0,L"A.exe"},
        {Exit,7,0,0,4,71},
        {Start,9,8,0,5,91,0,0,0,L"A.exe"},
        {Start,7,2,0,6,72,0,0,0,L"noise.exe"},
        {SetValue,7,0,0,7,0,0,0,0,L"unrelated"},
        {NewFile,9,0,0,8,0,5,0,0,L"D:\\test"},
        {Write,9,0,0,9,0,5,41,6},
        {End,0,0,0,10,0,0,41},
        {SetValue,9,0,0xc0000022,11,0,0,0,0,L"HKCU",L""}
    };
    ordered(events,r);assert(rows.size()==7);assert(rows[4].name==L"D:\\test"&&rows[5].bytes==6&&rows[6].result==L"Bị từ chối");
    assert(rows[3].other==L"8@81"&&rows[0].actor!=rows[3].actor);
    assert(Row::decode(rows[5].fields()).fields()==rows[5].fields());
    for(D i=10;i<=100;i++)r.accept({Start,i,i-1,0,i+5,i*2});
    assert(r.cut==1);
    r.accept({Open,9,0,0,200,0,6,42,0,L"sample"});
    r.accept({End,0,0,0,201,0,0,42,1});
    assert(rows.back().name!=L"sample");
    r.accept({Write,9,0,0,202,0,6,43,9});r.drain();
    assert(r.unmatched==1&&rows.back().result==unverified);
    std::cout<<"Process lifetime, reorder, depth, unconfirmed operations passed\n";
    Row sample{file,L"Ghi",L"C:\\a",L"",ok,direct};sample.before=5<<20;sample.after=8<<20;sample.state=L"Còn tồn tại";sample.identity=L"1";
    Row alias=sample;alias.name=L"C:\\link";
    Row tmp=sample;tmp.identity=L"2";tmp.state=L"Đã mất";tmp.before=tmp.after=0;
    Row missing=sample;missing.identity=L"3";missing.before=-1;
    auto v=volumes({sample,alias,tmp,missing}).at(L"C:");
    Row otherDrive=sample;otherDrive.identity=L"4";otherDrive.name=L"D:\\demo";
    Export distinctVolumes({sample,otherDrive},true,false);
    assert(distinctVolumes.page.find(L"\nD:")!=W::npos);
    assert(v.delta==3<<20&&v.temporary==1&&v.unknownSize==1&&v.remaining==2);
    Limits l{100,20};assert(!l.warn(10,12)&&l.warn(80,10));assert(l.stop(30,10).empty());
    assert(!l.stop(50,20).empty()&&l.stop(120,22,true).empty());
    assert(msiResult(3010).find(L"cần")!=W::npos&&msiResult(1602)==L"Đã hủy");
    std::cout<<"Storage, hard links, limits, MSI classifier passed\n";
    sample.name=L"=fake@example.invalid/secret<script>";sample.other=sample.original=sample.name;
    sample.reason=L"internal secret";sample.actor=L"private";
    Export share({sample,sample},true,true),local({sample},false,false);
    assert(share.page.find(L"secret")==W::npos&&share.document.find(L"secret")==W::npos&&share.tables[file].find(L"secret")==W::npos);
    assert(share.document.find(L"ID-1")!=W::npos&&local.page.find(L"<script>")==W::npos);
    assert(local.document.find(L"\"before\":5242880")!=W::npos);
    for(auto s:{L"=x",L"+x",L"-x",L"@x",L"\tx",L"\nx",L" \t=x"})assert(csv(s)[1]==L'\'');
    std::cout<<"T14 export and privacy cases passed\n";
    Router bounded(4,200,[](Row){});
    bounded.accept({Start,4,0,0,10,200});
    for(U i=1;i<=Router::cap+1;i++)bounded.accept({Open,4,0,0,10+i,0,i,i,0,L"synthetic"});
    assert(bounded.dropped==1&&bounded.names.size()==Router::cap&&bounded.requests.size()==Router::cap);
    bounded.drain();assert(bounded.requests.empty());
    Router browserTest(1,1,[](Row r){assert(r.group==proc);});
    browserTest.accept({Start,1,0,0,1,1,0,0,0,L"browserhost.exe"});
    browserTest.accept({Start,2,1,0,2,2,0,0,0,L"msedge.exe"});
    browserTest.accept({NewFile,2,0,0,3,0,0,0,0,L"private"});
    std::cout<<"T13 bounded operation tables and browser exclusion passed\n";
}
