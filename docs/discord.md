# InstallTracker 0.1.1 · Nhận đường dẫn và theo dõi Discord

## Lỗi đã sửa

Khi đã có một cửa sổ mở, bản 0.1 chỉ đưa cửa sổ đó lên trước rồi thoát. Vì vậy lệnh chuột phải có thể hiện đúng mà hai nút chạy vẫn mờ. Bản 0.1.1 chuyển đường dẫn từ tiến trình thứ hai về cửa sổ đang rảnh. Sau khi đọc xong tệp, người dùng quyết định chạy, theo dõi hoặc hủy. Nếu đang ghi, cửa sổ giữ nguyên bộ cài hiện tại.

## Phạm vi thử

Dùng máy Windows Server 2025 tạm thời. Hai tiến trình kiểm thử gọi cùng mã tiếp nhận đường dẫn và xử lý cửa sổ như ứng dụng. Đã thử đường dẫn có dấu tiếng Việt, khoảng trắng và ngoặc. Kiểm tra đường dẫn, mã nhận diện hiển thị, trạng thái hai nút và việc giữ nguyên lựa chọn khi mô phỏng trạng thái đang ghi.

Máy thử tải riêng bộ cài Discord x64 1.0.9275 từ Discord, đối chiếu với [danh mục WinGet của Microsoft](https://github.com/microsoft/winget-pkgs/blob/master/manifests/d/Discord/Discord/1.0.9275/Discord.Discord.installer.yaml) và kiểm tra chữ ký Windows của Discord Inc. Tệp dài 164.678.072 byte, có mã SHA-256 `03E2179416784ED9B181BEC6DBC15EF8E451F2DFA69B2C81EBBB97DAE7B892DE`.

Bước theo dõi khởi chạy bộ cài riêng với tùy chọn cài tự động `-s`. Không đăng nhập Discord. Chỉ công bố số đếm tổng hợp. Không đóng gói bộ cài, dữ liệu phiên hoặc thông tin tài khoản.

## Kết quả

**Đã nhận đúng đường dẫn và xác nhận hai tệp chính. Phiên ghi còn thiếu dữ liệu.** Mã thoát 0 cùng việc kiểm tra trên đĩa cho thấy bộ cài đã hoàn tất. Bộ ghi quan sát được thao tác thành công tại cả hai đường dẫn dưới đây và tìm thấy hai tệp tương ứng sau khi cài.

- `%LOCALAPPDATA%\Discord\Update.exe`
- `%LOCALAPPDATA%\Discord\app-1.0.9275\Discord.exe`

| Đã đo | Kết quả trên máy thử |
|---|---|
| Lượt mở tiến trình | 1 DiscordSetup.exe, 2 Update.exe, 5 Discord.exe và 12 tiến trình khác |
| Sự kiện đưa vào bộ gộp | 116.889, còn 672 dòng sau khi gộp |
| Đường dẫn trong thao tác tạo, ghi hoặc đổi tên thành công | 241 đường dẫn khác nhau, có thể gồm cả tệp tạm |
| Thao tác sổ đăng ký báo thành công | 52 |
| Dòng hoạt động mạng sau khi gộp | 10 |
| Mất sự kiện hoặc bộ đệm do Windows báo, tràn hàng đợi, lỗi giải mã và cắt nhánh | Từng bộ đếm đều bằng 0 |
| Chưa ghép đủ thông tin | 204 lượt |
| Bộ ghi | Nhận diện được tiến trình gốc, xác nhận đã dừng |

204 lượt chưa ghép có thể liên quan đến thiếu đường dẫn, tên khóa hoặc kết quả thao tác. Chưa phân loại từng lượt. Đây là lý do ứng dụng sẽ đánh dấu **Ghi một phần** với số liệu trên. Không dùng con số 241 để suy ra số tệp còn lại hoặc quyết định xóa tệp.

**Tệp InstallTracker.exe 0.1.1** có mã SHA-256 `C988E363FCAC716693573B145D3BC247C8309217D5505A55542921C213F017C5`.

## Nhật ký thử riêng cho Discord

1. [Lượt 1](https://github.com/goupgo/installer-tracer/actions/runs/51701717231) · [5b0263c](https://github.com/goupgo/installer-tracer/tree/5b0263c33138d9c1dcf479b59c3d1f420860f6a6) · Đã nhận đúng tệp. Bài đo riêng giữ mỗi sự kiện thành một dòng và dừng ở ngưỡng 60.000 dòng, trước khi có kết quả cuối phiên.
2. [Lượt 2](https://github.com/goupgo/installer-tracer/actions/runs/51702027692) · [5dc0b97](https://github.com/goupgo/installer-tracer/tree/5dc0b97cc1b73174a65c5ec0b28fbc2818420e17) · Kiểm tra giả thuyết cách đếm của bài đo gây dừng sớm. Dùng chung mã gộp sự kiện của ứng dụng, giữ giới hạn 60.000 dòng và 48 MiB dữ liệu ước tính. Số liệu phía trên thuộc lượt này. Các tiêu chí thử riêng đã đạt, gồm xác nhận hai tệp trên đĩa và trong dữ liệu theo dõi. Phép thử cho phép tồn tại lượt chưa ghép, và ứng dụng vẫn phải báo thiếu dữ liệu.

## Giới hạn

Chưa thử bấm trực tiếp trong Trình khám phá tệp của Windows 11, hộp thoại nâng quyền hay toàn bộ luồng lưu và mở lại phiên Discord bằng giao diện. Chưa chạy lại toàn bộ T01–T23 của bản 0.1. T02 vẫn còn lỗi khi Windows từ chối ghi qua khóa sổ đăng ký chỉ cho đọc mà bộ ghi không thấy yêu cầu. Số liệu quan sát không chứng minh đã ghi đủ mọi thay đổi. Bản thử nghiệm chưa ký số, chỉ nên dùng trong máy ảo biệt lập.
