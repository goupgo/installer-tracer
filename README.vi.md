# InstallTracker

[English](README.md) · [InstallTracker 0.1.1 và Discord](docs/discord.md) · [Kết quả T01–T23 của bản 0.1](docs/validation.md) · [Thiết kế và giới hạn](docs/design.md) · [Giấy phép](LICENSE)

**Bản thử nghiệm cho máy ảo Windows x64.** Chương trình chưa ký số. Các bài thử tự động chạy trên Windows Server. Chưa xác minh đầy đủ thao tác chuột phải và hộp thoại nâng quyền trên Windows 11. Ca kiểm tra lần ghi sổ đăng ký bị từ chối vẫn lỗi.

## Theo dõi một lần cài

**Nếu đang dùng bản 0.1**, hãy lưu phiên đang ghi, đóng cửa sổ cũ và giải nén bản 0.1.1 vào thư mục riêng. Mở bản mới và bấm **Thêm menu** một lần để lệnh chuột phải trỏ đến đúng tệp mới. Thao tác này giữ nguyên lịch sử cài đặt.

**Cách thử mà chưa cài phần mềm** — Để cửa sổ 0.1.1 mở, bấm chuột phải vào bộ cài và chọn **Cài đặt và theo dõi**. Đợi thông tin tệp hiện ra và hai nút chạy sáng lên. Bấm **Hủy** để dừng ở đây. Khi chương trình đang bận hoặc đang ghi, lệnh chỉ đưa cửa sổ lên trước và giữ nguyên phiên hiện tại.

### Bắt đầu phiên

1. Giải nén vào thư mục riêng, giữ cả tệp giấy phép và tệp đối chiếu SHA-256. SHA-256 là mã nhận diện nội dung tệp. Dùng lệnh bên dưới để kiểm tra tệp chạy trong thư mục vừa giải nén.
2. Mở InstallTracker.exe bằng quyền người dùng thông thường. Giữ nguyên các biện pháp bảo vệ của Windows. Không bỏ qua cảnh báo an toàn để chạy tệp chưa xác minh.
3. Chọn **Thêm menu** nếu muốn dùng chuột phải. Trong Trình khám phá tệp, nhấp chuột phải vào một EXE hoặc MSI, chọn **Hiển thị thêm tùy chọn** rồi **Cài đặt và theo dõi**. Cũng có thể dùng **Chọn tệp…** ngay trong ứng dụng.
4. Kiểm tra đường dẫn, loại, dung lượng, nhà phát hành, chữ ký và mã nhận diện. Việc kiểm tra chữ ký dùng dữ liệu ngoại tuyến. Chữ ký hợp lệ không bảo đảm bộ cài an toàn.
5. Có thể dùng **Thư mục lưu…** để chọn thư mục cha trên ổ khác. Công cụ dùng thư mục con InstallTracker. Tùy chọn này áp dụng trong lần mở hiện tại. Nếu muốn biết mức tăng của một tệp cụ thể đã có, dùng **Tệp có sẵn cần so sánh…** trước khi cài.
6. Chọn **Theo dõi và cài đặt**. Windows có thể hỏi cấp quyền quản trị cho bộ ghi, sau đó hỏi riêng cho bộ cài. Khi nguồn bắt buộc chưa sẵn sàng, công cụ sẽ không gọi bộ cài. **Chạy bình thường** mở tệp mà không ghi. **Hủy** bỏ lựa chọn.
7. Khi bộ cài gốc thoát, kiểm tra xem còn giai đoạn tải hoặc cài tiếp hay không. Sau 15 giây yên tĩnh công cụ chỉ gợi ý kết thúc. Có thể hoãn gợi ý 60 giây hoặc tiếp tục đến khi tự dừng trong hạn phiên.
8. Chọn **Dừng và lưu**. Thao tác này không yêu cầu bộ cài hoặc ứng dụng vừa mở phải thoát. Đóng cửa sổ khi đang thu sẽ hỏi muốn dừng hay thu nhỏ.

Công cụ quan sát cài đặt thật. Hãy thử với bộ cài tự tạo trên máy ảo có thể khôi phục. Không dùng công cụ làm nơi cách ly phần mềm lạ.

