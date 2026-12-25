# Kết quả kiểm tra InstallTracker 0.3

**Bản dùng để đánh giá. Bộ kiểm thử tổng thể chưa đạt.** Ca T02 chưa quan sát được thao tác bị Windows từ chối. Dòng cảnh báo vẫn hiện trong báo cáo. Chỉ dùng máy ảo biệt lập để thử, đặc biệt trước khi thay đổi vị trí dữ liệu.

- [Mã biên dịch](https://github.com/goupgo/installer-tracer/tree/e90753c01f390d1c7b748747dc41f787763c953f) · [Nhật ký kiểm thử](https://github.com/goupgo/installer-tracer/actions/runs/51758656524) · [Mã nguồn bộ thử](https://github.com/goupgo/installer-tracer/tree/e90753c01f390d1c7b748747dc41f787763c953f/tests)
- Windows Server 2025 x64, 10.0.26100.0, ảnh máy 20261213.340.1, Visual Studio 2026 Developer PowerShell v18.13.0, PowerShell 7.6.11. Các ca chạy liên tiếp trên một máy tạm trong mỗi lượt. Máy không được khôi phục giữa từng ca. [GitHub cấu hình máy Windows có quyền quản trị và tắt hộp thoại nâng quyền](https://docs.github.com/en/actions/reference/runners/github-hosted-runners). Chưa thử thật trên màn hình Windows 11 có tài khoản người dùng thông thường.
- Bộ cài và tệp ứng dụng chưa ký số. Đã kiểm tra cấu trúc tệp Windows x64, biểu tượng, phiên bản và quyền thực thi trong từng tệp. Mã SHA-256 kiểm tra tính nhất quán với tệp đã biên dịch. Mã này không xác nhận danh tính người phát hành.

| Tệp | SHA-256 |
|---|---|
| InstallTrackerSetup.exe | `680A125414AA1A5F7C7624759C4EE515F77758EDC32F5CB5FA70F93367AB27B0` |
| InstallTracker.exe | `B9E72946E56EFBE0F8FAE57C820B924528B9031A0086C1E62945C6B09883FF8A` |

## Thử bộ cài, dữ liệu cũ và lịch tác vụ

- Đã cài tự động bằng tệp EXE chứa gói MSI, đối chiếu mã tệp được cài với bản giải nén và kiểm tra lối tắt dùng chung. Đã gỡ và kiểm tra cả hai biến mất. Chưa thử nhấn từng nút của hộp thoại cài đặt, nâng cấp tại chỗ từ MSI mới hơn hay đăng nhập bằng quản trị viên khác.
- Giao diện nâng cấp mặc định giữ mọi thứ và bật sao lưu. Đã thử hủy, khôi phục một phiên, giữ tệp đã thay đổi, phiên đang ghi, phiên mới, tệp liên kết cứng và thư mục không trống. Kiểm tra độc lập 15 mã tệp của cả ba gói 0.1, 0.1.1 và 0.2. Đã thử nhận diện liên kết menu trỏ đến tệp chạy không còn tồn tại.
- Thử dịch vụ lập lịch đọc 210 tác vụ trong 117 thư mục, gặp 0 lỗi, 0 lỗi liên quan quyền, trong 74 mili giây. Bài mô phỏng phân biệt quyền bị từ chối và hết thời gian. Không khẳng định mọi tác vụ trên máy khác đều đọc được.
- **Chuyển Discord** dùng thư mục và dữ liệu thử trên hai ổ nội bộ. Đã kiểm tra chuyển đi, thay đổi tệp qua điểm nối, khôi phục nội dung mới nhất, giữ bản gốc, từ chối đích trùng và tệp liên kết cứng, hủy khi đang sao chép. Chưa chuyển hồ sơ đăng nhập Discord thật. Chưa xác minh cập nhật tự động, mất điện giữa hai lần đổi tên, mất kết nối ổ hay trạng thái quyền trên máy dùng chung.
- Ảnh giao diện lấy từ mã cửa sổ thật chạy với dữ liệu giả. Kiểm tra vị trí các thành phần ở tỉ lệ 100%, 125% và 150% bằng kích thước logic. Chưa thử đổi liên tục giữa hai màn hình vật lý.

## Cài Discord riêng trên máy thử

Tải lại Discord 1.0.9275 x64 từ máy chủ Discord. Đối chiếu mã SHA-256 với [danh mục WinGet](https://github.com/microsoft/winget-pkgs/blob/master/manifests/d/Discord/Discord/1.0.9275/Discord.Discord.installer.yaml) và kiểm tra chữ ký Discord Inc. Dùng chế độ cài tự động, không đăng nhập tài khoản. Chỉ công bố số đếm tổng hợp. Mã nhận diện bộ cài là `03E2179416784ED9B181BEC6DBC15EF8E451F2DFA69B2C81EBBB97DAE7B892DE`.

| Chỉ số | Lượt thử của mã bàn giao |
|---|---|
| Kết quả cài | Mã thoát 0. Tìm thấy Update.exe và Discord.exe trên đĩa và trong các thao tác đã ghi |
| Tiến trình | 1 DiscordSetup.exe, 2 Update.exe, 5 Discord.exe và 12 tiến trình khác |
| Lượt vào bộ gộp | 117.069 lượt, còn 686 dòng. Có 241 đường dẫn trong các thao tác tạo, ghi hoặc đổi tên thành công |
| Thiếu sự kiện | Windows mất 0 sự kiện và 0 bộ đệm. Nội bộ bỏ 0 lượt, lỗi đọc 0, cắt nhánh 0 |
| Chưa ghép | 88 lượt, gồm 83 thiếu tên tệp, 5 thiếu tên khóa và 0 thiếu kết quả |
| Đỉnh hàng đợi | 18.266 sự kiện đầu vào, 51.586 chờ sắp xếp, 3 lô chờ gửi |

Cả 83 lượt thiếu đường dẫn đều là thao tác ghi. Bộ ghi tìm được tên cho 17 lượt khác theo mã tệp trong cùng tiến trình. Các mục ghép bổ sung bị loại khỏi tổng dung lượng đã xác nhận. Lượt trước còn 191 mục chưa ghép. Hai lần cài diễn ra trên hai máy ảo riêng nên không thể quy toàn bộ chênh lệch cho phép ghép mới.

Dữ liệu trên dùng chung bộ ghi và bộ gộp với ứng dụng. Phép thử xác nhận hai tệp chính cùng các tiêu chí mất dữ liệu, cho phép tồn tại những lượt chưa ghép. Phiên tương ứng vẫn sẽ được đánh dấu **Ghi một phần**. Lượt cài không thực hiện toàn bộ thao tác qua giao diện hay đăng nhập người dùng. Không thể suy ra phiên khác sẽ không tràn hàng đợi.

## Kiểm tra T01–T23

Bảng phân biệt kết quả đo trực tiếp với phần còn thiếu trong từng kịch bản. Ba bước kiểm tra có cùng yêu cầu của T02 đều báo lỗi. Không bỏ điều kiện kiểm tra thao tác bị từ chối.

| Mã | Kết quả | Bằng chứng và giới hạn |
|---|---|---|
| T01 | Đạt | Tạo và ghi 100 tệp, xóa 10, đổi tên 5. Còn 90 tệp trên đĩa. |
| T02 | Lỗi | Ghi nhận 25 giá trị, đối chiếu 20 giá trị mới và 5 giá trị thay đổi. Không thấy yêu cầu ghi bị từ chối qua khóa chỉ đọc ở x86, x64 và bộ thử có nguồn cổ điển bổ sung. |
| T03 | Đạt | Phát hiện đủ bốn giai đoạn của chuỗi EXE, MSI và mở ứng dụng sau khoảng nghỉ 16,5 giây. |
| T04 | Đạt | Gói MSI thử đăng ký thành phần, tệp và lối tắt. Gỡ xong vẫn còn tệp tùy chọn của người dùng. |
| T05 | Một phần | Truyền 14 byte qua mạng nội bộ, thấy tệp tạm. Chưa thử đủ tải nhiều tầng, IPv6 hoặc máy chủ ngoài trong ca này. |
| T06 | Một phần | Không gán nhầm tệp của tiến trình độc lập. Chưa giải quyết mọi trường hợp bàn giao cho dịch vụ có sẵn. |
| T07 | Đạt | Nhận diện thành phần MSI dùng chung. Gỡ gói thứ nhất vẫn còn tệp và đăng ký của gói thứ hai. |
| T08 | Một phần | Hai liên kết cứng chỉ tính một lần. Tệp từ 5 lên 8 MiB tăng đúng 3 MiB. Chưa thử đủ đường dẫn dài hoặc lưu trữ đám mây. |
| T09 | Một phần | Mô phỏng mã hủy và yêu cầu khởi động lại. Chưa thử khởi động lại thật. |
| T10 | Một phần | Chặn thay tệp đã chọn, từ chối khởi chạy khi bước kiểm tra cuối thất bại. Chưa thử hủy hộp thoại quyền trực tiếp. |
| T11 | Đạt trên máy thử | 20/20 lần thấy tệp đầu và tiến trình con thoát nhanh với cùng mức quyền. |
| T12 | Một phần | Đọc lại cơ sở dữ liệu dang dở, thử trùng tên phiên và tự chọn lại vị trí mặc định khi thư mục đã lưu biến mất. Chưa thử mất điện thật. |
| T13 | Một phần | 262.144 sự kiện mô phỏng. Windows ghi 32.768 lần vào 64 tệp, đúng 16.777.216 byte. Đối chiếu kích thước từng tệp và các bộ đếm. Chưa ép mất bộ đệm của hệ điều hành. |
| T14 | Một phần | Kiểm tra che đường dẫn, thông tin thử, nội dung trang, công thức bảng tính và chỉ giữ dãy 22 số chẩn đoán đúng dạng. Chưa kiểm toán độc lập mọi trường dữ liệu. |
| T15 | Một phần | Đăng ký và gỡ lệnh trong vùng sổ đăng ký thử, giữ lệnh mặc định. Chuyển tên tệp tiếng Việt giữa hai tiến trình và giữ nguyên phiên bận. Chưa bấm chuột trong Trình khám phá tệp Windows 11. |
| T16 | Một phần | Quét lại được tệp đã biến mất. Không phát hiện toàn bộ tệp mới xuất hiện khi không ghi. |
| T17 | Một phần | Vẫn thấy giai đoạn sau khoảng nghỉ 16,5 giây. Chưa xác minh tác vụ tải qua dịch vụ BITS của Windows. |
| T18 | Đạt | Dừng bộ ghi trước, chương trình thử tiếp tục tạo tệp và tự thoát. |
| T19 | Một phần | Từ chối theo dõi chính mình qua liên kết cứng, mở lại được phiên và không gán tệp lịch sử vào kết quả cài. Chưa thử bấm liên tục trong Trình khám phá tệp. |
| T20 | Đạt trong phạm vi thử | Giới hạn độ sâu, tái sử dụng mã tiến trình, chu trình đổi tên và điểm nối. Không tạo chuỗi tiến trình vô hạn. |
| T21 | Một phần | Mô phỏng hạn thời gian, dung lượng và thử dừng hai lần. Chưa ép hết đĩa thật hay làm treo mọi nguồn. |
| T22 | Một phần | Kiểm tra quyền chỉ đọc, giới hạn thời gian, điều kiện kích hoạt. Không tạo thẻ hoặc công bố phiên bản. |
| T23 | Đạt trong mô phỏng | Kiểm tra hạn thử, lỗi quay vòng và điều kiện dừng. Không tạo thêm lượt từ xa để thử bộ đếm. |

## Đo thời gian

Năm cặp chạy luân phiên trên bộ cài nhỏ. Trung vị thời gian tiến trình khi không ghi là 405,95 mili giây, khi ghi là 214,68 mili giây. Trung vị chuẩn bị 250,77 mili giây và dừng 69,34 mili giây đo riêng. Mẫu bộ nhớ riêng lớn nhất của tiến trình đo và bộ ghi cộng lại là 9,63 MiB. Thời gian dừng dài nhất là 1.273,09 mili giây. Năm cặp trên máy ảo dùng chung hạ tầng chưa đủ để kết luận về tốc độ hoặc mức sử dụng bộ nhớ của máy khác. Phép đo này không bao gồm giao diện, toàn bộ vòng đời SQLite hay lượt đọc lịch tác vụ.

## Nhật ký thay đổi và giới hạn

- Lượt [1](https://github.com/goupgo/installer-tracer/actions/runs/51701717231) và [2](https://github.com/goupgo/installer-tracer/actions/runs/51702027692) kiểm tra 0.1.1. Lượt đầu chạm giới hạn dòng, lượt sau dùng chung bộ gộp với ứng dụng. [Lượt 3](https://github.com/goupgo/installer-tracer/actions/runs/51706145871) kiểm tra nâng cấp 0.2.
- [Lượt 4](https://github.com/goupgo/installer-tracer/actions/runs/51757388578) · 1efe588. Biên dịch dừng vì tên hàm kiểm tra điểm nối trùng tên nhãn bằng chứng.
- [Lượt 5](https://github.com/goupgo/installer-tracer/actions/runs/51757606836) · 9b400c3. Đổi tên hàm và bổ sung kiểm tra báo cáo đã che. Bộ cài, bài thử tải và Discord đạt tiêu chí riêng. Discord còn 187 lượt thiếu tên tệp và 4 lượt thiếu tên khóa. Ảnh kiểm thử có độ lệch do khung cửa sổ. T02 vẫn lỗi.
- [Lượt 6](https://github.com/goupgo/installer-tracer/actions/runs/51758656524) · e90753c. Thử ghép bổ sung theo mã tệp trong cùng vòng đời tiến trình, phân loại thao tác thiếu đường dẫn, nhận diện lệnh trỏ tới bản giải nén tạm đã mất và dựng cửa sổ kiểm tra không viền. Các kiểm tra mới đạt tiêu chí riêng. T02 vẫn lỗi. Đã dùng 6 trong 8 lượt, không tự chạy lại cùng mã, không hợp nhất hoặc công bố.

Để tái hiện T02 trên máy ảo dùng một lần đã biên dịch, chạy lần lượt `bin\windows.exe`, `bin\windows.exe x86` và `bin\compare.exe`. Đối chiếu số giá trị ghi thành công và số lần từ chối. Khi bộ cài thử biết thao tác đã bị chặn nhưng nguồn sự kiện không cung cấp bằng chứng tương ứng, thay đổi mức quyền hoặc tăng hàng đợi không đủ để xác nhận lần từ chối đó. Cần một nguồn bằng chứng độc lập trước khi có thể kết luận. Không suy diễn kết quả từ việc không thấy giá trị.

Các bài độc lập chạy thêm với GCC 14.2, C++20, bộ phát hiện lỗi truy cập bộ nhớ và hành vi không xác định. Phần kiểm tra rò rỉ bộ nhớ đã tắt trong lượt này nên chưa có kết luận về rò rỉ.

## Căn cứ thiết kế

- [Mẫu điều hướng Windows](https://learn.microsoft.com/en-us/windows/apps/develop/ui/controls/navigationview) gợi ý cách tổ chức các trang. Thanh ngang giữ chiều rộng bảng đường dẫn. [CrystalIdea](https://crystalidea.com/uninstall-tool/install-tracker-installation-monitor) là tham khảo cho việc theo dõi và dừng khi bộ cài mở ứng dụng.
- [Microsoft về đọc lịch tác vụ](https://learn.microsoft.com/en-us/windows/win32/api/taskschd/nf-taskschd-itaskfolder-gettasks) và [mở ứng dụng từ quyền của Trình khám phá tệp](https://learn.microsoft.com/en-us/windows/win32/shell/samples-execinexplorer).
- [Bảng mô tả sự kiện tệp](https://github.com/repnz/etw-providers-docs/blob/master/Manifests-Win10-17134/Microsoft-Windows-Kernel-File.xml) và [thảo luận trong dự án PerfView](https://github.com/microsoft/perfview/issues/804) giúp xác định cách kiểm tra mã tệp. Không áp dụng một bố cục dữ liệu cho mọi phiên bản.
- [Hỗ trợ cài đặt Discord](https://support.discord.com/hc/en-us/articles/209099387--Windows-Installer-Errors), [thảo luận cộng đồng về thư mục cài đặt](https://support.discord.com/hc/en-us/community/posts/360047549111-Change-Discord-installation-folder) và [điểm nối NTFS](https://learn.microsoft.com/en-us/windows/win32/fileio/hard-links-and-junctions). Chuyển thư mục bằng điểm nối là chức năng thử nghiệm của InstallTracker, chưa có bảo đảm tương thích của Discord.
