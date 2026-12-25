# Đọc kết quả theo dõi trong bản 0.3

Trong lịch sử phiên, chọn nhóm **Phiên** và xem từng dòng **Chất lượng**, **Hàng đợi** và **Đối chiếu sự kiện**. Dòng **Đường dẫn** phân loại thao tác bị thiếu tên và cho biết số lần bộ ghi tìm được tên bổ sung theo mã tệp. Chọn nhóm **Cấu hình** để xem dòng **Tác vụ theo lịch**. Lịch sử của phiên bản cũ có thể chỉ có số tổng. Phần mềm không thể suy ngược nguyên nhân chính xác nếu phiên cũ không lưu chi tiết.

## Vì sao một phiên ngắn vẫn có thể mất dữ liệu?

Sau khi tải xong, bộ cài có thể giải nén, tạo nhiều tệp nhỏ và khởi động ứng dụng trong cùng một giây. Windows phát thông báo cho nhiều tiến trình trên máy. Bộ ghi phải xử lý cả thông báo liên quan đến việc định danh tiến trình và ghép kết quả. Lượng thông báo dồn vào vài giây quan trọng hơn thời lượng cả phiên. Chờ lâu sau khi ứng dụng mở chỉ giúp quan sát thay đổi về sau. Giới hạn tốc độ mạng cũng không giới hạn số thao tác tệp lúc giải nén.

| Số liệu | Ý nghĩa và cách kiểm tra |
| --- | --- |
| Mất sự kiện, mất bộ đệm | Windows báo mất trên toàn nguồn ETW (cơ chế theo dõi sự kiện của Windows). Hai đơn vị khác nhau nên không cộng hai số. Không thể xác định bao nhiêu sự kiện thuộc riêng bộ cài. |
| Bỏ qua nội bộ | Xem dòng Hàng đợi để biết khâu nào chạm giới hạn. Một lần bỏ qua có thể là một sự kiện, một mục tra cứu hoặc một thao tác cần chuyển sang ứng dụng. |
| Chưa ghép | Thiếu đường dẫn của tệp đã mở, tên khóa sổ đăng ký hoặc kết quả của yêu cầu thao tác tệp. Bắt đầu theo dõi sau khi đối tượng đã mở, sự kiện tới trễ, mất dữ liệu và dừng khi thao tác còn dang dở đều có thể gây ra tình trạng này. |
| Đến trễ | Dấu thời gian sớm hơn sự kiện mới nhất đã chuyển sang khâu đối chiếu. Đếm trên toàn nguồn, kể cả tiến trình không thuộc bộ cài. Một sự kiện đến trễ vẫn có thể ghép được. |
| Loại nội bộ | Hoạt động của chính bộ ghi hay giao diện bị loại có chủ đích. |
| Bị từ chối | Có mã từ chối cho thao tác cụ thể. Thiếu kết quả hoặc hàng đợi đầy không tự chứng minh rằng bộ ghi thiếu quyền. |
| Mã 3223060484 | Một bộ lọc tệp không cho dùng đường ghi nhanh. Windows có thể thử lại theo cách khác. Xem cả các lần ghi thành công và trạng thái cuối của cùng tệp. |

Khi thử, đóng các ứng dụng đang chép nhiều tệp nếu thuận tiện. Chờ ứng dụng cài xong, thao tác theo tình huống cần kiểm tra rồi chọn dừng. Gợi ý sau 15 giây yên tĩnh chỉ xuất hiện khi tiến trình gốc đã thoát. Trường hợp bộ cài mở thẳng ứng dụng và ứng dụng còn chạy, có thể chủ động dừng. Phiên dừng sớm được đánh dấu ghi một phần. Dừng theo dõi vẫn để ứng dụng chạy.

## Bộ ghi xử lý các đợt tăng tải

- Một luồng nhận thông báo của Windows. Bảng mô tả trường dùng để kiểm tra cách đọc nhanh hai loại sự kiện ghi và đóng tệp trên Windows 64 bit. Dạng dữ liệu khác vẫn được đọc qua giao diện của Windows.
- Luồng đối chiếu nhận từng lô, giữ một khoảng chờ khoảng một phần ba giây và trộn các lô theo thứ tự thời gian. Nó giữ nguyên thứ tự nhận khi các dấu thời gian bằng nhau. Duy trì một luồng cập nhật quan hệ cha con, yêu cầu và kết quả giúp tránh hai luồng cùng thay đổi một định danh.
- Một luồng khác gửi kết quả theo lô qua kênh cục bộ. Các lần ghi liên tiếp cùng tiến trình, đường dẫn, kết quả và bằng chứng được cộng số lần và số byte. Số dòng báo cáo vì thế có thể nhỏ hơn nhiều so với số thao tác.
- Ứng dụng nhận dữ liệu và lưu tạm từng phần trong khi theo dõi. Mỗi lần chỉ có một giao dịch lưu đang chạy. Bước lưu cuối cập nhật các số đã cộng dồn. Nếu ứng dụng đóng đột ngột, phần đã lưu có thể thiếu các thao tác mới.
- Bộ ghi có quyền quản trị đọc tác vụ qua dịch vụ lập lịch của Windows trước khi mở nguồn sự kiện và sau khi dừng. Mỗi lần đọc có ngân sách tối đa 2,5 giây. Đọc thiếu, quá hạn và bị từ chối đều làm cho kết quả đối chiếu chưa đầy đủ. Thay đổi tác vụ giữa hai lần đọc chưa xác định được tác giả.