## Đọc báo cáo

- **Trực tiếp** cho biết đã ghép được tác nhân trong chuỗi cài với thao tác. **Có liên kết** chỉ có bằng chứng bổ sung, chẳng hạn mã thành phần MSI. **Chưa rõ** gồm cả thay đổi chỉ xuất hiện khi so sánh trước và sau.
- Một tệp được ghi bởi bộ cài vẫn có thể dùng chung. Dòng ghi 8 MiB không có nghĩa ổ đĩa tăng 8 MiB. Một tệp 5 MiB tăng lên 8 MiB chỉ góp 3 MiB khi biết trạng thái đầu. Tệp thiếu kích thước cũ được tách riêng.
- Mã thoát của chương trình khởi tạo không chứng minh sản phẩm đã được cài. Chọn dòng để xem căn cứ. Dùng bộ lọc theo nhóm và ô tìm để tra đường dẫn, ổ, mã tiến trình, kết quả hay mức tin cậy.
- Nếu bộ cài ghi vào ổ C dù bạn chọn ổ D, hãy lọc theo đường dẫn trên C rồi đối chiếu tác nhân và trạng thái cuối. Có thể có dữ liệu cấu hình trong hồ sơ tài khoản hay thành phần dùng chung. Không xóa chúng chỉ vì đã nhìn thấy trong báo cáo.
- Số sự kiện mất bằng 0 vẫn có thể thiếu thao tác Windows không phát ra. Đặc biệt, lần ghi qua khóa chỉ có quyền đọc đã bị Windows từ chối nhưng không xuất hiện trong bài thử. Xem mục **Phiên** trong báo cáo.
- **Lịch sử…** mở tệp .itdb của chương trình. Chỉ mở dữ liệu do bạn tạo và tin cậy. Lúc khởi động, chương trình tìm phiên dang dở trong thư mục mặc định một lần, tối đa 64 tệp và kiểm tra hạn 0,5 giây giữa các tệp. Thư mục mặc định là %LOCALAPPDATA%\InstallTracker. Nếu phiên bị gián đoạn, chỉ các đợt ghi đã hoàn tất có thể đọc lại. Không tự chạy lại bộ cài.
- Sau khi gỡ ứng dụng bằng Windows, mở phiên rồi bấm **Quét lại**. Kết quả đối chiếu có dữ liệu được lưu riêng, giữ nguyên phiên gốc. Công cụ không biết tác nhân hoặc thời điểm chính xác của thay đổi giữa hai lần mở.

## Xuất, xóa và gỡ

**Xuất báo cáo…** mặc định đề xuất bản chia sẻ. Chọn **Có** để xem trước một số dòng đã che và lưu. Bản cục bộ có thể chứa đường dẫn và thông tin hệ thống riêng tư. Kiểm tra toàn bộ báo cáo trước khi gửi. Mở report.html để đọc ngoại tuyến, report.json để xử lý bằng phần mềm, các bảng .csv để xem riêng từng nhóm. Công cụ không gửi báo cáo.

**Xóa phiên** cần xác nhận và chỉ áp dụng cho tệp lịch sử hợp lệ trong thư mục đang chọn. Chọn lại đúng thư mục cha nếu trước đó đổi nơi lưu. Các bản xuất ở thư mục khác được giữ nguyên. **Gỡ menu** chỉ gỡ lệnh của công cụ. Hãy gỡ menu trước khi chuyển hoặc xóa chương trình. Nếu đã chuyển chương trình, dùng **Thêm menu** để sửa lệnh cũ của InstallTracker. Sau khi đóng có thể xóa thư mục đã giải nén và giữ lịch sử nếu muốn.

## Kiểm tra mã nhận diện

Mở PowerShell trong thư mục đã giải nén và chạy lệnh sau.

~~~powershell
Get-FileHash .\InstallTracker.exe -Algorithm SHA256
~~~

Đối chiếu với tệp SHA256SUMS và giá trị trong nhật ký biên dịch đúng phiên bản. Nếu không khớp, không chạy tệp.
