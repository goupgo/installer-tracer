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
enum Kind { Start=1, Exit, Open, NewFile, Close, Write, Remove, Rename, End, SetValue, DelValue, AddKey, DelKey, Send, Receive, Connect, RegOpen, RegClose };
struct Event {
    Kind k=Start;
    D pid=0,parent=0,status=unknown;
    U at=0,born=0,object=0,irp=0,size=0;
    W name,detail;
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
    return status==0?ok:L"Mã trạng thái "+num(status);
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
    std::map<std::pair<U,U>,std::pair<W,U>> names;
    std::map<U,std::pair<Event,Actor>> requests;
    std::map<std::pair<U,U>,W> keyNames;
    std::set<W> confirmed;
    U dropped=0,unmatched=0,cut=0;
    bool found=false;
    std::function<void(Row)> emit;
    static constexpr size_t cap=16384;
    Router(D pid,U time,std::function<void(Row)> fn):root(pid),birth(time),emit(std::move(fn)){}
    void finish(Event e,const Actor&a,D status,U extra){
        if(e.name.empty()){++unmatched;return;}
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
                names[{a.born,e.object}]={e.detail,e.at};
                confirmed.erase(a.id()+L"|"+e.name);
            }
        }else return;
        if(status==unknown)++unmatched;
        emit({file,op,e.name,e.detail,result(status),status==unknown?unclear:direct,
            e.k==NewFile?L"Sự kiện tạo tệp mới":status==unknown?L"Thiếu kết quả thao tác":L"Ghép yêu cầu và kết quả theo mã thao tác",
            a.id(),e.at,e.k==Write?e.size:0});
    }
    void accept(Event e){
        auto it=live.find(e.pid);
        if(e.k==Start){
            if(it!=live.end()){
                if(it->second.at>=e.at || it->second.born==e.born)return;
                live.erase(it); // PID reused, old process is no longer a parent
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
            for(auto i=names.lower_bound({a.born,0});i!=names.end()&&i->first.first==a.born;)i=names.erase(i);
            for(auto i=keyNames.lower_bound({a.born,0});i!=keyNames.end()&&i->first.first==a.born;)i=keyNames.erase(i);
            a.end=e.at;
            emit({proc,L"Thoát",a.name,L"",num(e.status),direct,L"Mã thoát của tiến trình",a.id(),e.at});
            return;
        }
        if(a.muted)return;
        if(e.k==RegClose){keyNames.erase({a.born,e.object});return;}
        if(e.k==RegOpen||e.k==AddKey){
            if(e.name.empty()&&e.irp){
                auto base=keyNames.find({a.born,e.irp});
                if(base!=keyNames.end())e.name=base->second;
            }
            if(!e.name.empty()&&!e.detail.empty()&&e.detail.front()!=L'\\')e.name+=L"\\";
            e.name+=e.detail;e.detail.clear();
            if(e.status==0&&e.object&&!e.name.empty()){
                if(keyNames.size()<cap)keyNames[{a.born,e.object}]=e.name;
                else ++dropped;
            }
            if(e.k==RegOpen){
                if(e.status==0xc0000022u)emit({reg,L"Mở khóa",e.name,L"",result(e.status),direct,L"Yêu cầu mở khóa bị từ chối",a.id(),e.at});
                return;
            }
        }
        if(e.k>=SetValue && e.k<=DelKey){
            if(e.name.empty()){
                auto key=keyNames.find({a.born,e.object});
                if(key!=keyNames.end())e.name=key->second;
                else {++unmatched;e.name=L"(không xác định được khóa)";}
            }
            W op=e.k==SetValue?L"Đặt giá trị":e.k==DelValue?L"Xóa giá trị":e.k==AddKey?L"Tạo khóa":L"Xóa khóa";
            if(e.k==AddKey && e.status==0 && e.size!=1)return;
            emit({reg,op,e.name,e.detail,result(e.status),(e.status==unknown||e.name==L"(không xác định được khóa)")?unclear:direct,
                L"Kết quả sự kiện Windows, không lưu nội dung giá trị",a.id(),e.at});
        }else if(e.k>=Send){
            emit({net,e.k==Send?L"Gửi":e.k==Receive?L"Nhận":L"Kết nối",e.name,e.detail,L"Đã quan sát",direct,L"Mã tiến trình trong dữ liệu mạng",a.id(),e.at,e.size});
        }else if(e.k==Close){names.erase({a.born,e.object});}
        else{
            if(e.k==Open || e.k==NewFile){
                if(names.size()>=cap){++dropped;return;}
                names[{a.born,e.object}]={e.name,e.at};
                if(e.k==NewFile){finish(e,a,0,2);return;}
            }else{
                auto n=names.find({a.born,e.object});
                if(n!=names.end() && n->second.second<=e.at){
                    if(e.k==Rename && !e.name.empty())e.detail=e.name;
                    e.name=n->second.first;
                }else if(e.name.empty()){++unmatched;return;}
            }
            if(e.irp==0){finish(e,a,unknown,0);return;}
            if(requests.size()>=cap){++dropped;return;}
            auto old=requests.find(e.irp);
            if(old!=requests.end()){
                auto &prev=old->second.first;
                if(prev.k==e.k && (e.k==Rename || e.k==Remove)){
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
