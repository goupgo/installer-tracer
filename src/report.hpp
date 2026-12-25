#pragma once
#include "model.hpp"
#include <sstream>
#include <iomanip>
namespace it {
inline W html(const W&s){
    W v;
    for(auto c:s)switch(c){
        case L'&':v+=L"&amp;";break;case L'<':v+=L"&lt;";break;
        case L'>':v+=L"&gt;";break;case L'"':v+=L"&quot;";break;case L'\'':v+=L"&#39;";break;
        default:if(c>=32||c==L'\n'||c==L'\r')v+=c;
    }
    return v;
}
inline W csv(const W&s){
    W v=L"\"";
    auto i=s.find_first_not_of(L" \t\r\n\ufeff");
    if((i!=W::npos&&W(L"=+-@").find(s[i])!=W::npos)||(!s.empty()&&s[0]<32))v+=L"'";
    for(auto c:s){if(c==L'"')v+=c;v+=c;}
    return v+L"\"";
}
inline W json(const W&s){
    std::wostringstream out;out<<L'"';
    for(auto c:s){
        if(c==L'"'||c==L'\\')out<<L'\\'<<c;
        else if(c<32||c==L'<'||c==L'>'||c==L'&'||(c>=0xd800&&c<=0xdfff))
            out<<L"\\u"<<std::hex<<std::setw(4)<<std::setfill(L'0')<<unsigned(c);
        else out<<c;
    }
    out<<L'"';return out.str();
}
inline std::vector<W> readMetrics(const Row&r){
    if(r.group!=L"Phiên"||r.action!=L"Bộ đếm"||r.reason.size()>462||r.reason.find_first_not_of(L"0123456789 ")!=W::npos)return {};
    std::wistringstream src(r.reason);std::vector<W> fields;W v;
    while(src>>v){if(v.size()>20)return {};fields.push_back(v);}
    if(fields.size()!=22)return {};
    return fields;
}
inline W publicMetrics(const Row&r){
    auto d=readMetrics(r);
    if(d.empty())return {};
    return L"Bỏ qua · đầu vào "+d[0]+L", sắp xếp "+d[1]+L", bảng tệp "+d[2]+L", bảng khóa "+d[3]+L", bảng yêu cầu "+d[4]+
           L", kênh gửi "+d[5]+L". Chưa ghép · thiếu tên tệp "+d[6]+L", tên khóa "+d[7]+L", kết quả "+d[8]+L". Đến trễ "+d[12]+L".";
}
struct Aliases {
    std::map<W,W> table;
    W alias(const W&s){
        if(s.empty())return {};
        auto [i,added]=table.emplace(s,L"");if(added)i->second=L"ID-"+num(table.size());return i->second;
    }
    Row hide(Row r){
        r.name=alias(r.name);r.original.clear();r.identity=alias(r.identity);
        if(r.group!=net||(!r.other.starts_with(L"TCP/")&&!r.other.starts_with(L"UDP/"))||r.other.find_first_not_of(L"0123456789",4)!=W::npos)r.other=alias(r.other);
        r.actor=alias(r.actor);
        if(readMetrics(r).empty())r.reason.clear();
        if(r.group==L"Phiên"||r.group==L"Sản phẩm"||r.group==L"Cấu hình"||r.group==L"Đối chiếu"){
            r.result=alias(r.result);r.state=alias(r.state);
        }
        return r;
    }
};
inline const std::array<W,16> titles={L"Nhóm",L"Thao tác",L"Đối tượng",L"Liên kết",L"Kết quả",L"Căn cứ",L"Giải thích",L"Tiến trình",L"Mốc (µs)",L"Byte quan sát",L"Số lần",L"Trạng thái cuối",L"Định danh",L"Tên nguồn",L"Byte trước",L"Byte sau"};
inline const std::array<W,16> keys={L"group",L"operation",L"name",L"related",L"result",L"confidence",L"reason",L"actor",L"microseconds",L"bytes",L"count",L"state",L"objectId",L"sourceName",L"before",L"after"};
inline W summary(const std::vector<Row>&rows){
    W s;
    for(auto &[drive,v]:volumes(rows)){
        s+=drive+L"  "+std::to_wstring(v.delta)+L" byte đã xác nhận   ·   "+num(v.remaining)+L" tệp còn lại   ·   "+num(v.temporary)+L" tệp tạm đã mất   ·   "+num(v.unknownSize)+L" chưa đủ số liệu\n";
    }
    if(s.empty())s=L"Chưa đủ bằng chứng để tính dung lượng theo ổ.";
    return s;
}
struct Export {
    std::map<W,W> tables;
    W page,document;
    Export(const std::vector<Row>&rows,bool share,bool partial){
        Aliases mask;
        W mode=share?L"Đã che thông tin":L"Cục bộ";
        W quality=partial?L"Ghi một phần":L"Đã kết thúc trong phạm vi nguồn đã bật";
        W stats,checks;
        std::map<W,U> groups;
        for(const auto&r:rows){
            groups[r.group]++;
            if(r.group==L"Phiên"&&r.action==L"Bộ đếm")stats=publicMetrics(r);
            if(!share&&((r.group==L"Phiên"&&r.action==L"Chất lượng")||
              (r.group==L"Cấu hình"&&r.name==L"Tác vụ theo lịch")))checks+=L"<p>"+html(r.reason)+L"</p>";
        }
        page=LR"IT(<!doctype html><html lang="vi"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><meta http-equiv="Content-Security-Policy" content="default-src 'none'; style-src 'unsafe-inline'; base-uri 'none'; form-action 'none'"><title>InstallTracker · Nhật ký cài đặt</title>
<style>*{box-sizing:border-box}body{margin:0;background:#f2f6f7;color:#112b36;font:15px/1.55 "Segoe UI",sans-serif}header{background:#112b36;color:#fff;padding:20px 4vw;font-size:21px;font-weight:650}header small{float:right;color:#96e4d8;font-size:14px}main{padding:18px 4vw 32px}h1{font-size:26px;margin:0 0 12px}article,section{background:white;margin:10px 0;border:1px solid #d9e5e5;border-radius:12px}article{padding:15px 20px;white-space:pre-line}aside{display:flex;gap:10px;flex-wrap:wrap}aside span{border:1px solid #d2e3e2;border-radius:10px;flex:1;padding:10px 15px;background:white;white-space:nowrap}aside b{display:block;font-size:21px;color:#087366;font-variant-numeric:tabular-nums}p{margin:8px 0}section{overflow:auto;max-height:70vh}table{border-collapse:separate;border-spacing:0;font-size:14px;width:100%}th,td{padding:9px 12px;border-bottom:1px solid #e3ebed;min-width:115px;text-align:left;vertical-align:top;overflow-wrap:anywhere}td:nth-child(3){min-width:300px}td:nth-child(7){min-width:255px}th{position:sticky;top:0;background:#12424a;color:white;white-space:nowrap}tr:nth-child(even){background:#f8fafb}tr:hover{background:#def4ef}details{padding:8px 0;color:#40565f}summary{color:#085d56;cursor:pointer}@media print{section{max-height:none;overflow:visible}table{font-size:7pt}td,th{min-width:0!important;padding:2px;white-space:normal}}</style>
<header>InstallTracker<small>)IT"+html(mode)+L"</small></header><main><h1>"+html(quality)+L"</h1><aside>";
        for(auto&[title,n]:groups)page+=L"<span>"+html(title)+L"<b>"+num(n)+L"</b></span>";
        page+=L"</aside><article>"+html(summary(rows))+L"</article>";
        if(!stats.empty())page+=L"<p>"+html(stats)+L"</p>";
        page+=checks+L"<details><summary>Cách đọc số liệu và giới hạn</summary><p>Các ô đếm số dòng sau khi gộp. Cột Số lần cho biết số thao tác trên từng dòng. Chỉ tính thay đổi dung lượng logic đã xác minh. Không thể suy ra quyền sở hữu độc quyền. Windows có thể chặn yêu cầu trước khi phát sự kiện. Bản chia sẻ giữ số đếm chẩn đoán và che đường dẫn.</p></details><section><table><thead><tr>";
        W header;
        for(auto &t:titles){page+=L"<th>"+html(t)+L"</th>";if(!header.empty())header+=L",";header+=csv(t);}
        page+=L"</tr></thead><tbody>";
        document=W(L"{\"schema\":1,\"limitations\":[\"registry_denial_may_be_missing\",\"unattributed_external_installers\"],\"redacted\":")+(share?L"true":L"false")+L",\"partial\":"+(partial?L"true":L"false")+L",\"rows\":[";
        bool comma=false;
        for(auto &item:rows){
            auto r=share?mask.hide(item):item;
            auto f=r.fields();
            auto &table=tables[r.group];
            if(table.empty())table=header+L"\r\n";
            if(comma)document+=L",";
            comma=true;document+=L"{";page+=L"<tr>";
            for(int i=0;i<16;i++){
                if(i){table+=L",";document+=L",";}
                bool missing=i>=14&&f[i]==L"-1";
                bool numeric=(i>=8&&i<=10)||i>=14;
                table+=csv(missing?L"":f[i]);
                document+=json(keys[i])+L":"+(missing?L"null":numeric?f[i]:json(f[i]));
                page+=L"<td>"+(missing?L"—":html(f[i]))+L"</td>";
            }
            page+=L"</tr>";document+=L"}";table+=L"\r\n";
        }
        document+=L"]}";page+=L"</tbody></table></section></main></html>";
    }
};
}
