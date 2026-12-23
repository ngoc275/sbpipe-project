# D01. Lỗi giữ mutex trong khi chờ dữ liệu

Thí nghiệm dùng ca B01 để so sánh bản chuẩn với bản có lỗi. Ban đầu, bộ đệm rỗng và thiết bị vẫn mở để ghi. Luồng đọc chờ nhận 1 byte. Sau đó, luồng chính ghi ký tự `A`.

Chạy lần lượt hai lệnh sau từ thư mục gốc của dự án trong máy ảo. Script tự nạp và gỡ module.

```bash
bash scripts/run_tests.sh normal
bash scripts/run_tests.sh fault
```

| Chế độ | Kết quả ca B01 | Mã thoát của script |
|---|---|---|
| `normal` | Luồng đọc nhận đúng ký tự `A` | 0 |
| `fault` | `read` trả về −1 với `worker_errno=110` (`ETIMEDOUT`) | 1 |

## Nguyên nhân

Trong [driver gốc](../driver/sbpipe.c), luồng đọc nhả mutex trước khi chờ. Nhờ đó, luồng ghi có thể lấy mutex, ghi `A` rồi đánh thức luồng đọc. Khi được đánh thức, luồng đọc lấy lại mutex và kiểm tra xem bộ đệm còn dữ liệu hay không.

Ở chế độ `fault`, script sao chép mã nguồn driver vào thư mục `experiment` của lần chạy rồi áp dụng [bản vá](wait-locked.patch) trên bản sao. Luồng đọc giữ mutex trong lúc chờ dữ liệu nên luồng ghi không thể lấy khóa để ghi `A`. Sau khoảng 3 giây, luồng đọc hết thời gian chờ, nhả mutex và trả về lỗi `ETIMEDOUT`.

Phần kiểm thử cơ bản (`smoke`) vẫn đạt vì thiết bị được mở với cờ `O_NONBLOCK`. Khi chưa có dữ liệu, thao tác đọc bỏ qua đoạn mã chờ có lỗi.

## Đối chiếu nhật ký

Trích từ `results/fault-vWtVCaXK/blocking.log` trên bản v0.4.

```text
RUN B01 read wakes on write
I/O result=-1 expected=1 worker_errno=110 (Connection timed out)
FAIL line 75: result == expected errno=0
```

`worker_errno=110` là mã lỗi của luồng đọc. Giá trị `errno=0` ở dòng cuối thuộc luồng chính khi kiểm tra kết quả tại dòng 75 của `blocking.c`. Hai luồng có biến `errno` riêng.

Để xác nhận lỗi, cần đối chiếu kết quả B01 ở cả hai chế độ và kiểm tra `new.log` xem kernel có báo lỗi nào khác hay không. Chỉ dựa vào mã thoát 1 thì chưa đủ vì script cũng có thể dừng do lỗi biên dịch.
