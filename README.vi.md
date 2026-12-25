# InstallTracker 0.3 · Theo dõi một lần cài đặt trên Windows

[English](README.md) · [Kết quả kiểm thử và mã đối chiếu](docs/validation-03.md) · [Đọc bộ đếm](docs/capture.md) · [Giấy phép](LICENSE)

## Cài và mở

Bản thử nghiệm x64 chưa ký số. Nên dùng máy ảo Windows có thể khôi phục. Bộ cài được theo dõi sẽ thực sự chạy và có thể thay đổi hệ thống. InstallTracker ghi lại bằng chứng trong phạm vi nhất định, không cách ly ứng dụng.

1. Đóng InstallTracker cũ. Nếu dùng gói ZIP, nhấp phải và chọn **Giải nén tất cả** vào một thư mục mới. Đừng mở trực tiếp từ WinRAR. Đối chiếu SHA-256 (mã nhận diện nội dung) với nhật ký biên dịch và tệp SHA256SUMS. Dừng nếu có sai khác hoặc cảnh báo chưa xác minh. Giữ nguyên các biện pháp bảo vệ của Windows.
2. Chọn **một** cách dùng. Mở `InstallTrackerSetup.exe` để cài cho mọi tài khoản vào `%ProgramFiles%\InstallTracker`. Bộ cài yêu cầu quyền quản trị và thêm lối tắt vào menu Bắt đầu. Muốn tự chọn ổ cho chương trình, dùng bản giải nén, đặt cả thư mục ở vị trí cố định rồi chạy `InstallTracker.exe` bằng quyền thông thường.
3. Mở InstallTracker từ menu Bắt đầu nếu đã cài. Nếu lỡ mở giao diện bằng quyền quản trị, ứng dụng thử mở lại một lần qua Trình khám phá tệp của tài khoản hiện tại và dừng nếu vẫn có quyền cao. Khi bắt đầu theo dõi, Windows có thể hỏi lại để cấp quyền cho bộ ghi. Bộ cài được chọn sẽ tự xin quyền nếu cần. Đóng hoặc từ chối hộp thoại sẽ không tự chạy lại.
4. Trong **Công cụ**, chọn **Đổi thư mục…** để lưu lịch sử trên ổ khác. Chọn một thư mục cha riêng tư. Ứng dụng dùng thư mục con InstallTracker và nhớ lựa chọn cho từng tài khoản. Tùy chọn này không tự chuyển các phiên đã lưu. **Mặc định** trở về `%LOCALAPPDATA%\InstallTracker`.

~~~powershell
Get-FileHash .\InstallTrackerSetup.exe, .\InstallTracker.exe -Algorithm SHA256
~~~

## Tìm phiên cũ và giữ thành phần

**Lịch sử** hiển thị tối đa 64 phiên gần đây trong thư mục đã chọn. Nhấp đúp một phiên hoặc chọn **Mở phiên**. **Mở lịch sử…** cho phép tìm tệp `.itdb` khác. Chỉ mở tệp của bạn từ nguồn tin cậy. Mỗi lần đọc danh sách có giới hạn thời gian, nên một số phiên có thể cần mở thủ công.

Nếu trước đây mở tệp chạy từ WinRAR, thư mục giải nén tạm có thể đã biến mất và lệnh chuột phải cũ có thể trỏ sai chỗ. Nếu thấy **Sửa menu** trong **Công cụ**, bấm nút đó từ bản đã cài hoặc bản giải nén ở thư mục cố định. Hãy kiểm tra thư mục mặc định trước khi tìm lịch sử ở nơi khác. Nếu đã đổi nơi lưu ở bản cũ, chọn lại thư mục đó. Tệp lịch sử tách riêng với tệp chạy. Báo cáo đã xuất dạng HTML, JSON và CSV vẫn đọc được độc lập. Ứng dụng chưa nhập ngược các báo cáo này thành phiên.

