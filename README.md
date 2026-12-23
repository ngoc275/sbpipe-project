# sbpipe – Bài tập lớn môn Lập trình điều khiển thiết bị

Đỗ Thị Minh Ngọc – 23020851 – 2627I_ELT3297_2

Module `sbpipe.ko` tạo hai thiết bị `/dev/sbpipe0` và `/dev/sbpipe1`. Mỗi thiết bị có một bộ đệm vòng riêng. Dữ liệu ghi vào trước sẽ được đọc ra trước. Ví dụ, nếu ghi `ABCDE` rồi đọc 2 byte thì lần đọc tiếp theo còn `CDE`.

Môi trường kiểm thử là máy ảo QEMU ARM64 (`virt`) với 4 CPU ảo, chạy Ubuntu 24.04.5 LTS, kernel `6.8.0-155-generic` và GCC 13.3.0. Các lệnh bên dưới chạy trong máy ảo, từ thư mục gốc của dự án.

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

Lần đọc đầu trả về `AB`. Lần sau, `cat` đọc ba byte còn lại là `CDE` rồi thoát vì lệnh `printf` đã đóng thiết bị và không còn tiến trình nào mở thiết bị để ghi.

Mỗi thiết bị có bộ đệm mặc định 4096 byte. Tham số `capacity` cho phép đặt dung lượng khi nạp module. Ví dụ, `sudo insmod driver/sbpipe.ko capacity=128` tạo hai bộ đệm, mỗi bộ đệm 128 byte. Dung lượng tối thiểu là 64 byte.

## Chạy bộ kiểm thử

Script yêu cầu máy ảo có tên `ldd-arm64` và ít nhất 2 CPU ảo. Nếu `sbpipe` đang được nạp, chạy `sudo rmmod sbpipe` trước khi kiểm thử. Script tự biên dịch, nạp và gỡ module.

```bash
bash scripts/run_tests.sh normal
echo $?
```

Nếu tất cả các ca đều đạt, dòng cuối hiển thị `Suite exit=0`. Có hai thông báo lỗi dự kiến trong quá trình chạy. Ở L01, kernel từ chối gỡ module vì thiết bị vẫn đang mở. Ở L06, module từ chối giá trị `capacity=63` vì nhỏ hơn mức tối thiểu. Phần kiểm thử đồng thời chạy trong 60 giây với 4 luồng ghi và 4 luồng đọc.

Để xem bộ kiểm thử có phát hiện lỗi giữ mutex khi chờ dữ liệu hay không, chạy riêng lệnh sau.

```bash
bash scripts/run_tests.sh fault
echo $?
```

Khi phát hiện đúng lỗi, ca B01 báo `worker_errno=110` và script trả về mã 1. Xem [thí nghiệm D01](experiments/README.md) để đối chiếu kết quả.

## Kết quả

Mỗi lần chạy, script lưu nhật ký vào một thư mục riêng trong `results/` và in đường dẫn ở dòng `Logs`. Git bỏ qua các thư mục này.

Trong lần kiểm thử bản v0.4 (`a6429e2`) ở chế độ `normal`, tổng số bản ghi từ 4 luồng ghi là 615.937, mỗi bản ghi dài 64 byte. Các luồng đọc nhận đủ 615.937 bản ghi. Không phát hiện bản ghi bị mất, trùng hoặc sai nội dung. Số bản ghi có thể thay đổi giữa các lần chạy.

- [Mã nguồn driver](driver/sbpipe.c) và [Makefile](driver/Makefile)
- [Script chạy kiểm thử](scripts/run_tests.sh)
- [Các ca kiểm thử và yêu cầu tương ứng](docs/suite.md)
