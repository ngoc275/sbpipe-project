# Kiểm thử sbpipe

Chạy `bash scripts/run_tests.sh normal` từ thư mục gốc trong máy ảo. Script dừng khi một phép kiểm tra thất bại. Trong báo cáo, em tính 27 ca cho bản chuẩn, kể cả K01 và chỉ tính L02 một lần. D01 là thí nghiệm riêng.

## Nạp và gỡ module

Các ca này nằm trong [run_tests.sh](../scripts/run_tests.sh) và [edge.c](../tests/edge.c). Mỗi lần nạp thành công, script kiểm tra hai thiết bị, số major, minor và dung lượng.

| Mã | Cách thử | Điều kiện đạt |
|---|---|---|
| L03 | Nạp mặc định. Ghi đầy từng thiết bị, thử ghi thêm 1 byte ở chế độ không chặn rồi đọc lại. | Ghi đủ 4096 byte, ghi thêm báo EAGAIN, dữ liệu đọc đúng mẫu. |
| L01 | Giữ file trên sbpipe0 đang mở rồi gọi rmmod. | Báo in use và module vẫn còn. |
| L02 | Đóng file, gỡ module và đợi udev xử lý. | Không còn module, class, hai thiết bị và đăng ký trong /proc/devices. |
| L04 | Lặp lại cách thử L03 với capacity=64. | Đầy ở 64 byte, ghi thêm báo EAGAIN và đọc đúng mẫu. |
| L05 | Lặp lại cách thử L03 với capacity=127. | Đầy ở 127 byte, ghi thêm báo EAGAIN và đọc đúng mẫu. |
| L06 | Khi chưa nạp module, thử capacity=63. | Báo tham số không hợp lệ, không còn tài nguyên của sbpipe. |

Em chọn dung lượng tối thiểu 64 byte để khi bộ đệm rỗng, một lần ghi 64 byte luôn có thể thực hiện trọn vẹn.

## Các trường hợp biên

[edge.c](../tests/edge.c) mở hai thiết bị ở chế độ đọc ghi, có O_NONBLOCK. Dung lượng mỗi thiết bị là 128 byte. E09 chạy trước để biết vị trí đầu và cuối dữ liệu.

| Mã | Cách thử | Điều kiện đạt |
|---|---|---|
| E09 | Ghi rồi đọc 124 byte. Ghi 8 byte với 4 byte cuối ở trang cấm truy cập. Sau đó ghi hợp lệ và thử đọc với cùng kiểu lỗi. | Cả hai lần lỗi trả EFAULT. Sau ghi lỗi FIFO rỗng. Sau đọc lỗi vẫn lấy lại đúng 8 byte. |
| E01 | FIFO rỗng, đọc 0 byte. | Trả 0. |
| E03 | Ghi 63 byte vào FIFO rỗng rồi đọc. | Đủ 63 byte đúng mẫu. |
| E04 | Làm tương tự với 64 byte. | Đủ 64 byte đúng mẫu. |
| E07 | Gọi poll khi rỗng và còn writer. | Chỉ báo POLLOUT. |
| E05 | Ghi 65 byte để còn 63 ô. Gọi poll, thử ghi 64 rồi 65 byte. | Có cả POLLIN và POLLOUT. Ghi 64 báo EAGAIN, ghi 65 trả 63. |
| E02 | FIFO đầy, ghi 0 byte. | Trả 0. E10 kiểm tra lại dữ liệu. |
| E06 | FIFO đầy, ghi 1 byte. | Báo EAGAIN. |
| E08 | Gọi poll khi đầy. | Chỉ báo POLLIN. |
| E10 | Giữ sbpipe0 đầy, ghi và đọc 64 byte trên sbpipe1 rồi đọc sbpipe0. | Hai mẫu đều đúng. Đọc đủ 128 byte từ sbpipe0 rồi FIFO rỗng. |

## Đọc và ghi

**SM01** trong [smoke.c](../tests/smoke.c) bắt đầu với hai FIFO rỗng, mỗi FIFO có 128 byte. Hai file đều mở ở chế độ không chặn.

1. Thử lseek và đọc khi rỗng. Kết quả lần lượt là ESPIPE và EAGAIN.
2. Ghi 100 byte vào thiết bị 0 và xyz vào thiết bị 1. Ghi thêm 64 byte vào thiết bị 0 phải báo EAGAIN.
3. Đọc 80 byte từ thiết bị 0 rồi ghi thêm 60 byte. Đọc lại phải được 80 byte đúng thứ tự, còn thiết bị 1 vẫn trả xyz.
4. Thử ghi 160 byte vào thiết bị 0. Chỉ 128 byte được ghi, poll báo đọc được và không báo ghi được. Đọc lại đủ 128 byte đúng mẫu.
5. Đóng cả hai file rồi mở lại thiết bị 0 chỉ để đọc. Khi FIFO rỗng và hết writer, read trả 0.

