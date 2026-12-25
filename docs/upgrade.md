# InstallTracker 0.2 · Kiểm chứng nâng cấp

Bản thử nghiệm dùng gói ZIP. Cửa sổ nâng cấp chạy khi mở bản mới nếu nhận ra bản cũ qua lệnh chuột phải. Có thể mở thủ công bằng nút **Nâng cấp 0.2…**. Ứng dụng không theo dõi thư mục tải xuống, không tải mã trên mạng và không tự chạy ngầm.

## Phạm vi dọn dẹp

- Chỉ nhận các gói 0.1 và 0.1.1 đã biết. Đối chiếu mã SHA-256 từng tệp với danh sách có sẵn trong chương trình. Chỉ xem năm tên tệp trong gói. Thư mục cũ phải khác thư mục đang chạy.
- Chỉ đề xuất bỏ thư mục cấp ngoài mang tên InstallTracker, InstallTracker-<phiên bản> hoặc InstallTracker-<phiên bản>-Windows-x64 nếu trống. Giữ thư mục có tệp khác, kể cả tệp ẩn. Không duyệt đệ quy.
- Xem tối đa 512 mục đầu trong thư mục lịch sử đang chọn, với tổng dung lượng xem xét tối đa 256 MiB và tối đa 128 MiB mỗi phiên. Đọc thông tin nhận diện của cơ sở dữ liệu và dòng mở phiên. Bỏ qua phiên đang ghi, phiên chưa nhận diện, tệp có nhật ký phụ, tệp nhiều liên kết và đường dẫn đi qua điểm nối. Lịch sử ở nơi khác cần được chọn riêng qua **Thư mục lưu…**.
- Nếu menu trỏ đến tệp cũ, cần chuyển menu trước hoặc cùng lúc với xóa tệp chạy. Không xóa ứng dụng được theo dõi, báo cáo xuất, gói ZIP tải về hay dữ liệu hệ thống.
- Trước khi xóa, mở lại đối tượng và so định danh, độ dài và mã SHA-256 của tệp. Khi có sao lưu, kiểm tra lại nội dung bản sao. Mục lỗi được giữ lại. Các thay đổi thành công trước đó không tự hoàn tác. Sao lưu không bao gồm quyền truy cập và thuộc tính bổ sung của hệ thống tệp. Khôi phục thủ công theo hướng dẫn.

## Kết quả thử

- [Mã đã biên dịch](https://github.com/goupgo/installer-tracer/tree/af7c3b430cda5c29e0e68046aa5787507173f08a) · [Nhật ký Windows Server 2025](https://github.com/goupgo/installer-tracer/actions/runs/51706145871). Một lượt riêng cho chức năng nâng cấp.
- SHA-256 của InstallTracker.exe 0.2 chưa ký số là `AD713A4C557B35EFD5C2C833E0226A38AE61F852F9145E22D8376D93FAB83CF5`.
- Trên Windows, cửa sổ mặc định không chọn xóa, bật sao lưu và giữ nguyên dữ liệu khi hủy. Với dữ liệu giả, đã mở lại bản sao của phiên đã chọn. Giữ được phiên mới, phiên dang dở, tệp đổi nội dung, tệp liên kết cứng và thư mục chưa trống. Xóa được thư mục thử trống.
- Đã thử chuyển đường dẫn giữa hai tiến trình với tên tệp tiếng Việt và kiểm tra lựa chọn khi đang ghi. Đã đối chiếu độc lập 10 mã tệp trong hai gói cũ. Các phép mô phỏng giới hạn lượt thử và điều kiện kích hoạt quy trình đã qua.
- Chưa kiểm thử trọn quy trình chuyển menu từ gói cũ thật và xác nhận xóa bằng chuột trên Windows 11. Chưa chạy lại toàn bộ T01–T23 hoặc cài Discord trong lượt này. Lỗi thiếu sự kiện ghi sổ đăng ký bị từ chối và giới hạn hàng đợi của bộ ghi vẫn còn.

## Ý tưởng tham khảo

[CrystalIDEA](https://crystalidea.com/uninstall-tool/install-tracker-installation-monitor) mô tả theo dõi trong khi cài và sử dụng dữ liệu đã ghi khi gỡ. Bản 0.2 tách phần lịch sử khỏi tệp chương trình, trình bày từng mục trước khi thay đổi. Việc một tệp từng xuất hiện trong phiên ghi không cấp quyền dọn tệp đó.