- Ở lần mở bình thường, nếu lệnh chuột phải còn trỏ đến bản cũ được nhận diện, ứng dụng đề nghị xem các lựa chọn nâng cấp. Có thể chủ động vào **Công cụ → Quản lý bản cũ…**. Việc tải tệp mới về không tự khởi chạy chương trình, không tự xóa gì.
- Chọn **Có** để chỉ định thư mục chứa chương trình 0.1, 0.1.1 hoặc 0.2 cũ. Chọn **Không** để chỉ xem lịch sử cũ trong thư mục lưu hiện tại. Đánh dấu mục muốn xóa hoặc **Chuyển menu**. Để trống mọi mục muốn giữ. Có thể chọn **Giữ nguyên** bất cứ khi nào chưa xác nhận áp dụng.
- Giữ bật sao lưu, bấm **Xem trước…** rồi kiểm tra từng đường dẫn. Chỉ tệp gói cũ khớp mã nhận diện và phiên cũ đủ điều kiện mới được đề xuất. Thư mục có tệp khác được giữ. Mỗi lần chọn tối đa 12 mục để dọn. Công cụ bỏ qua phiên đang ghi, tệp lạ và báo cáo đã xuất. Không có lựa chọn gỡ phần mềm khác ở đây.
- Nếu đã sao lưu, bản sao nằm ở `%LOCALAPPDATA%\InstallTracker\Backup-…`. Mở lại tệp phiên từ bản sao hoặc chép tệp về thư mục lưu khi chương trình đã đóng, giữ nguyên tên gốc và tránh ghi đè. Xóa không qua Thùng rác. Công cụ kiểm tra lần lượt từng mục, một mục lỗi không hoàn tác các mục trước.

## Theo dõi và đọc báo cáo

1. Không cần gỡ Discord để thử giao diện. Chọn **Công cụ → Thêm menu** nếu muốn đăng ký cho tài khoản hiện tại. Nhấp phải bộ cài, chọn **Hiển thị thêm tùy chọn → Cài đặt và theo dõi**. Có thể bỏ qua menu, chọn **Theo dõi → Chọn bộ cài…** hoặc thả một tệp EXE hay MSI vào cửa sổ.
2. Kiểm tra tên tệp, đường dẫn, nhà phát hành, dung lượng, chữ ký và mã nhận diện. **Hủy** bỏ lựa chọn trước khi chạy. Dùng **Chọn tệp để so sánh…** nếu cần đo thay đổi dung lượng của một tệp cụ thể đã tồn tại.
3. Trong máy thử, chọn **Theo dõi và cài đặt** để thực sự chạy. **Chạy bình thường** mở tệp mà không ghi phiên. Bộ ghi phải sẵn sàng trước khi ứng dụng gọi bộ cài.
4. Nếu Discord tự mở, đợi đến màn hình đăng nhập ổn định. Không cần đăng nhập. Chọn **Dừng và lưu** khi đã quan sát đủ. Cửa sổ nhắc sau 15 giây yên tĩnh khi bộ cài gốc đã thoát. Hoạt động của tiến trình con có thể kéo dài. Dừng ghi vẫn để ứng dụng chạy.
5. Vào **Báo cáo**, lọc **Phiên** và chọn **Chất lượng**, **Hàng đợi**, **Đối chiếu sự kiện** và **Đường dẫn**. Trong **Cấu hình**, đọc dòng **Tác vụ theo lịch**. Lọc **Tệp** và nhập `Discord` để xem đường dẫn, thao tác, kết quả và tình trạng cuối phiên. Chọn từng dòng để xem căn cứ. Số byte đã ghi có thể bao gồm cùng một vùng bị ghi nhiều lần. Ưu tiên mức tăng dung lượng đã đối chiếu khi cần đánh giá ổ đĩa.
6. Đóng rồi mở lại InstallTracker và mở phiên vừa lưu. Bấm **Quét lại** khi muốn so sánh những đối tượng đã biết, chẳng hạn sau khi tự gỡ một ứng dụng. Kết quả có thay đổi được ghi vào một phiên riêng. **Ghi một phần** nghĩa là thiếu dữ liệu hoặc không đủ điều kiện xác minh. Không dựa vào một dòng để quyết định xóa tệp hệ thống.

