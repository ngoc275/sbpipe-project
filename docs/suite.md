# Kiểm thử mở rộng trên ldd-arm64

Chạy bash scripts/run_tests.sh trong thư mục project trên Guest khi sbpipe chưa được nạp. Script build lại, nạp capacity=128, chạy lần lượt và dừng khi có lỗi. Mã 0 yêu cầu các phép thử đều đạt, gỡ thành công và không phát hiện lỗi kernel theo các mẫu đã kiểm tra. Xem lại toàn bộ before.log và after.log. Nếu log vòng lại thì lần đo không hợp lệ.

| Mã | Yêu cầu | Điều kiện và thao tác | Điều kiện đạt |
|---|---|---|---|
| B01 | F02 | Rỗng, còn writer, reader ngủ rồi ghi A | Reader trả đúng A |
| B02 | F08 | Reader chờ như B01, gửi SIGUSR1 | EINTR |
| B03 | F10 | Rỗng, poll chờ POLLIN, ghi P | Có POLLIN và đọc đúng P |
| B04 | F08 | Đầy, writer ngủ, gửi SIGUSR1 | EINTR |
| B05 | F05 F06 | Đầy, ghi 64, giải phóng 63 rồi thêm 1 | Chỉ hoàn thành sau byte thứ 64 |
| B06 | F10 | Đầy, poll chờ POLLOUT, đọc 1 | Có POLLOUT và FIFO còn đúng |
| B07 | F09 | FIFO chứa abcdef, ghi và đọc qua ranh giới trang PROT_NONE | Cả hai EFAULT, còn nguyên abcdef |
| B08 | F03 | Rỗng, hai writer, đóng từng writer | EOF sau khi đóng writer cuối |
| ST01 | F06 C01 | FIFO trống, 4 writer và 4 reader, chạy 60 giây và đọc đến EOF | Mọi luồng có dữ liệu, mỗi ID nhận đúng một lần, nội dung đúng, tổng bằng nhau |

Mỗi record 64 byte gồm magic, ID writer, sequence và 48 byte tính từ ID và sequence. Bitmap theo writer kiểm tra trùng và thiếu. Stress chỉ dùng các lần ghi và đọc 64 byte với capacity chia hết cho 64. Bảo vệ bitmap riêng sau read, không khóa các thao tác I/O. Chế độ PIPE_SELFTEST chỉ kiểm tra bộ đếm bằng pipe Linux. Không dùng kết quả đó làm bằng chứng của driver.

## Bổ sung v0.4

F01–F11 đánh số theo thứ tự 11 dòng hành vi trong đề. C01 là bảo toàn dữ liệu, C02 là quy tắc khóa và C03 là kiểm tra log kernel. S02–S04 là các mục 2–4 phần cấu trúc trong đề.

| Mã | Yêu cầu | Điều kiện và thao tác | Điều kiện đạt |
|---|---|---|---|
| SM01 | S02–S04, F01, F03, F04, F06, F07, F10 | Hai FIFO trống 128 byte, mở O_RDWR nonblocking, seek, đọc rỗng, ghi 100, ghi riêng xyz vào FIFO 1, thử ghi 64 vào FIFO 0, đọc 80, ghi 60, đọc lại cả hai, ghi 160, poll, xả và mở lại chỉ đọc | ESPIPE, EAGAIN khi rỗng và khi thiếu chỗ cho 64, byte đúng thứ tự qua vòng, xyz riêng, ghi 128, chỉ đọc được khi đầy, EOF khi hết writer |
| E01 | F01, F07 | Rỗng, còn writer, đọc 0 byte | 0 |
| E02 | F05, F07 | Đầy, ghi 0 byte | 0, E10 kiểm tra dữ liệu |
| E03 | F01, F06 | Rỗng, ghi 63, đọc lại | Đủ 63 byte đúng mẫu |
| E04 | F01, F06 | Rỗng, ghi 64, đọc lại | Đủ 64 byte đúng mẫu |
| E05 | F04, F06, F07, F10 | Có 65/128 byte, poll, thử ghi 64 rồi 65 nonblocking | IN và OUT, EAGAIN rồi ghi 63, E10 xác nhận nội dung |
| E06 | F07 | Đầy, ghi 1 nonblocking | EAGAIN |
| E07 | F10 | Rỗng, O_RDWR, poll tức thời | Chỉ POLLOUT |
| E08 | F10 | Đầy, O_RDWR, poll tức thời | Chỉ POLLIN |
| E09 | F09 | FIFO mới, đưa hai con trỏ tới 124, ghi lỗi 8 byte qua biên trang ở byte thứ 5, kiểm tra rỗng, ghi hợp lệ rồi đọc lỗi tương tự | Cả hai trả EFAULT, sau ghi lỗi vẫn rỗng, sau đọc lỗi đọc lại đúng 8 byte |
| E10 | S03, F01 | FIFO 0 đầy sau E05, ghi và đọc 64 trên FIFO 1 rồi xả FIFO 0 | Hai mẫu đúng, FIFO 0 trở lại rỗng |
| L01 | F11 | Giữ fd mở trên thiết bị 0, chạy rmmod | Báo in use và module vẫn còn |
| L02 | S02, F11 | Đóng hết fd, gỡ và chờ udev | Không còn module, class, hai node và đăng ký trong /proc/devices |
| L03 | S03 | Nạp mặc định, ghi đầy từng thiết bị, thử thêm 1 byte rồi đọc | 4096, EAGAIN, dữ liệu nguyên vẹn |
| L04 | S03, F06 | Như L03 với capacity=64 | Đúng 64 byte, EAGAIN khi đầy |
| L05 | S03 | Như L03 với capacity=127 | Đúng 127 byte, EAGAIN khi đầy |
| L06 | Ràng buộc thiết kế | Nạp capacity=63, không thể chứa một lần ghi 64 | Tham số không hợp lệ và không còn tài nguyên |
| D01 | C02 | Chạy fault trên bản sao, so B01 với normal | B01 lỗi ETIMEDOUT trong fault và đạt trong normal. Lỗi build hoặc timeout ngoài không tính |
| K01 | C03 | So dmesg và taint trước và sau từng suite | Không mất phần log cũ, không Oops, BUG, WARNING mới. Kiểm tra cả after.log |

Các bài E chạy theo thứ tự trong tests/edge.c trên cùng một lần nạp mới. C02 còn cần kiểm tra mã nguồn ở các điểm nhả mutex trước wait_event và kiểm tra lại sau wakeup. B01, B05 và D01 chỉ kiểm chứng các đường đã chạy.
