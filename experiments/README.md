# D01. Reader giữ mutex khi chờ dữ liệu

Em dùng cùng một bài B01 để kiểm tra hai trường hợp. Lúc bắt đầu, bộ đệm rỗng và vẫn có file mở để ghi. Reader chờ đọc 1 byte, sau đó writer ghi ký tự A.

Chạy lần lượt từ thư mục gốc trong máy ảo. Không nạp module bằng tay.

```bash
bash scripts/run_tests.sh normal
bash scripts/run_tests.sh fault
```

| Chế độ | Kết quả B01 trên máy của em | Mã thoát |
|---|---|---|
| normal | Reader nhận đúng A | 0 |
| fault | Reader trả −1, worker_errno=110 (ETIMEDOUT) | 1 |

## Nguyên nhân

Ở [driver gốc](../driver/sbpipe.c), reader nhả mutex trước khi ngủ. Writer lấy được mutex, ghi A rồi đánh thức reader. Khi thức dậy, reader lấy lại mutex và kiểm tra xem còn dữ liệu hay không.

Ở chế độ `fault`, script chép driver vào thư mục `experiment` của lần chạy rồi áp dụng [bản vá](wait-locked.patch) lên bản sao. Reader vẫn giữ mutex khi ngủ nên writer không ghi được A. Sau khoảng 3 giây, reader hết thời gian chờ, nhả mutex và trả lỗi. Giới hạn này giúp kết thúc thí nghiệm.

Bài smoke vẫn đạt vì mở thiết bị với `O_NONBLOCK` nên không đi vào đoạn chờ có lỗi.

## Kiểm tra log

Trong `blocking.log` của lần chạy `fault-vWtVCaXK`, em thu được các dòng sau.

```text
RUN B01 read wakes on write
I/O result=-1 expected=1 worker_errno=110 (Connection timed out)
FAIL line 75: result == expected errno=0
```

Mã 110 thuộc luồng đọc. Dòng 75 là nơi chương trình so sánh kết quả. Cần kiểm tra cả ba dòng trên và xem `new.log` để loại trừ lỗi kernel. Nếu script dừng vì lỗi biên dịch hoặc hết thời gian chạy ở lệnh `timeout`, kết quả đó chưa chứng minh được lỗi giữ mutex.