Giữ Ctrl rồi bấm 1 đến 4 để chuyển trang. Ctrl+O chọn tệp, Ctrl+F đưa con trỏ vào ô lọc của báo cáo. Khi ghi, các thao tác đổi phiên bị khóa. Mặc định mỗi phiên tối đa 60 phút hoặc 512 MiB và còn chịu các giới hạn bộ nhớ. Ghi thêm 60 giây chỉ hoãn lời nhắc. Có thể gia hạn lên 120 phút một lần.

## Chuyển Discord sang ổ khác

Chức năng thử nghiệm riêng cho hai thư mục của Discord bản Windows thông thường. Chưa xác nhận bộ cài Discord đang thử có tùy chọn chọn ổ đích. Khi dùng điểm nối, Windows giữ tên đường dẫn cũ và chuyển truy cập sang thư mục trên ổ khác. Tệp tạm, dữ liệu hệ thống và một số đường dẫn ngoài hai thư mục vẫn có thể ở ổ C.

1. Chỉ thử trên bản sao hoặc máy ảo. Sao lưu trước. Thoát Discord từ khay hệ thống và chờ trình cập nhật đóng. Không cần gỡ Discord. Không dùng ổ ngoài, thư mục dùng chung hoặc đồng bộ đám mây.
2. Mở **Công cụ → Chuyển Discord…**, chọn phần chương trình hoặc dữ liệu tài khoản. Để chuyển cả hai, lặp lại cho phần thứ hai sau khi kiểm tra phần đầu. Ứng dụng có thể từ chối khi thấy tiến trình Update.exe của phần mềm khác. Hãy chờ tiến trình đó kết thúc tự nhiên.
3. Chọn một thư mục cha đã có trên ổ nội bộ NTFS, chẳng hạn `F:\UngDung`. Đích mới sẽ là `Discord-Application` hoặc `Discord-UserData` trong đó. Chương trình từ chối ghi đè, liên kết lồng nhau, tệp nhiều liên kết, tệp mã hóa theo hệ thống tệp, tệp ngoại tuyến và thư mục vượt ngưỡng 100.000 mục hoặc 16 GiB. Đọc kỹ ba đường dẫn trước khi xác nhận.
4. Chờ sao chép và đối chiếu mã nội dung. Mở Discord, kiểm tra chức năng và lần cập nhật tiếp theo. Kiểm tra này chưa đảm bảo mọi siêu dữ liệu và quyền truy cập đều giống hệt. Bản gốc đổi tên thành `Discord-Backup-…` cạnh vị trí cũ và vẫn chiếm dung lượng. Tránh xóa khi chưa chắc chắn. Hủy hoặc lỗi có thể để lại bản sao chưa hoàn tất tại đích.
5. Để chuyển về, đóng Discord và chọn lại đúng phần đã chuyển. Khi điểm nối còn hợp lệ, công cụ chép dữ liệu mới nhất về ổ gốc và giữ bản ở ổ đích. Đảm bảo có đủ chỗ. Nếu đường dẫn hỏng, không cài đè hoặc xóa thư mục. Kết nối lại ổ đúng ký tự và kiểm tra các bản sao trước. Không đổi ký tự ổ giữa các bước.

## Xuất và gỡ

**Xuất báo cáo…** cho chọn bản chia sẻ đã che thông tin hoặc bản cục bộ chứa đường dẫn thật. Kiểm tra bản xem trước và nội dung xuất trước khi gửi. Bản chia sẻ giữ các số đếm chẩn đoán hợp lệ. Báo cáo gồm một trang HTML, dữ liệu JSON và bảng CSV theo từng nhóm. Ứng dụng không gửi báo cáo đi.

**Xóa phiên** chỉ xóa phiên hợp lệ trong thư mục lưu hiện tại sau khi xác nhận. Báo cáo xuất và bản sao lưu được giữ. Chọn **Công cụ → Gỡ menu** cho tài khoản đã đăng ký trước khi di chuyển hoặc gỡ InstallTracker. Muốn gỡ bản đã cài, vào **Cài đặt Windows → Ứng dụng → Ứng dụng đã cài đặt**. Với bản giải nén, đóng chương trình rồi bỏ thư mục riêng khi không còn cần. Gỡ InstallTracker không tự hoàn tác việc chuyển Discord và không xóa lịch sử cá nhân.
