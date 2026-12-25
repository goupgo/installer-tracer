# Kết quả kiểm thử InstallTracker 0.1

**Bản thử nghiệm, chưa đủ điều kiện phát hành.** Bộ kiểm tra tổng thể vẫn báo lỗi. Các kết quả dưới đây thuộc máy Windows Server 2025 dùng một lần và phép thử mô phỏng. Chưa chạy trên máy cá nhân hoặc Windows 11 có hộp thoại nâng quyền tương tác.

## Định danh bản kiểm tra

- Mã nguồn đã biên dịch là [cd644aee5cfaa075630420207e8fe2dbe4c4174d](https://github.com/goupgo/installer-tracer/tree/cd644aee5cfaa075630420207e8fe2dbe4c4174d). [Lần chạy số 8](https://github.com/goupgo/installer-tracer/actions/runs/51699130764) trên windows-2025, ảnh hệ thống 20261213.340.1, Windows 10.0.26100.0, PowerShell 7.6.11, Visual Studio 2026 Developer PowerShell v18.13.0.
- Tệp InstallTracker.exe cho Windows x64, chưa ký số. SHA-256 của tệp chạy là 0C7F97C0F00CD7F63FA24F92DA31DF64625FEF1877D9862A71E1CFBB7BBADFC1.
- Phần độc lập cũng đã chạy trên Debian với GCC 14, C++20 và Python. Phép thử với bộ phát hiện lỗi truy cập bộ nhớ và hành vi không xác định đã qua khi tắt riêng kiểm tra rò rỉ. Trình kiểm tra rò rỉ không hoạt động trong môi trường này. Chưa kết luận không có rò rỉ bộ nhớ.
- Chỉ dùng các thư viện hệ thống của Windows và thư viện C++ liên kết tĩnh. Tệp docs/build-inputs.lock ghi các mã phiên bản GitHub Actions và thông tin môi trường. Chưa cố định bản vá của toàn bộ công cụ biên dịch hoặc thư viện hệ điều hành.

## Đọc bảng

“Đã chạy đạt” chỉ áp dụng cho phạm vi ghi ngay trong cột bằng chứng. “Chưa chạy đủ” nghĩa là đã thử một phần nhưng chưa thể kết luận cho toàn bộ kịch bản. “Đã chạy lỗi” giữ nguyên ngay cả khi các phép thử khác trong cùng nhóm thành công.

| Mã | Trạng thái | Bằng chứng và phần còn thiếu |
|---|---|---|
| T01 | Đã chạy đạt | 100 tệp được tạo và ghi, xóa 10, đổi tên 5 có liên kết, kết quả thực trên đĩa còn 90 tệp. Bộ thử đối chiếu số tệp và các tên duy nhất. |
| T02 | Đã chạy lỗi | Cả hai kiến trúc ghi nhận 25/25 giá trị. Với khóa được chụp trước trong bài thử, phân loại đúng 20 giá trị mới và 5 thay đổi. Thao tác ghi qua khóa chỉ cho đọc trả lỗi thật nhưng không xuất hiện ở nguồn chính hoặc nguồn cổ điển. Không thể khẳng định mọi lần ghi bị từ chối đều được báo. |
| T03 | Đã chạy đạt | Bốn giai đoạn có tệp đánh dấu. A mở B rồi thoát, B đợi 16,5 giây và mở C, C gọi Windows Installer rồi mở ứng dụng. Đã thấy gói MSI và dừng ghi trước khi ứng dụng thoát. |
| T04 | Đã chạy đạt | Gói MSI tự tạo trả mã 0. Xác nhận thành phần, tệp, lối tắt và khóa. Sau khi gỡ, tệp chính đã mất và tệp user.ini do ứng dụng tạo vẫn còn. |
| T05 | Chưa chạy đủ | Đã nhận 14 byte thử qua TCP nội bộ, thấy tệp tạm và tệp đích. Chưa kiểm tra giải nén gói tải về rồi mở gói thứ hai, mạng ngoài hoặc IPv6. |
| T06 | Chưa chạy đủ | Không gán tệp đánh dấu của tiến trình độc lập vào phiên. Chưa đo trường hợp hai đường dẫn có tên tệp giống hệt nhau hoặc giao việc cho dịch vụ đã chạy từ trước. |
| T07 | Đã chạy đạt | Đã nhận diện hai gói MSI cùng dùng một tệp. Gỡ gói A, tệp vẫn còn và gói B vẫn đăng ký. Lần quét lại giữ nhãn có thể dùng chung. |
| T08 | Chưa chạy đủ | Tệp có mốc đầu 5 MiB tăng lên 8 MiB được tính đúng 3 MiB. Hai liên kết cứng chỉ tính một lần. Chưa xác minh đủ kịch bản nhiều ổ thật, tệp đám mây và đường dẫn dài. |
| T09 | Chưa chạy đủ | Kiểm tra mô phỏng mã hủy và cần khởi động lại. Chưa thực hiện nâng cấp đổi mã sản phẩm hoặc khởi động lại thật. |
| T10 | Chưa chạy đủ | Đã chặn thay thế tệp đang giữ và không mở bộ cài khi lần kiểm tra cuối bị từ chối. Chưa thử người dùng từ chối hộp thoại nâng quyền trên Windows 11. |
| T11 | Đã chạy đạt trên máy chủ | 20/20 phiên cùng tài khoản, cùng mức quyền, ghi được cả tệp đầu và tiến trình con thoát nhanh. Chưa xác minh chuyển quyền trên máy có UAC (hộp thoại nâng quyền Windows) bật. |
| T12 | Chưa chạy đủ | Đọc lại được phần SQLite đã ghi, thử xung đột phiên cùng tên. Chưa thử mất điện, rút ổ hoặc buộc dừng cả hai tiến trình cùng lúc. |
| T13 | Chưa chạy đủ | Dữ liệu giả làm đầy bảng chờ ghép, vượt giới hạn một mục và đếm được mục đó. Chưa gây mất bộ đệm thật khi tải nặng trên Windows. |
| T14 | Chưa chạy đủ | Dữ liệu giả gồm thư điện tử, chuỗi bí mật trong lỗi, thẻ HTML và công thức bảng tính. Kiểm tra che dữ liệu, kiểu số, ký tự đặc biệt và ghi tệp. Chưa đánh giá mọi trường của báo cáo do nguồn ngoài chỉnh sửa. |
| T15 | Chưa chạy đủ | Tạo và gỡ lệnh trong vùng sổ đăng ký thử, giữ lệnh mặc định. Tạo thành công các thành phần giao diện ở cửa sổ ẩn và thử lọc. Chưa bấm chuột thật trong Explorer. |
| T16 | Chưa chạy đủ | Đã xóa một tệp đã biết sau khi dừng, quét lại thấy đã mất. Không lập danh sách toàn bộ tệp mới xuất hiện trong khoảng không ghi. |
| T17 | Đã chạy đạt cho khoảng nghỉ | Tiến trình gốc đã thoát. Sau 16,5 giây, bộ ghi vẫn nhận được giai đoạn tiếp theo. Tác vụ tải qua dịch vụ BITS chưa được xác minh. |
| T18 | Đã chạy đạt | Dừng ghi khi bộ thử còn hoạt động. Sau khi dừng, chương trình thử tiếp tục ghi tệp cuối và tự thoát. |
| T19 | Chưa chạy đủ | Chặn bản sao cùng định danh tệp. Phiên thử có cơ sở dữ liệu được mở lại, thấy tệp đánh dấu và không gán tệp lịch sử vào kết quả cài. Chưa thử bấm hai lần liên tiếp trên Explorer thật. |
| T20 | Đã chạy đạt | Kiểm tra chuỗi chạy lại cùng tên EXE, giới hạn độ sâu, chu trình đổi tên và liên kết thư mục quay về gốc. Không tạo vòng lặp tiến trình thật. |
| T21 | Chưa chạy đủ | Thử hạn thời gian và dung lượng bằng số liệu mô phỏng, gọi dừng hai lần trên Windows. Chưa ép ổ thật hết dung lượng hoặc gây treo mọi nguồn. |
| T22 | Chưa chạy đủ | Đã kiểm tra tĩnh quyền, phiên bản hành động, thời hạn và mô phỏng điều kiện kích hoạt. Không có quy trình phát hành tự động. Chưa tạo thẻ hoặc thử phát hành. |
| T23 | Đã chạy đạt trong mô phỏng | Bộ đếm từ chối trạng thái cần chờ, giới hạn lần thử hạ tầng, dừng khi quay lại kết quả cũ, không vượt ba lần sửa một nguyên nhân và tám lượt. Không tự gửi yêu cầu lên GitHub. |

## Ý nghĩa của các số đếm

Trong lần kiểm tra x64 chính, nhóm tệp đánh dấu đạt 100/100 tên tạo mới, 100/100 tên được ghi, 10/10 lần xóa, 5/5 liên kết đổi tên và không có tệp đánh dấu của tiến trình gây nhiễu bị gán nhầm. Kiểm tra này chưa tính độ chính xác cho toàn bộ hoạt động của hệ điều hành. Trong 26 yêu cầu ghi giá trị của bộ thử, 25 thành công được ghi nhận, một lần bị từ chối bị bỏ sót. Nếu tính cả lần từ chối, mức bao phủ của riêng nhóm này là 25/26, khoảng 96,2%.

Bộ đếm của phiên x64 báo 0 sự kiện ETW (cơ chế ghi sự kiện Windows) bị mất, 0 bộ đệm thời gian thực mất, 0 lần tràn hàng đợi và 0 lỗi giải mã được đếm. Vẫn có 3 mục chưa ghép được, trong đó 2 thao tác đặt giá trị thiếu tên khóa ngoài nhóm 25 giá trị đã xác định. Không cộng các loại số đếm khác đơn vị. Có 897 sự kiện nội bộ đã được loại. Các số trên không cho biết tỷ lệ phát hiện phổ quát.

## Hiệu năng

Năm cặp xen kẽ trên cùng một máy ảo. Mỗi lượt dùng thư mục mới và cùng chương trình nhỏ tạo 100 tệp dữ liệu cùng một tệp đánh dấu. Các thời gian dưới đây tính bằng mili giây. Khoảng chạy lấy từ thời điểm tiến trình được Windows tạo và kết thúc.

| Cặp | Bình thường | Có ghi | Chênh lệch | Chuẩn bị bộ ghi | Dừng ghi | Bộ nhớ lấy mẫu (MiB) |
|---:|---:|---:|---:|---:|---:|---:|
| 1 | 50.92 | 48.95 | -1.97 | 1141.54 | 53.92 | 7.19 |
| 2 | 49.55 | 69.20 | +19.65 | 1150.56 | 56.09 | 6.00 |
| 3 | 45.90 | 51.95 | +6.05 | 1150.02 | 57.78 | 6.06 |
| 4 | 46.34 | 53.08 | +6.74 | 1342.61 | 56.88 | 5.89 |
| 5 | 45.63 | 49.47 | +3.84 | 1139.29 | 75.77 | 5.99 |

Trung vị chạy thường **46.34 ms**, có ghi **51.95 ms**, chênh hai trung vị **+5.61 ms**. Trung vị chuẩn bị **1150.02 ms**, dừng **56.88 ms**. Mức cao nhất quan sát được của tổng bộ nhớ riêng hai tiến trình là **7.19 MiB**. Trung vị thời gian CPU của tiến trình điều phối và thu là 62.50 ms, dữ liệu ghi theo bộ đếm vào ra là 139100 byte.

Chênh lệch hai trung vị là khoảng 12,1%, cao hơn mục tiêu đề xuất 10% trên bài thử nhỏ này. Đây là phép đo riêng phần thu sự kiện trên chương trình rất ngắn. Không gồm giao diện đầy đủ, kiểm kê cấu hình, ghi SQLite hoặc xuất báo cáo. Bộ nhớ lấy mẫu trong thời gian chạy có thể bỏ qua đỉnh. Số byte vào ra có thể gồm đường ống liên lạc. Không suy rộng sang bộ cài thực tế và chưa kết luận đạt ngưỡng tăng dưới 10% hay bộ nhớ toàn ứng dụng dưới 100 MiB.

## Điểm còn thiếu trước khi dùng trên máy thật

- Thử Windows 11 có giao diện, tài khoản thường, quản trị viên khác tài khoản, hộp thoại cho phép hoặc từ chối, xác minh chữ ký của tệp đã ký và thao tác mở mặc định.
- Bổ sung bằng chứng cho hoạt động qua dịch vụ, trình quản lý đang chạy, cài đặt AppX, trình điều khiển, liên kết tệp và giao dịch cập nhật. Đồ thị chuyển giao hiện được trình bày qua bảng quan hệ và mã tiến trình.
- Đánh giá tải lớn, mất sự kiện, lưu trữ khi ổ biến mất, di chuyển lược đồ, thay đổi cùng kích thước và kiểm chứng dữ liệu sau khi khởi động lại. Không bảo đảm dọn được phiên còn sót sau khi cả hai tiến trình bị buộc dừng.
- Đo lại đầy đủ với cửa sổ ứng dụng, nhiều loại bộ cài và tối thiểu hai ổ. Chưa kiểm chứng phần mềm chống gian lận hay cấu hình máy đích cụ thể.
- Lịch sử là dữ liệu riêng tư. Không gửi nguyên tệp .itdb. Báo cáo đã che vẫn cần kiểm tra trước khi chia sẻ.

## Nhật ký tám lượt

| Lượt | Mã nguồn và kết quả |
|---|---|
| [1](https://github.com/goupgo/installer-tracer/actions/runs/51624374565) | 31168b3 · Trình biên dịch không thấy hàm kiểm tra định danh của bộ thử. Chuyển khai báo dùng chung vào tệp nền. |
| [2](https://github.com/goupgo/installer-tracer/actions/runs/51624608346) | ef4cb73 · Ghi tệp đúng số lượng. Chưa ghép tên khóa, có tiến trình cửa sổ phụ. Ghép thao tác mở và đóng khóa, chuyển bộ mẫu sang chương trình không cần cửa sổ dòng lệnh. |
| [3](https://github.com/goupgo/installer-tracer/actions/runs/51625069815) | 85753e3 · Sai kiểu tham số của WinVerifyTrust. Sửa kiểu tham chiếu cửa sổ. |
| [4](https://github.com/goupgo/installer-tracer/actions/runs/51626104881) | fc415ce · Đã ghép được 25 giá trị, 20 lần thử tiến trình nhanh đều đạt. Không thấy lần ghi bị từ chối. |
| [5](https://github.com/goupgo/installer-tracer/actions/runs/51626898788) | 25269f7 · Đường ghi thực, giao diện ẩn và MSI hoạt động. Nguồn sổ đăng ký cổ điển bổ sung vẫn không phát hiện lần ghi bị từ chối. Giữ ca lỗi. |
| [6](https://github.com/goupgo/installer-tracer/actions/runs/51627692568) | 077e8cb · Kiểm tra x86, x64, mạng nội bộ, chuỗi cài và tệp còn lại. T02 vẫn lỗi trên hai kiến trúc. |
| [7](https://github.com/goupgo/installer-tracer/actions/runs/51698449086) | e61ea2d · Tệp dùng chung còn nguyên nhưng chưa được nhận diện. Sửa chỉ số đầu tiên khi liệt kê ứng dụng dùng thành phần. Tách bước chuẩn bị khỏi khoảng đo mở bộ cài. |
| [8](https://github.com/goupgo/installer-tracer/actions/runs/51699130764) | cd644ae · Đã sửa nhận diện thành phần dùng chung. Đã tách khoảng chuẩn bị, thêm cảnh báo mất dữ liệu trong phiên, phát hiện lịch sử dang dở và kiểm tra báo cáo nhiều ổ. T02 vẫn lỗi. |

Đã dùng 8/8 lượt. Không có lượt tự chạy lại, hợp nhất hoặc phát hành. Giữ ca T02 để tái hiện bằng bộ thử 32 bit, 64 bit và bản so sánh nguồn sự kiện. Muốn điều tra tiếp cần xác định nguồn bằng chứng Windows có thể quan sát yêu cầu bị chặn sớm mà không thay đổi bảo vệ hệ thống. Không suy ra kết quả bị từ chối chỉ từ việc giá trị không tồn tại.