[blocking.c](../tests/blocking.c) dùng luồng phụ cho thao tác cần chờ. Luồng chính kiểm tra trạng thái ngủ qua /proc rồi mới thực hiện bước tiếp theo.

| Mã | Cách thử | Điều kiện đạt |
|---|---|---|
| B01 | FIFO rỗng, còn writer. Cho reader chờ rồi ghi A. | Reader nhận A. |
| B02 | Cho reader chờ như B01 rồi gửi SIGUSR1. | read trả −1 với EINTR. |
| B03 | Chờ POLLIN khi rỗng rồi ghi P. | poll báo POLLIN, đọc được P. |
| B04 | Ghi đầy FIFO, cho writer chờ ghi 64 byte rồi gửi SIGUSR1. | write trả −1 với EINTR. |
| B05 | FIFO đầy, writer chờ ghi 64 byte. Đọc 63 byte rồi đọc thêm 1 byte. | Writer vẫn chờ khi trống 63 ô và ghi đủ 64 byte sau đó. |
| B06 | Sau B05, chờ POLLOUT rồi đọc 1 byte. | poll báo POLLOUT. Đọc tiếp được 63 byte x rồi 64 byte B. |
| B07 | FIFO chứa abcdef. Thử ghi và đọc qua ranh giới trang nhớ bị cấm. | Cả hai trả EFAULT, đọc lại đúng abcdef. |
| B08 | FIFO rỗng, hai writer đang mở. Cho reader chờ rồi đóng từng writer. | Reader vẫn chờ sau lần đóng đầu và trả 0 sau lần thứ hai. |

## Kiểm tra đồng thời và nhật ký kernel

**ST01** trong [stress.c](../tests/stress.c) dùng 4 luồng ghi và 4 luồng đọc trên sbpipe0. Sau 60 giây, các writer đóng file. Reader đọc đến EOF. Mỗi bản ghi dài 64 byte, có mã writer, số thứ tự, dấu nhận dạng và 48 byte dữ liệu để đối chiếu.

Bài đạt khi tất cả luồng đều tham gia, tổng số ghi bằng số đọc và từng bản ghi đúng nội dung, xuất hiện đúng một lần. Bitmap đánh dấu số thứ tự đã nhận của từng writer để phát hiện thiếu hoặc trùng. Mutex của chương trình kiểm thử chỉ bảo vệ bitmap sau khi đọc.

**K01** dùng before.log và after.log để lấy phần dmesg mới trong new.log. Nếu log cũ bị mất hoặc xuất hiện Oops, BUG hay WARNING mới thì lần chạy không đạt. Script cũng so sánh trạng thái taint trước và sau khi chạy.

**D01** dùng `bash scripts/run_tests.sh fault`. B01 phải đạt trên bản chuẩn và trả ETIMEDOUT trên bản cố ý giữ mutex. Xem [cách tạo lỗi và đối chiếu](../experiments/README.md).

## Đối chiếu với đề bài

F01–F11 theo thứ tự các dòng trong bảng hành vi bắt buộc. C01–C03 tương ứng với ba yêu cầu về tính đúng đắn.

| Mã | Yêu cầu | Ca kiểm thử |
|---|---|---|
| F01 | Đọc theo FIFO, loại dữ liệu đã đọc | SM01, E03, E04, B06 |
| F02 | Rỗng và còn writer thì chờ | B01, B02, B08 |
| F03 | Rỗng và hết writer thì EOF | SM01, B08 |
| F04 | Ghi tối đa số byte còn chỗ | SM01, E05 |
| F05 | Chờ khi đầy | B04, B05 |
| F06 | Ghi tối đa 64 byte trong một lần | E03–E05, B05, ST01 |
| F07 | O_NONBLOCK và EAGAIN | SM01, E05, E06 |
| F08 | Nhận tín hiệu khi đang chờ | B02, B04 |
| F09 | EFAULT, giữ nguyên FIFO | B07, E09 |
| F10 | poll báo đọc và ghi | SM01, B03, B06, E05, E07, E08 |
| F11 | Gỡ module và thu hồi tài nguyên | L01, L02 |
| C01 | Mỗi byte được đọc đúng một lần | ST01, SM01 |
| C02 | Nhả khóa trước khi chờ phía còn lại | B01, B05, D01 |
| C03 | Không có lỗi kernel mới | K01 |

Với C02, trong [sb_read và sb_write](../driver/sbpipe.c), em dùng mutex riêng từng thiết bị, nhả mutex trước khi chờ và kiểm tra lại điều kiện sau khi lấy khóa. Các ca trên kiểm tra những tình huống cụ thể, không bao quát mọi thứ tự chạy của các luồng.
