#pragma once
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cwctype>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <stdexcept>
#include <vector>
#include <tuple>
#include <utility>

namespace it {
using W=std::wstring;
using U=std::uint64_t;
using D=std::uint32_t;
using Clock=std::chrono::steady_clock;
using namespace std::chrono_literals;
inline W num(U n){return std::to_wstring(n);}
inline W lower(W s){for(auto &c:s)c=(wchar_t)std::towlower(c);return s;}
inline W leaf(const W&s){return s.substr(s.find_last_of(L"/\\")+1);}
inline bool browser(const W& path){
    const auto n=lower(leaf(path));
    return n==L"chrome.exe"||n==L"msedge.exe"||n==L"firefox.exe"||n==L"brave.exe"||n==L"opera.exe";
}
constexpr D unknown=0xffffffffu;
enum Kind { Start=1, Exit, Open, NewFile, Close, Write, Remove, Rename, End, SetValue, DelValue, AddKey, DelKey, Send, Receive, Connect, RegOpen, RegClose, FileLabel, ForgetLabel };
struct Event {
    Kind k=Start;
    D pid=0,parent=0,status=unknown;
    U at=0,born=0,object=0,irp=0,size=0;
    W name,detail;
    U fileKey=0;
    bool byKey=false;
};
// Include heap capacity in the queue budget, not just the length of the file name.
inline U eventCost(const Event&e){return sizeof(e)+(e.name.capacity()+e.detail.capacity())*sizeof(wchar_t);}
struct QueueMeter {
    U slots,limit,items=0,bytes=0,peak=0,peakBytes=0,drops=0,first=0,last=0;
    bool reserve(U size,U at){
        if(items>=slots||size>limit-bytes){
            if(!drops||at<first)first=at;
            last=std::max(last,at);++drops;return false;
        }
        ++items;bytes+=size;peak=std::max(peak,items);peakBytes=std::max(peakBytes,bytes);return true;
    }
    void release(U size){--items;bytes-=size;}
    void clear(){items=0;bytes=0;}
};
// A sorted tail and a cursor avoid sorting or moving every retained event at
// each wake. Windows can deliver late records. Merge equal ticks stably.
struct OrderedEvents {
    QueueMeter meter{131072,24ull<<20};
    std::vector<Event> waiting;
    size_t head=0;
    U newestSent=0,late=0;
    static bool earlier(const Event&a,const Event&b){return a.at<b.at;}
    template<class Sink> void consume(std::vector<Event>&batch,U armed,U watermark,Sink sink){
        if(!std::is_sorted(batch.begin(),batch.end(),earlier))
            std::stable_sort(batch.begin(),batch.end(),earlier);
        size_t next=0;
        while(next<batch.size()&&batch[next].at<armed)++next;
        // Drain due records before charging new arrivals against the bound.
        while(head<waiting.size()||next<batch.size()){
            bool saved=head<waiting.size()&&(next==batch.size()||waiting[head].at<=batch[next].at);
            auto &e=saved?waiting[head]:batch[next];
            if(e.at>watermark)break;
            if(saved){meter.release(eventCost(e));++head;}else ++next;
            if(e.at<newestSent)++late;
            newestSent=std::max(newestSent,e.at);
            sink(std::move(e));
        }
        if(head==waiting.size()){waiting.clear();head=0;}
        else if(head>=waiting.size()/2||head+meter.items+(batch.size()-next)>meter.slots){
            waiting.erase(waiting.begin(),waiting.begin()+head);head=0;
        }
        size_t split=waiting.size();
        for(;next<batch.size();++next){
            Event &e=batch[next];
            if(meter.reserve(eventCost(e),e.at))waiting.emplace_back(std::move(e));
        }
        if(split>head&&split<waiting.size()&&waiting[split].at<waiting[split-1].at)
            std::inplace_merge(waiting.begin()+head,waiting.begin()+split,waiting.end(),earlier);
        batch.clear();
    }
};
struct Row {
    W group,action,name,other,result,confidence,reason,actor;
    U at=0,bytes=0,count=1;
    W state,identity,original;
    std::int64_t before=-1,after=-1;
    std::vector<W> fields()const{
        return {group,action,name,other,result,confidence,reason,actor,num(at),num(bytes),num(count),state,identity,original,std::to_wstring(before),std::to_wstring(after)};
    }
    static Row decode(const std::vector<W>& f){
        if(f.size()!=16)throw std::runtime_error("row");
        return {f[0],f[1],f[2],f[3],f[4],f[5],f[6],f[7],std::stoull(f[8]),std::stoull(f[9]),std::stoull(f[10]),f[11],f[12],f[13],std::stoll(f[14]),std::stoll(f[15])};
    }
};
inline const W proc=L"Tiến trình",file=L"Tệp",reg=L"Sổ đăng ký",net=L"Mạng",direct=L"Trực tiếp",linked=L"Có liên kết",unclear=L"Chưa rõ",ok=L"Thành công",unverified=L"Đã yêu cầu, chưa xác nhận";
inline W result(D status){
    if(status==unknown)return unverified;
    if(status==0xc0000022u || status==5)return L"Bị từ chối";
    if(!status)return ok;
    W message;
    switch(status){
        case 0xc01c0004u:message=L"Không dùng được ghi nhanh, có thể thử lại";break;
        case 0xc0000101u:message=L"Thư mục chưa trống";break;
        case 0xc0000034u:message=L"Không tìm thấy tên đối tượng";break;
        case 0xc000003au:message=L"Không tìm thấy đường dẫn";break;
        case 0xc0000043u:message=L"Xung đột chia sẻ tệp";break;
        case 0x104:message=L"Windows cần phân giải lại đường dẫn";break;
        case 0x103:message=L"Đang chờ xử lý";break;
        default:return L"Mã trạng thái "+num(status);
    }
    return message+L" ("+num(status)+L")";
}
inline W msiResult(D code){
    switch(code){
        case 0:return ok;
        case 1602:return L"Đã hủy";
        case 1603:return L"Lỗi nghiêm trọng";
        case 1618:return L"Đang cài gói khác";
        case 1641:return L"Đã bắt đầu khởi động lại";
        case 3010:return L"Thành công, cần khởi động lại";
        default:return L"Chưa xác minh, mã "+num(code);
    }
}
struct Limits {
    U ms=3600000,bytes=512ull<<20;
    bool closing=false;
    W stop(U elapsed,U used,bool cancel=false){
        if(closing)return {};
        W reason=cancel?L"Người dùng dừng":elapsed>=ms?L"Hết thời gian":used>=bytes?L"Đạt giới hạn dữ liệu":L"";
        if(!reason.empty())closing=true;
        return reason;
    }
    bool warn(U elapsed,U used)const{return elapsed>=ms*4/5||used>=bytes*4/5;}
};
struct Actor {D pid;U born,at,end=0;int depth=0;bool muted=false;W name;W id()const{return num(pid)+L"@"+num(born);}};
struct Router {
    D root=0; U birth=0;
    std::map<D,Actor> live;
    using ObjectId=std::tuple<D,U,U>; // Process id, creation time, object address
    using Paths=std::map<ObjectId,std::pair<W,U>>;
    Paths names,keyNames;
    // The kernel file key (not a persistent file ID) can be recycled. Keep
    // names only from the tracked actor. Invalidation may come from any actor.
    struct Label {D pid;U born,at;W name;};
    std::map<U,Label> labels;
    U recoveredByKey=0,unnamed=0,missingWrites=0,missingRename=0,missingRemove=0;
    std::map<U,std::pair<Event,Actor>> requests;
    std::set<W> confirmed;
    U dropped=0,unmatched=0,cut=0;
    U fullNames=0,fullKeys=0,fullRequests=0;
    U noFile=0,noKey=0,noResult=0;
    void missing(U&counter){++counter;++unmatched;}
    void drop(U&counter){++counter;++dropped;}
    bool found=false;
    std::function<void(Row)> emit;
    static constexpr size_t cap=16384;
    Router(D pid,U time,std::function<void(Row)> fn):root(pid),birth(time),emit(std::move(fn)){}
    void finish(Event e,const Actor&a,D status,U extra){
        if(e.name.empty()){++unnamed;missing(noFile);return;}
        W op;
        if(e.k==Open||e.k==NewFile){
            // FILE_CREATED = 2. Opening an existing file is not a mutation.
            if(e.k==Open&&status==0&&extra==1&&lower(leaf(a.name))==L"msiexec.exe"&&lower(e.name).ends_with(L".msi")){
                if(confirmed.size()<cap&&confirmed.insert(L"msi|"+a.id()+L"|"+e.name).second)
                    emit({L"Gói MSI",L"Đã mở gói",e.name,L"",L"Chưa xác minh",linked,L"Windows Installer đã mở tệp, chưa xác nhận cài thành công",a.id(),e.at});
            }
            if(e.k==Open && (status!=0 || extra!=2))return;
            if(e.k==NewFile)status=0;
            op=L"Tạo";
            W key=a.id()+L"|"+e.name;
            if(confirmed.count(key))return;
            if(confirmed.size()<cap)confirmed.insert(key);
        }else if(e.k==Write)op=L"Ghi";
        else if(e.k==Remove){op=L"Xóa";confirmed.erase(a.id()+L"|"+e.name);}
        else if(e.k==Rename){
            op=L"Đổi tên";
            if(!e.detail.empty()&&status==0){
                auto name=names.find({a.pid,a.born,e.object});
                // A delayed completion must not rename an object reopened at the same address.
                if(name!=names.end()&&name->second.second<=e.at)name->second={e.detail,e.at};
                confirmed.erase(a.id()+L"|"+e.name);
            }
        }else return;
        if(status==unknown)missing(noResult);
        emit({file,op,e.name,e.detail,result(status),status==unknown?unclear:e.byKey?linked:direct,
            e.k==NewFile?L"Sự kiện tạo tệp mới":status==unknown?L"Thiếu kết quả thao tác":e.byKey?L"Tên được ghép theo mã tệp trong cùng vòng đời tiến trình. Chưa xác minh riêng đường dẫn.":L"Ghép yêu cầu và kết quả theo mã thao tác",
            a.id(),e.at,e.k==Write?e.size:0});
    }
    void forget(const Actor &a){
        for(auto paths:{&names,&keyNames}){
            auto i=paths->lower_bound({a.pid,a.born,0});
            while(i!=paths->end()&&std::get<0>(i->first)==a.pid&&std::get<1>(i->first)==a.born)i=paths->erase(i);
        }
    }
    bool remember(Paths&paths,const Actor&a,const Event&e,U&overflow){
        auto prior=paths.find({a.pid,a.born,e.object});
        if(prior!=paths.end()){
            if(prior->second.second<=e.at)prior->second={e.name,e.at};
        }else if(paths.size()>=cap){drop(overflow);return false;}
        else paths[{a.pid,a.born,e.object}]={e.name,e.at};
        return true;
    }
    void accept(Event e){
        auto it=live.find(e.pid);
        if(e.fileKey&&(e.k==FileLabel||e.k==ForgetLabel||e.k==Rename||e.k==Remove)){
            auto old=labels.find(e.fileKey);
            if(old!=labels.end()){
                if(old->second.at>e.at&&e.k==FileLabel)return;
                labels.erase(old);
            }
        }
        if(e.k==ForgetLabel)return;
        if(e.k==Start){
            if(it!=live.end()){
                if(it->second.at>=e.at || it->second.born==e.born)return;
                forget(it->second);live.erase(it); // PID reused, old process is no longer a parent
            }
            bool main=e.pid==root && e.born==birth && birth!=0;
            auto parent=live.find(e.parent);
            if(!main && (parent==live.end() || parent->second.end || parent->second.at>e.at || parent->second.muted))return;
            int depth=main?0:parent->second.depth+1;
            if(depth>64||live.size()>=4096){++cut;return;}
            Actor a{e.pid,e.born,e.at,0,depth,browser(e.name),e.name};
            live.emplace(e.pid,a);
            found|=main;
            emit({proc,L"Mở",e.name,main?W():parent->second.id(),a.muted?L"Chỉ ghi nhận mở trình duyệt":L"Đã mở",direct,
                main?L"Khớp mã tiến trình và thời điểm tạo":L"Tiến trình con trong vòng đời của cha",a.id(),e.at});
            return;
        }
        if(e.k==End){
            auto req=requests.find(e.irp);
            if(req==requests.end()||req->second.first.at>e.at)return;
            auto pair=std::move(req->second);requests.erase(req);
            finish(std::move(pair.first),pair.second,e.status,e.size);
            return;
        }
        if(it==live.end()||e.at<it->second.at||it->second.end)return;
        auto &a=it->second;
        if(e.k==Exit){
            if(a.born!=e.born)return;
            forget(a);
            a.end=e.at;
            emit({proc,L"Thoát",a.name,L"",num(e.status),direct,L"Mã thoát của tiến trình",a.id(),e.at});
            return;
        }
        if(a.muted)return;
        if(e.k==FileLabel){
            if(e.fileKey&&!e.name.empty()){
                if(labels.size()>=cap)drop(fullNames);
                else labels.emplace(e.fileKey,Label{a.pid,a.born,e.at,std::move(e.name)});
            }
            return;
        }
        if(e.k==RegClose||e.k==Close){
            auto &paths=e.k==RegClose?keyNames:names;
            auto old=paths.find({a.pid,a.born,e.object});
            if(old!=paths.end()&&old->second.second<=e.at)paths.erase(old);
            return;
        }
        if(e.k==RegOpen||e.k==AddKey){
            if(e.name.empty()&&e.irp){
                auto base=keyNames.find({a.pid,a.born,e.irp});
                if(base!=keyNames.end()&&base->second.second<=e.at)e.name=base->second.first;
            }
            if(!e.name.empty()&&!e.detail.empty()&&e.detail.front()!=L'\\')e.name+=L"\\";
            e.name+=e.detail;e.detail.clear();
            if(e.status==0&&e.object&&!e.name.empty()){
                remember(keyNames,a,e,fullKeys);
            }
            if(e.k==RegOpen){
                if(e.status==0xc0000022u)emit({reg,L"Mở khóa",e.name,L"",result(e.status),direct,L"Yêu cầu mở khóa bị từ chối",a.id(),e.at});
                return;
            }
        }
        if(e.k>=SetValue && e.k<=DelKey){
            if(e.name.empty()){
                auto key=keyNames.find({a.pid,a.born,e.object});
                if(key!=keyNames.end()&&key->second.second<=e.at)e.name=key->second.first;
                else {missing(noKey);e.name=L"(không xác định được khóa)";}
            }
            W op=e.k==SetValue?L"Đặt giá trị":e.k==DelValue?L"Xóa giá trị":e.k==AddKey?L"Tạo khóa":L"Xóa khóa";
            if(e.k==AddKey && e.status==0 && e.size!=1)return;
            emit({reg,op,e.name,e.detail,result(e.status),(e.status==unknown||e.name==L"(không xác định được khóa)")?unclear:direct,
                L"Kết quả sự kiện Windows, không lưu nội dung giá trị",a.id(),e.at});
        }else if(e.k>=Send){
            emit({net,e.k==Send?L"Gửi":e.k==Receive?L"Nhận":L"Kết nối",e.name,e.detail,L"Đã quan sát",direct,L"Mã tiến trình trong dữ liệu mạng",a.id(),e.at,e.size});
        }else{
            if(e.k==Open || e.k==NewFile){
                if(!remember(names,a,e,fullNames))return;
                if(e.k==NewFile){finish(std::move(e),a,0,2);return;}
            }else{
                auto n=names.find({a.pid,a.born,e.object});
                if(n!=names.end() && n->second.second<=e.at){
                    if(e.k==Rename && !e.name.empty())e.detail=e.name;
                    e.name=n->second.first;
                }
                if(e.name.empty()&&e.k==Write&&e.fileKey){
                    auto label=labels.find(e.fileKey);
                    if(label!=labels.end()&&label->second.pid==a.pid&&label->second.born==a.born&&label->second.at<=e.at){
                        e.name=label->second.name;e.byKey=true;++recoveredByKey;
                    }
                }
                if(e.name.empty()){
                    if(e.k==Write)++missingWrites;
                    else if(e.k==Rename)++missingRename;
                    else if(e.k==Remove)++missingRemove;
                    else ++unnamed;
                    missing(noFile);return;
                }
            }
            if(e.irp==0){finish(e,a,unknown,0);return;}
            auto old=requests.find(e.irp);
            if(requests.size()>=cap&&old==requests.end()){drop(fullRequests);return;}
            if(old!=requests.end()){
                auto &prev=old->second.first;
                if(prev.k==e.k && (e.k==Rename || e.k==Remove)&&old->second.second.born==a.born&&
                   old->second.second.pid==a.pid&&prev.object==e.object){
                    if(!e.detail.empty())prev.detail=e.detail;
                    return;
                }
                finish(prev,old->second.second,unknown,0);
            }
            requests[e.irp]={std::move(e),a};
        }
    }
    void drain(){
        for(auto &[id,p]:requests)finish(p.first,p.second,unknown,0);
        requests.clear();
    }
};
inline void ordered(std::vector<Event>& events,Router &r){
    std::stable_sort(events.begin(),events.end(),[](const Event&a,const Event&b){return a.at<b.at;});
    for(auto &e:events)r.accept(std::move(e));
    events.clear();
}
struct Volume {std::int64_t delta=0;U unknownSize=0,temporary=0,remaining=0;};
inline std::map<W,Volume> volumes(const std::vector<Row>& rows){
    std::map<W,Volume> out;std::set<W> seen;
    for(auto it=rows.rbegin();it!=rows.rend();++it){
        auto &r=*it;
        if(r.group!=file||r.result!=ok||r.confidence!=direct||r.state==L"Thư mục")continue;
        W path=r.action==L"Đổi tên"&&!r.other.empty()?r.other:r.name;
        if(!seen.insert(r.identity.empty()?lower(path):r.identity).second)continue;
        auto &v=out[path.size()>1&&path[1]==L':'?path.substr(0,2):unclear];
        if(r.after>=0&&r.state==L"Còn tồn tại")++v.remaining;
        if(r.before==0&&r.state==L"Đã mất")++v.temporary;
        if(r.before<0||r.after<0)++v.unknownSize;
        else v.delta+=r.after-r.before;
    }
    return out;
}
}