| Khâu | Số mục tối đa | Ngân sách dữ liệu ước tính |
| --- | ---: | ---: |
| Hàng nhận | 65.536 sự kiện | 12 MiB |
| Hàng chờ sắp thứ tự | 131.072 sự kiện | 24 MiB |
| Mỗi bảng tên tệp, mã tệp, tên khóa, yêu cầu | 16.384 mục | Giới hạn theo số mục |
| Hàng chờ gửi | 1.024 lô | 4 MiB |
| Dòng giữ trong khi theo dõi | 60.000 dòng | 48 MiB |

Một MiB bằng 1.048.576 byte. Các ngưỡng áp dụng riêng từng khâu. Ước tính trên chưa tính toàn bộ bộ nhớ của tiến trình, vùng giữ lô đang xử lý, bộ đệm của Windows và dữ liệu đối chiếu sau phiên. Khi một hàng đầy, bộ ghi đếm lượt bỏ qua rồi tiếp tục thu nhận. Việc theo dõi không điều khiển tốc độ tải hoặc tạm ngưng bộ cài.

Khi thiếu đường dẫn của một lần ghi, bộ ghi thử ghép thêm theo mã tệp và thời điểm tạo của cùng tiến trình. Lệnh xóa tên, đổi tên và thay đổi liên kết có thể làm mất hiệu lực của ánh xạ. Mã tệp chỉ có giá trị tạm thời. Kết quả bổ sung mang nhãn **Có liên kết** khi có mã kết quả và được loại khỏi tổng dung lượng đã xác nhận. Nếu thiếu căn cứ, bộ ghi giữ số lượt chưa ghép. Tên của tiến trình ngoài phạm vi không được dùng để hoàn thiện đường dẫn.

## Kiểm tra lặp lại

Chạy bài thử Windows trong `tests/capture.cpp` sau khi biên dịch, không cần đối số. Bài thử dùng một thư mục tạm riêng, tự khởi chạy tiến trình ghi 64 tệp, mỗi tệp 512 lần ghi 512 byte. Nó kiểm tra 32.768 thao tác thành công, 16.777.216 byte, độ dài và tên từng tệp, bộ đếm chất lượng, việc dừng bộ ghi và sự có mặt của kết quả đọc lịch tác vụ. Dữ liệu lịch đọc thiếu được ghi riêng. Bài thử dọn những tệp do tiến trình thử tạo. Không cần gỡ Discord.

Mã lỗi 5 là thiếu số liệu, 6 là thiếu dấu vết của tệp hoặc sai kích thước, 7 là tổng bộ đếm không khớp, 8 là mất dữ liệu hoặc thiếu xác minh bắt buộc, 9 là sai tổng thao tác hoặc số byte thành công. Đây là tải thử có thể lặp lại. Kết quả trên một máy chưa chứng minh mọi máy đều thu đủ dữ liệu.

Bài thử độc lập với Windows trong `tests/model.cpp` kiểm tra giới hạn từng hàng, thứ tự khi sự kiện tới trễ, vòng đời tiến trình và phân loại lý do không ghép được.

## Tài liệu kỹ thuật của Microsoft

- [ProcessTrace và thứ tự sự kiện](https://learn.microsoft.com/en-us/windows/win32/api/evntrace/nf-evntrace-processtrace)
- [Thuộc tính phiên ETW và các bộ đếm mất dữ liệu](https://learn.microsoft.com/en-us/windows/win32/api/evntrace/ns-evntrace-event_trace_properties)
- [Bộ lọc tệp có thể từ chối đường xử lý nhanh](https://learn.microsoft.com/en-us/windows-hardware/drivers/ifs/disallowing-a-fast-i-o-operation-in-a-preoperation-callback-routine)
- [Bảng mã trạng thái Windows](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-erref/596a1078-e883-4972-9bbc-49e60bebca55)
