# Kiểm thử sbpipe

Chạy `bash scripts/run_tests.sh normal` từ thư mục gốc của dự án trong máy ảo. Script dừng khi một ca kiểm thử thất bại. Bản chuẩn có 27 ca kiểm thử, bao gồm K01. L02 được thực hiện nhiều lần nhưng chỉ tính một lần. Thí nghiệm D01 chạy riêng ở chế độ `fault`.

## Nạp và gỡ module

Các ca này nằm trong [run_tests.sh](../scripts/run_tests.sh) và [edge.c](../tests/edge.c). Mỗi lần nạp thành công, script kiểm tra hai thiết bị, số major, minor và dung lượng.

| Mã | Cách thử | Điều kiện đạt |
|---|---|---|
| L03 | Nạp mặc định. Ghi đầy từng thiết bị, thử ghi thêm 1 byte ở chế độ không chặn rồi đọc lại. | Ghi đủ 4096 byte, ghi thêm báo EAGAIN, dữ liệu đọc đúng mẫu. |
| L01 | Mở `/dev/sbpipe0` rồi gọi `rmmod` khi thiết bị vẫn đang mở. | `rmmod` báo `in use`. Module vẫn được nạp. |
| L02 | Đóng thiết bị, gỡ module và đợi udev xử lý. | Hai tệp thiết bị và các mục của `sbpipe` trong `/sys/module`, `/sys/class` và `/proc/devices` đều biến mất. |
| L04 | Lặp lại cách thử L03 với capacity=64. | Đầy ở 64 byte, ghi thêm báo EAGAIN và đọc đúng mẫu. |
| L05 | Lặp lại cách thử L03 với capacity=127. | Đầy ở 127 byte, ghi thêm báo EAGAIN và đọc đúng mẫu. |
| L06 | Khi chưa nạp module, thử capacity=63. | Báo tham số không hợp lệ, không còn tài nguyên của sbpipe. |

Dung lượng tối thiểu là 64 byte để một yêu cầu ghi 64 byte luôn thực hiện được khi bộ đệm rỗng.

## Các trường hợp biên

[edge.c](../tests/edge.c) mở cả hai thiết bị với cờ `O_RDWR | O_NONBLOCK`. Mỗi bộ đệm có dung lượng 128 byte. E09 chạy đầu tiên để xác định trước vị trí con trỏ đọc và ghi khi dữ liệu đi qua cuối bộ đệm vòng.

| Mã | Cách thử | Điều kiện đạt |
|---|---|---|
| E09 | Ghi rồi đọc 124 byte. Thử ghi 8 byte với 4 byte cuối nằm trên trang nhớ không có quyền truy cập. Sau đó ghi 8 byte hợp lệ và thử đọc với cùng điều kiện lỗi. | Cả hai thao tác lỗi đều báo `EFAULT`. FIFO vẫn rỗng sau lần ghi lỗi và còn nguyên 8 byte sau lần đọc lỗi. |
| E01 | FIFO rỗng, đọc 0 byte. | Trả 0. |
| E03 | Ghi 63 byte vào FIFO rỗng rồi đọc. | Đủ 63 byte đúng mẫu. |
| E04 | Làm tương tự với 64 byte. | Đủ 64 byte đúng mẫu. |
| E07 | Gọi `poll` khi FIFO rỗng và thiết bị vẫn mở để ghi. | Chỉ báo `POLLOUT`. |
| E05 | Ghi 65 byte để bộ đệm còn trống 63 byte. Gọi `poll`, sau đó thử ghi lần lượt 64 và 65 byte. | `poll` báo cả `POLLIN` và `POLLOUT`. Yêu cầu ghi 64 byte báo `EAGAIN`. Yêu cầu ghi 65 byte ghi được 63 byte. |
| E02 | FIFO đầy, ghi 0 byte. | Trả 0. E10 kiểm tra lại dữ liệu. |
| E06 | FIFO đầy, ghi 1 byte. | Báo EAGAIN. |
| E08 | Gọi poll khi đầy. | Chỉ báo POLLIN. |
| E10 | Giữ sbpipe0 đầy, ghi và đọc 64 byte trên sbpipe1 rồi đọc sbpipe0. | Hai mẫu đều đúng. Đọc đủ 128 byte từ sbpipe0 rồi FIFO rỗng. |

## Đọc và ghi

**SM01** trong [smoke.c](../tests/smoke.c) bắt đầu với hai FIFO rỗng, mỗi FIFO có dung lượng 128 byte. Cả hai thiết bị đều được mở ở chế độ không chặn.

1. Thử lseek và đọc khi rỗng. Kết quả lần lượt là ESPIPE và EAGAIN.
2. Ghi 100 byte vào thiết bị 0 và xyz vào thiết bị 1. Ghi thêm 64 byte vào thiết bị 0 phải báo EAGAIN.
3. Đọc 80 byte từ thiết bị 0 rồi ghi thêm 60 byte. Đọc lại phải được 80 byte đúng thứ tự, còn thiết bị 1 vẫn trả xyz.
4. Thử ghi 160 byte vào thiết bị 0. Chỉ 128 byte được ghi, poll báo đọc được và không báo ghi được. Đọc lại đủ 128 byte đúng mẫu.
5. Đóng cả hai thiết bị rồi mở lại thiết bị 0 ở chế độ chỉ đọc. Khi FIFO rỗng và không còn tiến trình nào mở thiết bị để ghi, `read` trả về 0.

