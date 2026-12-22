# sbpipe – Bài tập lớn môn Lập trình điều khiển thiết bị

Đỗ Thị Minh Ngọc – 23020851 – 2627I_ELT3297_2

Module `sbpipe.ko` tạo hai thiết bị `/dev/sbpipe0` và `/dev/sbpipe1`. Mỗi thiết bị có một bộ đệm vòng riêng. Dữ liệu ghi vào trước sẽ được đọc ra trước. Ví dụ, nếu ghi `ABCDE` rồi đọc 2 byte thì lần đọc tiếp theo còn `CDE`.

Em dùng QEMU ARM64 (máy `virt`), Ubuntu 24.04.5 LTS, kernel `6.8.0-155-generic`, 4 CPU ảo và GCC 13.3.0. Các lệnh dưới đây chạy trong máy ảo, tại thư mục chứa file README này.

## Biên dịch và chạy thử

Cần có GCC, Make, kernel headers đúng phiên bản và quyền dùng sudo. Xem [cách chuẩn bị máy ảo](docs/quickstart.md) nếu chạy lần đầu.

```bash
make -C driver
sudo insmod driver/sbpipe.ko
ls -l /dev/sbpipe0 /dev/sbpipe1
sudo sh -c 'printf "ABCDE" > /dev/sbpipe0'
sudo head -c 2 /dev/sbpipe0
echo
sudo cat /dev/sbpipe0
echo
sudo rmmod sbpipe
```

Hai lần đọc lần lượt in ra `AB` và `CDE`. Khi lệnh ghi kết thúc, không còn file mở để ghi nên `cat` đọc hết dữ liệu rồi thoát.

Mặc định mỗi thiết bị chứa 4096 byte. Có thể đổi khi nạp, ví dụ `sudo insmod driver/sbpipe.ko capacity=128`. Dung lượng tối thiểu là 64 byte để chứa trọn một lần ghi 64 byte.

## Chạy bộ kiểm thử

Máy ảo dùng tên `ldd-arm64` và có ít nhất 2 CPU. Gỡ module nếu đã nạp trước đó. Script tự biên dịch, nạp và gỡ module.

```bash
bash scripts/run_tests.sh normal
echo $?
```

Khi đạt, dòng cuối có `Suite exit=0`. Ở L01, chương trình thử gỡ module khi file vẫn mở. Ở L06, chương trình thử nạp với `capacity=63`. Cả hai thao tác đều phải bị từ chối. Bài stress chạy 60 giây với 4 luồng ghi và 4 luồng đọc.

Để xem bộ kiểm thử có phát hiện lỗi giữ mutex khi chờ dữ liệu hay không, chạy riêng lệnh sau.

```bash
bash scripts/run_tests.sh fault
echo $?
```

Ở lần này, B01 phải báo `worker_errno=110` và script trả mã 1. Xem cách tạo lỗi và đọc kết quả ở [thí nghiệm D01](experiments/README.md).

## Kết quả

Mỗi lần chạy tạo một thư mục riêng trong `results/`. Đường dẫn hiện ở dòng `Logs` trên terminal. Log đầy đủ nằm trong phụ lục báo cáo. Git bỏ qua các thư mục log tạo trên máy.

Ở lần chạy bản chuẩn v0.4 (`a6429e2`), driver nhận 615.937 bản ghi và trả đủ 615.937 bản ghi. Mỗi bản ghi dài 64 byte. Không phát hiện bản ghi bị mất, trùng hoặc sai nội dung. Số bản ghi có thể khác khi chạy lại.

- [Mã nguồn driver](driver/sbpipe.c) và [Makefile](driver/Makefile)
- [Script chạy kiểm thử](scripts/run_tests.sh)
- [Các ca kiểm thử và yêu cầu tương ứng](docs/suite.md)
