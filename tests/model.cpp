#include "../src/report.hpp"
#include <cassert>
#include <iostream>
using namespace it;
static void testQueues(){
    QueueMeter cap{2,64};
    assert(cap.reserve(32,1)&&!cap.reserve(33,2)&&cap.reserve(32,3)&&!cap.reserve(0,4));
    assert(cap.peak==2&&cap.peakBytes==64&&cap.first==2&&cap.last==4&&cap.drops==2);
    cap.clear();assert(cap.peak==2&&cap.drops==2&&cap.reserve(63,6));
    OrderedEvents q;
    std::vector<Event> batch{{Start,1,0,0,60},{Start,2,0,0,40},{Start,3,0,0,15}};
    std::vector<D> delivered;auto read=[&](Event e){delivered.push_back(e.pid);};
    q.consume(batch,25,35,read);assert(delivered.empty()&&q.meter.items==2);
    batch={{Start,4,0,0,40},{Start,5,0,0,35},{Start,6,0,0,50}};
    q.consume(batch,25,40,read);
    assert((delivered==std::vector<D>{5,2,4})&&q.meter.items==2);
    batch={{Start,7,0,0,30}};q.consume(batch,25,~U(0),read);
    assert((delivered==std::vector<D>{5,2,4,7,6,1})&&q.meter.bytes==0&&q.late==1);
    q.meter={1,4096};
    batch={{Write,1,0,0,120},{Write,2,0,0,121}};q.consume(batch,25,90,read);
    assert(q.meter.items==1&&q.meter.drops==1&&q.meter.first==121);
    batch={{Write,3,0,0,135}};q.consume(batch,25,130,read);
    assert(q.meter.items==1&&q.meter.drops==1&&delivered.back()==1);
    q.consume(batch,25,~U(0),read);assert(delivered.back()==3&&!q.meter.items&&!q.meter.bytes);

    OrderedEvents burst;
    U count=0,sum=0,previous=0;
    auto check=[&](Event e){assert(e.at>previous);previous=e.at;++count;sum+=e.size;};
    for(U i=0;i<256;++i){
        for(U j=1024;j>0;--j)batch.push_back({Write,1234,0,0,i*1024+j,0,6,j,512,L"test.dat"});
        burst.consume(batch,0,i<12?0:(i-12)*1024,check);
    }
    burst.consume(batch,0,~U(0),check);
    assert(count==262144&&sum==count*512&&burst.meter.peak==13312&&burst.meter.peakBytes<=burst.meter.limit);
    assert(!burst.late&&!burst.meter.drops&&!burst.meter.items&&!burst.meter.bytes);
    std::cout<<"T13 stable 262144-event burst, equal timestamps, late arrivals, capacity and recovery passed\n";
}
static void testCorrelation(){
    std::vector<Row> rows;
    Router r(7,71,[&](Row v){rows.push_back(v);});
    r.accept({Start,7,0,0,1,71});
    r.accept({Write,7,0,0,2,0,1,102,8});
    r.accept({SetValue,7,0,0,3,0,1});
    r.accept({NewFile,7,0,0,4,0,9,0,0,L"A"});
    r.accept({Write,7,0,0,5,0,9,102,8});
    r.accept({Rename,7,0,0,6,0,9,103,0,L"B"});
    r.accept({Close,7,0,0,7,0,9});
    r.accept({NewFile,7,0,0,8,0,9,0,0,L"C"});
    r.accept({End,0,0,0,9,0,0,103});
    r.accept({Write,7,0,0,10,0,9,104,4096});
    r.accept({End,0,0,0,11,0,0,104});
    assert(rows.back().name==L"C"&&rows.back().bytes==4096);
    // Creation timestamps can coincide. Closing a child must not unmap its parent.
    r.accept({Start,8,7,0,12,71});
    r.accept({NewFile,8,0,0,13,0,9,0,0,L"child"});
    r.accept({Exit,8,0,0,14,71});
    r.accept({Close,7,0,0,7,0,9});
    r.accept({Open,7,0,0,6,0,9,0,0,L"old"});
    r.accept({Write,7,0,0,15,0,9,105,8});
    r.accept({End,0,0,0,16,0,0,105});
    assert(rows.back().name==L"C"&&rows.back().bytes==8);
    r.accept({RegOpen,7,0,0,17,0,9,0,0,L"current"});
    r.accept({RegClose,7,0,0,16,0,9});
    r.accept({SetValue,7,0,0,18,0,9});
    assert(rows.back().name==L"current");
    r.drain();
    assert(r.noFile==1&&r.noKey==1&&r.noResult==1&&r.unmatched==3);
    assert(result(0xc01c0004u).find(L"3223060484")!=W::npos&&result(0xc01c0004u)!=ok);
    assert(result(0xc0000101u).find(L"chưa trống")!=W::npos);
    std::cout<<"Split correlation counters and late rename object reuse passed\n";
}
static void testFileLabels(){
    std::vector<Row> rows;Router r(3,24,[&](Row v){rows.push_back(v);});
    r.accept({Start,3,0,0,10,24});
    r.accept({Start,4,3,0,11,25});
    r.accept({FileLabel,3,0,0,12,0,0,0,0,L"one",L"",51});
    r.accept({Write,4,0,0,13,0,41,62,1,L"",L"",51});
    r.accept({Write,3,0,0,11,0,41,62,1,L"",L"",51});
    assert(r.noFile==2&&!r.recoveredByKey);
    r.accept({Write,3,0,0,14,0,41,62,1,L"",L"",51});
    r.accept({End,0,0,0,15,0,0,62});
    assert(r.recoveredByKey==1&&rows.back().name==L"one"&&rows.back().confidence==linked);
    r.accept({ForgetLabel,22,0,0,16,0,0,0,0,L"",L"",51});
    r.accept({Write,3,0,0,17,0,41,62,1,L"",L"",51});
    r.accept({FileLabel,22,0,0,18,0,0,0,0,L"foreign",L"",51});
    r.accept({Write,3,0,0,19,0,41,62,1,L"",L"",51});
    assert(r.recoveredByKey==1&&r.noFile==4&&r.missingWrites==4&&r.labels.empty());
    std::cout<<"File-key evidence isolated by process lifetime, name lifetime and confidence passed\n";
}
int main(){
    testQueues();testCorrelation();testFileLabels();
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
    Row counters{L"Phiên",L"Bộ đếm",L"private",L"",L"",unclear,L"1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21 22"};
    Export limitedShare({counters},true,true);
    assert(limitedShare.document.find(counters.reason)!=W::npos&&limitedShare.document.find(L"private")==W::npos);
    assert(limitedShare.page.find(L"tên khóa 8")!=W::npos&&limitedShare.page.find(L"Đến trễ 13")!=W::npos);
    for(W suffix:{L" 23",L"\\secret",L"123456789012345678901",L" <script>"}){
        auto bad=counters;bad.reason+=suffix;assert(readMetrics(bad).empty()&&Aliases().hide(bad).reason.empty());
    }
    counters.action=L"Tệp đã chọn";assert(Aliases().hide(counters).reason.empty());
    std::cout<<"T14 export and privacy cases passed\n";
    Router bounded(4,200,[](Row){});
    bounded.accept({Start,4,0,0,10,200});
    for(U i=1;i<=Router::cap+1;i++)bounded.accept({Open,4,0,0,10+i,0,i,i,0,L"synthetic"});
    assert(bounded.dropped==1&&bounded.names.size()==Router::cap&&bounded.requests.size()==Router::cap);
    assert(bounded.fullNames==1&&!bounded.fullRequests&&!bounded.fullKeys);
    bounded.drain();assert(bounded.requests.empty());
    Router browserTest(1,1,[](Row r){assert(r.group==proc);});
    browserTest.accept({Start,1,0,0,1,1,0,0,0,L"browserhost.exe"});
    browserTest.accept({Start,2,1,0,2,2,0,0,0,L"msedge.exe"});
    browserTest.accept({NewFile,2,0,0,3,0,0,0,0,L"private"});
    std::cout<<"T13 bounded operation tables and browser exclusion passed\n";
}