[blocking.c](../tests/blocking.c) dùng một luồng phụ để thực hiện thao tác cần chờ. Luồng chính kiểm tra trạng thái của luồng phụ qua `/proc` và chỉ thực hiện bước tiếp theo khi luồng phụ đã ngủ.

| Mã | Cách thử | Điều kiện đạt |
|---|---|---|
| B01 | Khi FIFO rỗng và thiết bị vẫn mở để ghi, cho luồng đọc chờ rồi ghi ký tự `A`. | Luồng đọc nhận được `A`. |
| B02 | Cho luồng đọc chờ như B01 rồi gửi `SIGUSR1`. | `read` trả về −1 với `errno = EINTR`. |
| B03 | Chờ POLLIN khi rỗng rồi ghi P. | poll báo POLLIN, đọc được P. |
| B04 | Ghi đầy FIFO, yêu cầu ghi thêm 64 byte rồi gửi `SIGUSR1`. | `write` trả về −1 với `errno = EINTR`. |
| B05 | Khi FIFO đầy, yêu cầu ghi 64 byte. Đọc 63 byte rồi đọc thêm 1 byte. | Luồng ghi vẫn chờ khi chỉ còn trống 63 byte và ghi đủ 64 byte sau lần đọc thứ hai. |
| B06 | Sau B05, chờ POLLOUT rồi đọc 1 byte. | poll báo POLLOUT. Đọc tiếp được 63 byte x rồi 64 byte B. |
| B07 | FIFO chứa abcdef. Thử ghi và đọc qua ranh giới trang nhớ bị cấm. | Cả hai trả EFAULT, đọc lại đúng abcdef. |
| B08 | Mở thiết bị hai lần để ghi. Khi FIFO rỗng, cho luồng đọc chờ rồi lần lượt đóng đầu ghi. | Luồng đọc vẫn chờ sau lần đóng đầu tiên. Sau lần đóng thứ hai, `read` trả về 0. |

## Kiểm tra đồng thời và nhật ký kernel

**ST01** trong [stress.c](../tests/stress.c) chạy 4 luồng ghi và 4 luồng đọc trên `/dev/sbpipe0`. Sau 60 giây, các luồng ghi đóng thiết bị. Các luồng đọc tiếp tục đọc đến khi gặp EOF. Mỗi bản ghi dài 64 byte, gồm mã luồng ghi, số thứ tự, dấu nhận dạng và 48 byte dữ liệu để đối chiếu.

ST01 đạt khi cả 8 luồng đều tham gia, số bản ghi đọc được bằng số bản ghi đã ghi và mỗi bản ghi xuất hiện đúng một lần với nội dung chính xác. Chương trình dùng bitmap để đánh dấu các số thứ tự đã nhận từ từng luồng ghi. Mutex trong chương trình kiểm thử bảo vệ bitmap ở bước đối chiếu sau khi đọc.

**K01** so sánh `before.log` và `after.log`, sau đó lưu các dòng mới của `dmesg` vào `new.log`. Nếu nhật ký cũ bị mất hoặc xuất hiện thông báo mới như `Oops`, `BUG` hay `WARNING`, lần kiểm thử không đạt. Script cũng kiểm tra các cờ taint của kernel trước và sau khi chạy.

**D01** chạy bằng lệnh `bash scripts/run_tests.sh fault`. Ca B01 phải đạt trên bản chuẩn và báo `ETIMEDOUT` trên bản cố ý giữ mutex khi chờ. Xem [cách tạo lỗi và đối chiếu kết quả](../experiments/README.md).

## Đối chiếu với đề bài

F01–F11 theo thứ tự các dòng trong bảng hành vi bắt buộc. C01–C03 tương ứng với ba yêu cầu về tính đúng đắn.

| Mã | Yêu cầu | Ca kiểm thử |
|---|---|---|
| F01 | Đọc theo FIFO, loại dữ liệu đã đọc | SM01, E03, E04, B06 |
| F02 | Chờ khi FIFO rỗng và vẫn còn đầu ghi | B01, B02, B08 |
| F03 | Trả về EOF khi FIFO rỗng và mọi đầu ghi đã đóng | SM01, B08 |
| F04 | Với yêu cầu trên 64 byte, có thể ghi một phần theo dung lượng còn trống | SM01, E05 |
| F05 | Chờ khi đầy | B04, B05 |
| F06 | Với yêu cầu từ 1 đến 64 byte, ghi đủ số byte yêu cầu hoặc chưa ghi byte nào | E03–E05, B05, ST01 |
| F07 | O_NONBLOCK và EAGAIN | SM01, E05, E06 |
| F08 | Nhận tín hiệu khi đang chờ | B02, B04 |
| F09 | EFAULT, giữ nguyên FIFO | B07, E09 |
| F10 | poll báo đọc và ghi | SM01, B03, B06, E05, E07, E08 |
| F11 | Gỡ module và thu hồi tài nguyên | L01, L02 |
| C01 | Mỗi byte được đọc đúng một lần | ST01, SM01 |
| C02 | Nhả khóa trước khi chờ phía còn lại | B01, B05, D01 |
| C03 | Không có lỗi kernel mới | K01 |

Mỗi thiết bị có một mutex riêng. Trong [sb_read và sb_write](../driver/sbpipe.c), driver nhả mutex trước khi chờ và kiểm tra lại điều kiện sau khi lấy lại khóa. Các ca B01, B05 và D01 kiểm tra cơ chế này trong một số tình huống cụ thể. Chúng chưa bao quát mọi thứ tự thực thi của các luồng.
