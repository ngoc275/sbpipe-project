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

Bộ này bổ sung cho các phép thử thủ công. Chưa có thử nghiệm phiên bản lỗi và chưa chứng minh mọi đường khóa đều đúng.
