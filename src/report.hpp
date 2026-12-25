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
        r.reason.clear();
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
        page=LR"(<!doctype html><html lang="vi"><meta charset="utf-8"><meta http-equiv="Content-Security-Policy" content="default-src 'none'; style-src 'unsafe-inline'; base-uri 'none'; form-action 'none'"><title>InstallTracker</title><style>body{margin:36px;font:15px 'Segoe UI',sans-serif;color:#183138;background:#f6f9f9}h1{font-weight:600;color:#00594e}article{background:#e0efec;padding:18px;white-space:pre-line;line-height:1.7}table{border-collapse:collapse;font-size:14px;background:white;margin-top:24px}td,th{padding:10px;border-bottom:1px solid #dce7e5;text-align:left;vertical-align:top;overflow-wrap:anywhere;min-width:78px}td:nth-child(3){min-width:240px}th{position:sticky;top:0;background:#154a49;color:white}tr:hover{background:#f0faf9}</style><h1>InstallTracker</h1><p>)"+mode+L" · "+quality+L"</p><article>"+html(summary(rows))+L"</article><p>Chỉ tính thay đổi dung lượng logic đã xác minh. Các dấu vết quan sát được không chứng minh quyền sở hữu riêng. Yêu cầu ghi sổ đăng ký bị chặn sớm có thể không xuất hiện.</p><table><thead><tr>";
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
        document+=L"]}";page+=L"</tbody></table></html>";
    }
};
}
